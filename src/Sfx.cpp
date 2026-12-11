/**
 * @file Sfx.cpp
 * @brief The event sounds. Each one is a short recipe: a few filtered noise bursts, decaying partials (wood, metal,
 *        sand), gliding tones (thumps, bubbles) and, for the jingles, the band of Music.cpp.
 * @author Rene Weller
 */
#include "Sfx.h"

#include "Music.h"

#include <algorithm>

namespace evergreen
{

using namespace synth;

namespace
{

/** @brief A short filtered click. */
Mono click( Rng &rng, float f, float q, float tau, FilterE mode = FilterE::BAND )
{
    return noiseVoice( rng, tau * 9.0f, f, f, q, mode, 0.0f, tau );
}

/** @brief Scales a stereo sound to the given peak. */
void normalizePeak( Stereo &s, float peak )
{
    const float p = s.peak();
    if ( p > 1e-6f ) s.scale( peak / p );
}

/** @brief A whoosh: noise through a band pass that rises to a peak at `peakPos` of the length and falls again. */
Mono whoosh( Rng &rng, float dur, float fLow, float fHigh, float q, float peakPos )
{
    const size_t n = static_cast<size_t>( dur * Rate );
    Mono         out( n );
    Svf          f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i ) / static_cast<float>( n );
        // A rise to the peak, a faster fall.
        const float shape = x < peakPos ? std::pow( x / peakPos, 1.8f ) : std::pow( std::max( 0.0f, 1.0f - ( x - peakPos ) / ( 1.0f - peakPos ) ), 1.6f );
        if ( ( i & 15 ) == 0 ) f.set( fLow + ( fHigh - fLow ) * shape, q );
        out[i] = f.run( rng.white() ) * shape;
    }
    fadeEnd( out, 0.02f );
    return out;
}

/** @brief A cluster of tiny grains (sand, gravel, leaves): `count` ticks over `dur`, thinning out. */
Mono grains( Rng &rng, float dur, int count, float fLo, float fHi, float amp, float decay )
{
    Mono out( static_cast<size_t>( dur * Rate ) + 400 );
    for ( int i = 0; i < count; ++i )
    {
        const float t = dur * std::pow( rng.rnd(), decay );
        const float f = rng.range( fLo, fHi );
        mixInto( out, click( rng, f, 1.4f, rng.range( 0.0006f, 0.002f ) ), t, amp * ( 0.3f + 0.7f * rng.rnd() ) * ( 1.0f - 0.6f * t / dur ) );
    }
    return out;
}

/**
 * @brief Clapping hands of an unseen small gallery: many soft claps, a swell and a fade, a little distance.
 * @param[in,out] rng      the random source
 * @param[in]     dur      length (s)
 * @param[in]     density  claps a second at the peak
 * @param[in]     people   how many hands there seem to be (a spread of timbres)
 * @return the sound
 */
Stereo applause( Rng &rng, float dur, float density, int people )
{
    Stereo out( static_cast<size_t>( dur * Rate ) );
    const int slots = std::max( 1, people );
    // Every person claps at their own pace, in a loosely common rhythm.
    for ( int p = 0; p < slots; ++p )
    {
        const float fBase = rng.range( 900.0f, 2000.0f), pan = rng.range( 0.2f, 0.8f);
        float       t = rng.range( 0.0f, 0.25f );
        const float pace = rng.range( 0.19f, 0.27f ) * ( 28.0f / std::max( density, 8.0f ) ) * static_cast<float>( slots ) / 6.0f;
        while ( t < dur * 0.97f )
        {
            const float x = t / dur;
            const float env = std::min( x / 0.12f, 1.0f ) * std::pow( std::max( 0.0f, 1.0f - ( x - 0.35f ) / 0.65f ), 1.3f ) * ( x < 0.35f ? 1.0f : 1.0f );
            if ( rng.rnd() < env )
            {
                const float f = fBase * rng.range( 0.8f, 1.3f );
                Mono        c = click( rng, f, rng.range( 0.9f, 1.6f ), rng.range( 0.004f, 0.008f ) );
                out.add( c, t, 0.5f * ( 0.4f + 0.6f * rng.rnd() ), pan + 0.06f * rng.white() );
            }
            t += pace * rng.range( 0.75f, 1.3f );
        }
    }
    lowpass( out, 5200.0f );
    reverb( out, 0.35f, 0.6f, 0.12f, 0.5f );
    return out;
}

/** @brief A small crowd's soft "ooh": voices on an "oo" vowel, rising and falling a little. */
Stereo ooh( Rng &rng )
{
    const float dur = 1.5f;
    Stereo      out( static_cast<size_t>( dur * Rate ) );
    const float base[5] = { 196.0f, 247.0f, 294.0f, 330.0f, 392.0f };
    for ( int v = 0; v < 5; ++v )
    {
        const size_t n = static_cast<size_t>( dur * Rate );
        Mono         m( n );
        Svf          f1, f2;
        f1.set( 330.0f + 30.0f * rng.white(), 5.0f );
        f2.set( 800.0f + 60.0f * rng.white(), 6.0f );
        float        ph = 0.0f;
        const float  f0 = base[v] * rng.range( 0.98f, 1.02f ), delay = rng.range( 0.0f, 0.12f ), lead = rng.range( 0.9f, 1.1f );
        for ( size_t i = 0; i < n; ++i )
        {
            const float t = static_cast<float>( i ) / Rate - delay;
            if ( t < 0.0f ) continue;
            // Up a whole step and then a slow sigh back down.
            const float pitch = f0 * ( 1.0f + 0.09f * std::sin( Pi * std::min( t / 1.0f, 1.0f ) ) - 0.03f * std::max( t - 0.6f, 0.0f ) );
            ph += pitch / Rate;
            ph -= std::floor( ph );
            const float saw = 2.0f * ph - 1.0f;
            f1.run( saw + 0.15f * rng.white() );
            f2.run( saw + 0.15f * rng.white() );
            const float env = std::pow( std::max( 0.0f, std::sin( Pi * std::min( t / ( 1.2f * lead ), 1.0f ) ) ), 1.5f );
            m[i] = ( f1.m_band + 0.45f * f2.m_band ) * env * 0.35f;
        }
        out.add( m, 0.0, 0.6f, 0.2f + 0.15f * static_cast<float>( v ) );
    }
    lowpass( out, 2800.0f );
    reverb( out, 0.45f, 0.5f, 0.2f, 0.7f );
    return out;
}

}   // namespace

const char *soundName( SoundE s )
{
    static const char *names[] = { "swing", "hit_wood", "hit_iron", "hit_putt", "perfect", "bounce", "bounce_hard", "sand", "splash",
                                   "leaves", "trunk", "flagstick", "cup", "lip_out", "meter", "menu_move", "menu_select", "cheer", "aww",
                                   "chirp", "quack", "plop", "squeak", "hit_wedge", "hit_sand", "bounce_green", "bounce_rough", "roll",
                                   "meter_confirm", "menu_back", "toast", "applause_s", "applause_m", "applause_l", "ooh", "jingle_par",
                                   "jingle_birdie", "jingle_eagle", "jingle_ace", "motif_bogey", "sting_hole", "sting_unlock", "fanfare_round" };
    static_assert( sizeof( names ) / sizeof( names[0] ) == static_cast<size_t>( SoundE::COUNT ), "a name for every sound" );
    const int i = static_cast<int>( s );
    return i >= 0 && i < static_cast<int>( SoundE::COUNT ) ? names[i] : "?";
}

Stereo renderSfx( SoundE s, float strength, uint32_t seed )
{
    const float k = std::clamp( strength, 0.0f, 1.0f );
    Rng         rng( seed * 6007u + static_cast<uint32_t>( s ) * 131u + 17u );
    Stereo      out;
    float       peak = 0.5f;      // the level at full strength
    bool        loud = true;      // the strength scales the loudness (else it shapes the sound)
    auto        mono = [&]( const Mono &m, double at, float gain = 1.0f, float pan = 0.5f ) { out.add( m, at, gain, pan ); };
    switch ( s )
    {
    case SoundE::SWING:
    {
        // The club's speed: slower is a soft, low "fwoo"; faster a higher, shorter "fwip".
        const float dur = 0.42f - 0.17f * k;
        mono( whoosh( rng, dur, 250.0f + 300.0f * k, 900.0f + 2600.0f * k, 1.1f, 0.55f ), 0.0, 1.0f );
        mono( whoosh( rng, dur * 0.9f, 120.0f, 380.0f + 200.0f * k, 0.9f, 0.5f ), 0.0, 0.5f );
        peak = 0.12f + 0.30f * k;
        loud = false;
        break;
    }
    case SoundE::HIT_WOOD:
    {
        // A driver: a sharp crack on top of a hollow wooden body.
        mono( click( rng, 3200.0f + 1800.0f * k, 1.3f, 0.0035f ), 0.0, 0.9f );
        mono( ringVoice( 0.4f, 1.0f, { { 300.0f, 0.7f, 0.07f }, { 760.0f, 0.55f, 0.04f }, { 1650.0f, 0.3f, 0.02f }, { 3300.0f, 0.12f, 0.01f } } ), 0.0, 0.8f );
        mono( glideVoice( 0.2f, 130.0f, 70.0f, 0.002f, 0.05f, 0.1f ), 0.0, 0.7f );
        mono( click( rng, 700.0f, 0.7f, 0.03f, FilterE::LOW ), 0.001, 0.25f );
        peak = 0.9f;
        break;
    }
    case SoundE::HIT_IRON:
    {
        // An iron: a bright click, a ping of metal and a whisper of turf.
        mono( click( rng, 4300.0f, 2.0f, 0.003f ), 0.0, 0.8f );
        mono( ringVoice( 0.3f, 1.0f, { { 2450.0f, 0.35f, 0.03f }, { 3900.0f, 0.22f, 0.02f }, { 5600.0f, 0.1f, 0.012f }, { 900.0f, 0.3f, 0.025f } } ), 0.0, 0.7f );
        mono( noiseVoice( rng, 0.18f, 900.0f, 500.0f, 0.7f, FilterE::LOW, 0.004f, 0.045f ), 0.004, 0.45f );
        peak = 0.8f;
        break;
    }
    case SoundE::HIT_WEDGE:
    {
        // A wedge: a short, soft thump with a little click.
        mono( ringVoice( 0.3f, 1.0f, { { 230.0f, 0.8f, 0.05f }, { 640.0f, 0.3f, 0.02f }, { 1500.0f, 0.1f, 0.01f } } ), 0.0, 0.9f );
        mono( noiseVoice( rng, 0.16f, 1300.0f, 600.0f, 0.7f, FilterE::LOW, 0.003f, 0.04f ), 0.002, 0.5f );
        mono( click( rng, 2400.0f, 1.4f, 0.0035f ), 0.0, 0.35f );
        peak = 0.75f;
        break;
    }
    case SoundE::HIT_SAND:
    {
        // A bunker blast: the club's thump and a splash of sand in the air.
        mono( glideVoice( 0.22f, 160.0f, 80.0f, 0.003f, 0.05f, 0.15f ), 0.0, 0.8f );
        mono( noiseVoice( rng, 0.45f, 2600.0f, 700.0f, 0.6f, FilterE::BAND, 0.012f, 0.13f ), 0.0, 0.75f );
        mono( grains( rng, 0.6f, 70, 3500.0f, 7500.0f, 0.2f, 1.7f ), 0.02, 1.0f );
        mono( click( rng, 1800.0f, 0.9f, 0.01f ), 0.0, 0.3f );
        peak = 0.8f;
        break;
    }
    case SoundE::HIT_PUTT:
    {
        // The putter: a wooden "tock".
        mono( ringVoice( 0.2f, 1.0f, { { 640.0f, 1.0f, 0.03f }, { 1500.0f, 0.35f, 0.012f }, { 2900.0f, 0.12f, 0.006f } } ), 0.0, 1.0f );
        mono( click( rng, 3800.0f, 1.2f, 0.002f ), 0.0, 0.25f );
        peak = 0.55f;
        break;
    }
    case SoundE::PERFECT:
    {
        // A perfect strike: a little glockenspiel sparkle going up.
        const float f[5] = { 1046.5f, 1318.5f, 1568.0f, 2093.0f, 2637.0f };
        for ( int i = 0; i < 5; ++i ) mono( bell( f[i], 1.6f, 0.55f + 0.08f * static_cast<float>( i ) ), 0.065 * i, 0.8f, 0.4f + 0.05f * static_cast<float>( i ) );
        reverb( out, 0.6f, 0.4f, 0.3f, 1.2f );
        peak = 0.32f;
        loud = false;
        break;
    }
    case SoundE::BOUNCE:
    {
        // A thud on the fairway.
        mono( glideVoice( 0.16f, 150.0f, 70.0f, 0.002f, 0.04f, 0.1f ), 0.0, 1.0f );
        mono( click( rng, 500.0f, 0.7f, 0.02f, FilterE::LOW ), 0.0, 0.5f );
        mono( noiseVoice( rng, 0.14f, 3200.0f, 2200.0f, 0.8f, FilterE::BAND, 0.004f, 0.03f ), 0.002, 0.12f + 0.2f * k );
        peak = 0.55f;
        break;
    }
    case SoundE::BOUNCE_GREEN:
    {
        // A soft little bounce on the green.
        mono( glideVoice( 0.12f, 190.0f, 120.0f, 0.002f, 0.022f, 0.05f ), 0.0, 0.8f );
        mono( click( rng, 900.0f, 0.7f, 0.012f, FilterE::LOW ), 0.0, 0.3f );
        peak = 0.32f;
        break;
    }
    case SoundE::BOUNCE_ROUGH:
    {
        // Into the rough: a rustle of long grass and a dull thump.
        mono( noiseVoice( rng, 0.4f, 3000.0f, 1800.0f, 0.8f, FilterE::BAND, 0.012f, 0.09f ), 0.0, 0.7f );
        mono( noiseVoice( rng, 0.3f, 1500.0f, 900.0f, 0.8f, FilterE::BAND, 0.02f, 0.08f ), 0.03, 0.4f );
        mono( glideVoice( 0.14f, 110.0f, 70.0f, 0.003f, 0.035f ), 0.0, 0.5f );
        mono( grains( rng, 0.3f, 14, 4000.0f, 8000.0f, 0.12f, 1.3f ), 0.01, 1.0f );
        peak = 0.4f;
        break;
    }
    case SoundE::BOUNCE_HARD:
    {
        // On the gravel path: a dry clack and a little skitter.
        mono( click( rng, 2100.0f, 2.5f, 0.005f ), 0.0, 0.8f );
        mono( ringVoice( 0.15f, 1.0f, { { 950.0f, 0.5f, 0.012f }, { 1800.0f, 0.3f, 0.008f } } ), 0.0, 0.7f );
        mono( click( rng, 2500.0f, 2.0f, 0.004f ), 0.045, 0.35f );
        mono( grains( rng, 0.15f, 8, 3000.0f, 6000.0f, 0.15f, 1.0f ), 0.02, 1.0f );
        peak = 0.5f;
        break;
    }
    case SoundE::SAND:
    {
        // The ball into a bunker: a soft puff of sand.
        mono( noiseVoice( rng, 0.4f, 1800.0f, 500.0f, 0.6f, FilterE::LOW, 0.012f, 0.1f ), 0.0, 0.8f );
        mono( grains( rng, 0.35f, 25, 3500.0f, 7000.0f, 0.15f, 1.5f ), 0.01, 1.0f );
        mono( glideVoice( 0.1f, 100.0f, 60.0f, 0.004f, 0.03f ), 0.0, 0.4f );
        peak = 0.4f;
        break;
    }
    case SoundE::SPLASH:
    {
        // Water: a plunk and a splash; the speed makes it bigger, with drops falling after.
        mono( noiseVoice( rng, 0.8f, 1100.0f, 500.0f, 0.7f, FilterE::BAND, 0.004f, 0.06f + 0.12f * k ), 0.0, 0.8f );
        mono( noiseVoice( rng, 0.7f, 5200.0f, 3000.0f, 0.8f, FilterE::HIGH, 0.004f, 0.05f + 0.1f * k ), 0.0, 0.18f + 0.22f * k );
        mono( glideVoice( 0.3f, 300.0f - 80.0f * k, 120.0f, 0.004f, 0.08f, 0.1f ), 0.0, 0.4f + 0.4f * k );
        const int drops = 3 + static_cast<int>( 7.0f * k );
        for ( int i = 0; i < drops; ++i )
        {
            const float f = rng.range( 800.0f, 2000.0f );
            mono( glideVoice( 0.07f, f, f * 1.7f, 0.003f, 0.02f ), rng.range( 0.08f, 0.9f ), rng.range( 0.1f, 0.35f ) * ( 0.5f + 0.5f * k ), rng.range( 0.3f, 0.7f ) );
        }
        peak = 0.45f + 0.35f * k;
        loud = false;
        break;
    }
    case SoundE::LEAVES:
    {
        // Through a tree's crown: crinkling leaves.
        mono( noiseVoice( rng, 0.7f, 2800.0f, 4200.0f, 0.7f, FilterE::BAND, 0.07f, 0.2f ), 0.0, 0.4f );
        for ( int i = 0; i < 22; ++i )
            mono( click( rng, rng.range( 3500.0f, 8000.0f ), 1.0f, rng.range( 0.004f, 0.012f ) ), rng.range( 0.0f, 0.55f ), rng.range( 0.15f, 0.6f ), rng.range( 0.3f, 0.7f ) );
        peak = 0.4f;
        break;
    }
    case SoundE::TRUNK:
    {
        // A knock on wood.
        mono( ringVoice( 0.4f, 1.0f, { { 235.0f, 1.0f, 0.07f }, { 520.0f, 0.5f, 0.04f }, { 1100.0f, 0.25f, 0.016f }, { 1900.0f, 0.1f, 0.008f } } ), 0.0, 0.9f );
        mono( click( rng, 900.0f, 1.0f, 0.005f ), 0.0, 0.45f );
        mono( grains( rng, 0.1f, 6, 2500.0f, 5000.0f, 0.1f, 1.0f ), 0.0, 1.0f );
        peak = 0.65f;
        break;
    }
    case SoundE::FLAGSTICK:
    {
        // The flagstick: a thin, ringing "tang".
        mono( ringVoice( 0.9f, 1.0f, { { 1050.0f, 1.0f, 0.16f }, { 2750.0f, 0.5f, 0.08f }, { 4900.0f, 0.2f, 0.03f } } ), 0.0, 0.9f );
        mono( click( rng, 3000.0f, 1.2f, 0.003f ), 0.0, 0.3f );
        reverb( out, 0.3f, 0.5f, 0.12f, 0.3f );
        peak = 0.4f;
        break;
    }
    case SoundE::CUP:
    {
        // The classic: the ball rattles round the cup, faster and fainter, and drops with a hollow plunk.
        const double t[6] = { 0.0, 0.09, 0.155, 0.205, 0.24, 0.265 };
        const float  a[6] = { 0.9f, 0.7f, 0.55f, 0.42f, 0.3f, 0.2f };
        for ( int i = 0; i < 6; ++i )
        {
            const float f = 1.0f + 0.04f * rng.white() - 0.015f * static_cast<float>( i );
            mono( ringVoice( 0.12f, f, { { 1750.0f, 1.0f, 0.013f }, { 3300.0f, 0.4f, 0.007f }, { 900.0f, 0.4f, 0.02f } } ), t[i], a[i] );
            mono( click( rng, 3500.0f, 1.3f, 0.002f ), t[i], a[i] * 0.4f );
        }
        mono( ringVoice( 0.35f, 1.0f, { { 430.0f, 1.0f, 0.07f }, { 950.0f, 0.4f, 0.03f }, { 190.0f, 0.5f, 0.06f } } ), 0.3, 0.9f );
        mono( noiseVoice( rng, 0.2f, 1200.0f, 500.0f, 0.6f, FilterE::LOW, 0.004f, 0.05f ), 0.3, 0.5f );
        mono( ringVoice( 0.15f, 1.0f, { { 650.0f, 1.0f, 0.02f } } ), 0.43, 0.2f );   // the ball settles
        peak = 0.65f;
        break;
    }
    case SoundE::LIP_OUT:
    {
        // Round the rim and out: a few quick ticks and a soft slide.
        const double t[4] = { 0.0, 0.07, 0.115, 0.145 };
        for ( int i = 0; i < 4; ++i )
            mono( ringVoice( 0.1f, 1.0f, { { 1650.0f - 60.0f * static_cast<float>( i ), 1.0f, 0.012f }, { 3100.0f, 0.3f, 0.006f } } ), t[i], 0.7f - 0.1f * static_cast<float>( i ) );
        mono( noiseVoice( rng, 0.3f, 1300.0f, 700.0f, 0.8f, FilterE::BAND, 0.05f, 0.1f ), 0.12, 0.25f );
        peak = 0.4f;
        break;
    }
    case SoundE::ROLL:
    {
        // A short stretch of a ball rolling over grass.
        const float dur = 1.2f;
        Mono        r = noiseVoice( rng, dur, 650.0f, 520.0f, 0.7f, FilterE::BAND, 0.1f, 1.2f );
        Mono        h = noiseVoice( rng, dur, 2600.0f, 2400.0f, 0.8f, FilterE::BAND, 0.1f, 1.2f );
        const float rot = 4.0f + 8.0f * k;
        for ( size_t i = 0; i < r.size(); ++i ) r[i] = ( r[i] + 0.3f * h[i] ) * ( 0.8f + 0.2f * std::sin( TwoPi * rot * static_cast<float>( i ) / Rate ) );
        fadeEnd( r, 0.1f );
        mono( r, 0.0 );
        peak = 0.1f + 0.15f * k;
        break;
    }
    case SoundE::METER:
    {
        // The meter's click: a soft wooden tick; the three clicks step up in pitch with the strength.
        const float f = 700.0f * std::pow( 2.0f, k * 0.9f );
        mono( ringVoice( 0.12f, 1.0f, { { f, 1.0f, 0.02f }, { f * 2.5f, 0.2f, 0.01f } } ), 0.0, 1.0f );
        mono( click( rng, 5000.0f, 1.0f, 0.001f, FilterE::HIGH ), 0.0, 0.1f );
        peak = 0.28f;
        loud = false;
        break;
    }
    case SoundE::METER_CONFIRM:
    {
        mono( marimba( rng, 784.0f, 0.5f, 0.7f ), 0.0, 0.8f );
        mono( marimba( rng, 1174.7f, 0.6f, 0.8f ), 0.07, 0.8f );
        peak = 0.33f;
        loud = false;
        break;
    }
    case SoundE::MENU_MOVE:
    {
        mono( ringVoice( 0.2f, 1.0f, { { 700.0f, 1.0f, 0.04f }, { 1750.0f, 0.25f, 0.014f }, { 2800.0f, 0.08f, 0.006f } } ), 0.0, 1.0f );
        mono( click( rng, 3000.0f, 1.0f, 0.0015f ), 0.0, 0.12f );
        peak = 0.26f;
        loud = false;
        break;
    }
    case SoundE::MENU_SELECT:
    {
        mono( marimba( rng, 659.3f, 0.5f, 0.7f ), 0.0, 0.8f );
        mono( marimba( rng, 987.8f, 0.6f, 0.8f ), 0.075, 0.8f );
        mono( bell( 1318.5f, 0.9f, 0.3f ), 0.075, 0.5f );
        peak = 0.34f;
        loud = false;
        break;
    }
    case SoundE::MENU_BACK:
    {
        mono( marimba( rng, 784.0f, 0.5f, 0.55f ), 0.0, 0.8f );
        mono( marimba( rng, 523.3f, 0.6f, 0.55f ), 0.075, 0.8f );
        peak = 0.28f;
        loud = false;
        break;
    }
    case SoundE::TOAST:
    {
        const float f[3] = { 784.0f, 987.8f, 1174.7f };
        for ( int i = 0; i < 3; ++i ) mono( bell( f[i], 1.4f, 0.4f ), 0.1 * i, 0.9f, 0.5f );
        reverb( out, 0.5f, 0.5f, 0.2f, 0.7f );
        peak = 0.22f;
        loud = false;
        break;
    }
    case SoundE::APPLAUSE_S: out = applause( rng, 1.6f, 14.0f, 3 ), peak = 0.42f; loud = false; break;
    case SoundE::APPLAUSE_M: out = applause( rng, 2.6f, 26.0f, 6 ), peak = 0.5f; loud = false; break;
    case SoundE::APPLAUSE_L: out = applause( rng, 4.0f, 44.0f, 10 ), peak = 0.6f; loud = false; break;
    case SoundE::CHEER:
    {
        // The old "cheer" call: a middling round of applause.
        out = applause( rng, 2.6f, 26.0f, 6 );
        peak = 0.5f;
        loud = false;
        break;
    }
    case SoundE::OOH:
        out = ooh( rng );
        peak = 0.22f;
        loud = false;
        break;
    case SoundE::JINGLE_PAR:
    case SoundE::JINGLE_BIRDIE:
    case SoundE::JINGLE_EAGLE:
    case SoundE::JINGLE_ACE:
    {
        const PieceE sting = s == SoundE::JINGLE_PAR ? PieceE::STING_PAR : s == SoundE::JINGLE_BIRDIE ? PieceE::STING_BIRDIE : s == SoundE::JINGLE_EAGLE ? PieceE::STING_EAGLE : PieceE::STING_ACE;
        out.add( renderPiece( sting, seed ), 0.0, 1.0f );
        const float len = pieceSeconds( sting );
        Rng         arng( seed + 99u );
        const float dur = s == SoundE::JINGLE_PAR ? 1.6f : s == SoundE::JINGLE_BIRDIE ? 2.4f : s == SoundE::JINGLE_EAGLE ? 3.2f : 4.2f;
        out.add( applause( arng, dur, s == SoundE::JINGLE_PAR ? 14.0f : s == SoundE::JINGLE_BIRDIE ? 26.0f : 44.0f, s == SoundE::JINGLE_PAR ? 3 : s == SoundE::JINGLE_BIRDIE ? 6 : 10 ),
                 s == SoundE::JINGLE_PAR ? 0.3 : len * 0.5, s == SoundE::JINGLE_PAR ? 0.45f : 0.7f );
        peak = s == SoundE::JINGLE_PAR ? 0.4f : 0.6f;
        loud = false;
        break;
    }
    case SoundE::MOTIF_BOGEY:
        out = renderPiece( PieceE::STING_BOGEY, seed );
        peak = 0.35f;
        loud = false;
        break;
    case SoundE::STING_HOLE:
        out = renderPiece( PieceE::STING_HOLE, seed );
        peak = 0.3f;
        loud = false;
        break;
    case SoundE::STING_UNLOCK:
        out = renderPiece( PieceE::STING_UNLOCK, seed );
        peak = 0.4f;
        loud = false;
        break;
    case SoundE::FANFARE_ROUND:
    {
        out = renderPiece( PieceE::FANFARE, seed );
        Rng arng( seed + 7u );
        out.add( applause( arng, 4.5f, 44.0f, 10 ), pieceSeconds( PieceE::FANFARE ) * 0.55, 0.6f );
        peak = 0.6f;
        loud = false;
        break;
    }
    case SoundE::AWW:
    {
        // A gentle "aw": the kind descending motif, not the mocking one.
        out = renderPiece( PieceE::STING_BOGEY, seed + 3u );
        peak = 0.3f;
        loud = false;
        break;
    }
    case SoundE::CHIRP:
    {
        const float f = rng.range( 3200.0f, 4600.0f );
        mono( glideVoice( 0.07f, f, f * 1.25f, 0.004f, 0.03f ), 0.0, 0.8f );
        mono( glideVoice( 0.09f, f * 1.15f, f * 0.85f, 0.004f, 0.04f ), 0.1, 0.7f );
        peak = 0.2f;
        break;
    }
    case SoundE::QUACK:
    {
        Mono q = glideVoice( 0.18f, 480.0f, 300.0f, 0.01f, 0.09f, 0.6f );
        const Mono n = noiseVoice( rng, 0.18f, 1100.0f, 900.0f, 3.0f, FilterE::BAND, 0.01f, 0.08f );
        mixInto( q, n, 0.0, 0.5f );
        mono( q, 0.0 );
        peak = 0.22f;
        break;
    }
    case SoundE::PLOP:
    {
        mono( glideVoice( 0.1f, 520.0f, 1100.0f, 0.003f, 0.03f ), 0.0, 0.9f );
        mono( click( rng, 1500.0f, 1.0f, 0.02f, FilterE::LOW ), 0.0, 0.3f );
        peak = 0.3f;
        break;
    }
    case SoundE::SQUEAK:
    {
        mono( glideVoice( 0.07f, 1800.0f, 2600.0f, 0.004f, 0.03f ), 0.0, 0.8f );
        mono( glideVoice( 0.08f, 2500.0f, 2000.0f, 0.004f, 0.03f ), 0.09, 0.6f );
        peak = 0.18f;
        break;
    }
    default: break;
    }
    // Level: the strength changes the loudness of the impacts and landings (a soft one is a third as loud).
    normalizePeak( out, peak * ( loud ? 0.3f + 0.7f * k : 1.0f ) );
    // Never a click at either end: a hair of fade-in and a short fade-out.
    const size_t n = out.size(), fin = std::min<size_t>( n / 2, 20 ), fout = std::min<size_t>( n / 2, static_cast<size_t>( 0.012f * Rate ) );
    for ( size_t i = 0; i < fin; ++i ) out.m_l[i] *= static_cast<float>( i ) / static_cast<float>( fin ), out.m_r[i] *= static_cast<float>( i ) / static_cast<float>( fin );
    for ( size_t i = 0; i < fout; ++i )
    {
        const float g = static_cast<float>( i ) / static_cast<float>( fout );
        out.m_l[n - 1 - i] *= g;
        out.m_r[n - 1 - i] *= g;
    }
    return out;
}

}   // namespace evergreen
