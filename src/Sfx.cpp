/**
 * @file Sfx.cpp
 * @brief The event sounds. Each one is a short recipe: a few filtered noise bursts, decaying partials (wood, metal,
 *        sand), gliding tones (thumps, bubbles) and, for the jingles, the band of Music.cpp.
 * @author Rene Weller
 */
#include "Sfx.h"

#include "Music.h"

#include "Samples.h"

#include <algorithm>
#include <functional>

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

/** @brief A pitch over a call: from `a` to `b` at `at` (0..1 of the call) and on to `c`, gliding exponentially. */
std::function<float( float )> arc( float a, float b, float c, float at, float vibHz = 0.0f, float vib = 0.0f, float dur = 1.0f )
{
    return [=]( float x )
    {
        const float f = x < at ? a * std::pow( b / a, x / std::max( at, 1e-3f ) ) : b * std::pow( c / b, ( x - at ) / std::max( 1.0f - at, 1e-3f ) );
        return vibHz > 0.0f ? f * ( 1.0f + vib * std::sin( TwoPi * vibHz * x * dur ) ) : f;
    };
}

/** @brief A call's loudness: a rise over `att` (0..1), then a fall shaped by `shape` (smaller holds longer). */
std::function<float( float )> swell( float att, float shape )
{
    return [=]( float x ) { return x < att ? std::pow( x / att, 0.7f ) : std::pow( std::max( 0.0f, 1.0f - ( x - att ) / ( 1.0f - att ) ), shape ); };
}

/** @brief A creak: the stick and slip of wood on wood, a run of little pulses through a resonance. */
Mono creak( Rng &rng, float dur, float rate0, float rate1, float hz )
{
    const size_t n = static_cast<size_t>( dur * Rate );
    Mono         out( n, 0.0f );
    Svf          body, body2;
    body.set( hz, 9.0f );
    body2.set( hz * 2.3f, 7.0f );
    float ph = 0.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i ) / static_cast<float>( n );
        ph += ( rate0 + ( rate1 - rate0 ) * x ) * ( 1.0f + 0.25f * rng.white() ) / Rate;
        float kick = 0.0f;
        if ( ph >= 1.0f )
        {
            ph -= 1.0f;
            kick = 0.6f + 0.4f * rng.rnd();
        }
        const float env = std::sin( Pi * x );
        out[i] = ( body.run( kick ) + 0.5f * body2.run( kick ) ) * env;
    }
    fadeEnd( out, 0.02f );
    return out;
}

/** @brief A sheep's bleat ("baa-a-a": a nasal voice pulsing a few times a second). */
Mono bleat( Rng &rng, float &dur )
{
    dur = rng.range( 0.55f, 0.95f );
    const float f0 = rng.range( 290.0f, 380.0f ), pulse = rng.range( 7.5f, 10.5f ), d = dur;
    const float a = f0 * 1.06f, b = f0 * 1.18f, c = f0 * 0.92f;
    auto        pitch = [=]( float x ) { return ( x < 0.15f ? a + ( b - a ) * x / 0.15f : b + ( c - b ) * ( x - 0.15f ) / 0.85f ) * ( 1.0f + 0.035f * std::sin( TwoPi * pulse * x * d ) ); };
    auto        env = [=]( float x )
    {
        const float shape = x < 0.08f ? x / 0.08f : std::pow( std::max( 0.0f, 1.0f - ( x - 0.08f ) / 0.92f ), 0.6f );
        return shape * ( 0.62f + 0.38f * std::sin( TwoPi * pulse * x * d - 1.2f ) );
    };
    const float vowel = rng.range( 0.92f, 1.08f );
    return formantVoice( rng, dur, pitch, env, { { 780.0f * vowel, 3.0f, 1.0f }, { 1250.0f * vowel, 4.0f, 0.75f }, { 2600.0f, 5.0f, 0.35f }, { 3500.0f, 6.0f, 0.15f } }, 0.16f,
                         0.3f, 0.6f );
}

}   // namespace

Mono sheepBleat( Rng &rng, float &dur )
{
    return bleat( rng, dur );
}

namespace
{

/** @brief Which generated file a sound may come from (tools/sfx.txt), nullptr: always the recipe. */
const char *sampleFor( SoundE s )
{
    switch ( s )
    {
    case SoundE::DOG_BARK: return "dog_bark";
    case SoundE::DOG_YIP: return "dog_yip";
    case SoundE::DOG_WHINE: return "dog_whine";
    case SoundE::BADGER_HUFF: return "badger";
    case SoundE::FOX_YIP: return "fox";
    case SoundE::HEDGEHOG_SNIFF: return "hedgehog";
    case SoundE::QUACK:
    case SoundE::DUCK_QUACK: return "duck";
    case SoundE::SHEEP_BLEAT: return "sheep";
    case SoundE::SQUIRREL_CHITTER: return "squirrel";
    case SoundE::STICKER_PEEL: return "sticker_peel";
    case SoundE::PAGE_TURN: return "page_turn";
    case SoundE::MINI_WINDMILL: return "windmill";
    default: return nullptr;
    }
}

}   // namespace

const char *soundName( SoundE s )
{
    static const char *names[] = { "swing", "hit_wood", "hit_iron", "hit_putt", "perfect", "bounce", "bounce_hard", "sand", "splash",
                                   "leaves", "trunk", "flagstick", "cup", "lip_out", "meter", "menu_move", "menu_select", "cheer", "aww",
                                   "chirp", "quack", "plop", "squeak", "hit_wedge", "hit_sand", "bounce_green", "bounce_rough", "roll",
                                   "meter_confirm", "menu_back", "toast", "applause_s", "applause_m", "applause_l", "ooh", "jingle_par",
                                   "jingle_birdie", "jingle_eagle", "jingle_ace", "motif_bogey", "sting_hole", "sting_unlock", "fanfare_round",
                                   "dog_bark", "dog_yip", "dog_whine", "badger_huff", "fox_yip", "hedgehog_sniff", "hedgehog_huff", "duck_quack",
                                   "sheep_bleat", "pet_happy", "sticker_peel", "sticker_stick", "page_turn", "photo_shutter", "photo_pin", "ball_pick",
                                   "mini_rail", "mini_windmill", "mini_cup", "mini_bridge", "frog_jump", "village_bell", "squirrel_chitter",
                                   "sleigh_bells", "snow_bump", "parcel_bump", "firework_rise", "firework_burst", "egg_found", "tusch",
                                   "impact_thump", "impact_snap", "hit_thin", "hit_fat", "putt_pure", "hole_glow" };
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
    case SoundE::DOG_BARK:
    {
        // A dachshund's soft "wuff": a short hoarse call from a deep chest for a small dog, now and then twice.
        const int count = rng.chance( 0.35f ) ? 2 : 1;
        for ( int i = 0; i < count; ++i )
        {
            const float f = rng.range( 400.0f, 500.0f ) * ( i ? 0.94f : 1.0f ), dur = rng.range( 0.13f, 0.19f );
            mono( formantVoice( rng, dur, arc( f, f * 1.3f, f * 0.78f, 0.25f ), swell( 0.1f, 1.3f ),
                                { { 650.0f, 2.5f, 1.0f }, { 1400.0f, 3.5f, 0.75f }, { 2500.0f, 4.5f, 0.35f } }, 0.28f, 0.5f, 0.7f ),
                  0.2 * i, i ? 0.75f : 1.0f );
            mono( noiseVoice( rng, 0.05f, 1600.0f, 900.0f, 1.0f, FilterE::BAND, 0.002f, 0.012f ), 0.2 * i, 0.35f );
        }
        peak = 0.32f;
        break;
    }
    case SoundE::DOG_YIP:
    {
        // Short, bright, happy yips: a breathy onset, a quick leap up and a fall.
        const int count = 1 + rng.index( 3 );
        for ( int i = 0; i < count; ++i )
        {
            const float f = rng.range( 720.0f, 900.0f ) * ( 1.0f + 0.05f * static_cast<float>( i ) ), dur = rng.range( 0.08f, 0.12f );
            mono( formantVoice( rng, dur, arc( f * 0.85f, f * 1.4f, f * 0.75f, 0.22f ), swell( 0.12f, 1.4f ), { { 1500.0f, 2.0f, 1.0f }, { 3000.0f, 3.0f, 0.7f }, { 4400.0f, 4.0f, 0.3f } },
                                0.22f, 0.35f, 0.85f ),
                  0.14 * i, 1.0f - 0.12f * static_cast<float>( i ) );
            mono( noiseVoice( rng, 0.03f, 2500.0f, 1800.0f, 1.0f, FilterE::BAND, 0.001f, 0.008f ), 0.14 * i, 0.25f );
        }
        peak = 0.3f;
        break;
    }
    case SoundE::DOG_WHINE:
    {
        // A happy whine through the nose: one or two long, high, wavering notes, falling away at the end.
        const int count = 1 + rng.index( 2 );
        double    t = 0.0;
        for ( int i = 0; i < count; ++i )
        {
            const float f = rng.range( 680.0f, 860.0f ), dur = rng.range( 0.45f, 0.7f );
            auto        pitch = [=]( float x ) { return f * ( x < 0.7f ? 1.0f + 0.12f * x / 0.7f : 1.12f - 0.3f * ( x - 0.7f ) / 0.3f ) * ( 1.0f + 0.03f * std::sin( TwoPi * 5.5f * x * dur ) ); };
            mono( formantVoice( rng, dur, pitch, swell( 0.15f, 0.6f ), { { 1100.0f, 4.0f, 1.0f }, { 2400.0f, 5.0f, 0.5f }, { 3600.0f, 6.0f, 0.2f } }, 0.15f, 0.08f, 0.5f ), t,
                  0.85f + 0.15f * rng.rnd() );
            t += dur + rng.range( 0.08f, 0.15f );
        }
        peak = 0.24f;
        break;
    }
    case SoundE::BADGER_HUFF:
    {
        // Two or three huffs through the nose, each with a little grunt under it.
        const int count = 2 + rng.index( 2 );
        for ( int i = 0; i < count; ++i )
        {
            const double at = 0.24 * i + 0.03 * rng.rnd();
            mono( noiseVoice( rng, 0.18f, 950.0f, 520.0f, 0.7f, FilterE::LOW, 0.008f, 0.06f ), at, 0.8f );
            const float f = rng.range( 120.0f, 150.0f );
            mono( formantVoice( rng, 0.12f, arc( f, f * 1.1f, f * 0.85f, 0.2f ), swell( 0.15f, 1.4f ), { { 420.0f, 2.0f, 1.0f }, { 950.0f, 3.0f, 0.4f } }, 0.55f, 0.7f,
                                0.3f ),
                  at, 0.6f );
        }
        peak = 0.35f;
        break;
    }
    case SoundE::FOX_YIP:
    {
        // A fox cub's squeaky, slightly hoarse yip, once or twice.
        const int count = rng.chance( 0.5f ) ? 2 : 1;
        for ( int i = 0; i < count; ++i )
        {
            const float f = rng.range( 1000.0f, 1200.0f ), dur = rng.range( 0.11f, 0.16f );
            mono( formantVoice( rng, dur, arc( f, f * 1.5f, f * 0.8f, 0.35f ), swell( 0.12f, 1.2f ), { { 1700.0f, 3.0f, 1.0f }, { 3300.0f, 4.0f, 0.55f } }, 0.3f,
                                0.45f, 0.7f ),
                  0.21 * i, i ? 0.8f : 1.0f );
        }
        peak = 0.23f;
        break;
    }
    case SoundE::HEDGEHOG_SNIFF:
    {
        // A quick run of tiny sniffs, the last a little snort.
        const int count = 4 + rng.index( 4 );
        const float pace = rng.range( 0.1f, 0.13f );
        for ( int i = 0; i < count; ++i )
            mono( noiseVoice( rng, 0.06f, rng.range( 3800.0f, 5200.0f ), rng.range( 2800.0f, 3800.0f ), 1.4f, FilterE::BAND, 0.006f, 0.016f ),
                  pace * i * ( 1.0f + 0.12f * rng.white() ), rng.range( 0.55f, 1.0f ) );
        mono( noiseVoice( rng, 0.09f, 1500.0f, 800.0f, 1.2f, FilterE::BAND, 0.004f, 0.025f ), pace * count + 0.04, 0.8f );
        peak = 0.22f;
        break;
    }
    case SoundE::HEDGEHOG_HUFF:
    {
        // A few soft puffs and snorts: "pff-pff-pff".
        const int count = 2 + rng.index( 3 );
        for ( int i = 0; i < count; ++i )
        {
            const double at = 0.095 * i;
            mono( noiseVoice( rng, 0.08f, 1900.0f, 900.0f, 1.2f, FilterE::BAND, 0.003f, 0.028f ), at, 0.9f );
            mono( formantVoice( rng, 0.06f, arc( 230.0f, 250.0f, 200.0f, 0.3f ), swell( 0.2f, 1.2f ), { { 700.0f, 3.0f, 1.0f }, { 1600.0f, 4.0f, 0.4f } }, 0.8f, 0.5f,
                                0.4f ),
                  at, 0.4f );
        }
        peak = 0.25f;
        break;
    }
    case SoundE::QUACK:
    case SoundE::DUCK_QUACK:
    {
        // A mallard's nasal, buzzy "quack", closing at the end; the companion now and then quacks two or three times.
        const int count = s == SoundE::QUACK ? 1 : 1 + rng.index( 3 );
        for ( int i = 0; i < count; ++i )
        {
            const float f = rng.range( 290.0f, 360.0f ), dur = rng.range( 0.15f, 0.22f );
            auto        env = []( float x ) { return x < 0.06f ? x / 0.06f : x < 0.62f ? 1.0f - 0.25f * ( x - 0.06f ) / 0.56f : 0.75f * std::pow( 1.0f - ( x - 0.62f ) / 0.38f, 0.5f ); };
            mono( formantVoice( rng, dur, arc( f * 1.08f, f, f * 0.86f, 0.25f ), env, { { 1050.0f, 4.0f, 1.0f }, { 1750.0f, 5.0f, 0.7f }, { 2750.0f, 6.0f, 0.4f } }, 0.12f,
                                0.5f, 0.9f ),
                  0.25 * i, 1.0f - 0.18f * static_cast<float>( i ) );
        }
        peak = 0.22f + ( s == SoundE::DUCK_QUACK ? 0.06f : 0.0f );
        break;
    }
    case SoundE::SHEEP_BLEAT:
    {
        float dur = 0.0f;
        mono( bleat( rng, dur ), 0.0 );
        peak = 0.3f;
        break;
    }
    case SoundE::PET_HAPPY:
    {
        // Two strokes over soft fur and a little happy wiggle of notes going up.
        mono( noiseVoice( rng, 0.32f, 1300.0f, 700.0f, 0.6f, FilterE::LOW, 0.07f, 0.12f ), 0.0, 0.55f, 0.45f );
        mono( noiseVoice( rng, 0.32f, 1200.0f, 650.0f, 0.6f, FilterE::LOW, 0.07f, 0.12f ), 0.27, 0.5f, 0.55f );
        const float f[4] = { 784.0f, 987.8f, 1174.7f, 1568.0f };
        for ( int i = 0; i < 4; ++i ) mono( marimba( rng, f[i], 0.4f, 0.45f + 0.08f * static_cast<float>( i ) ), 0.16 + 0.065 * i, 0.55f, 0.35f + 0.1f * static_cast<float>( i ) );
        reverb( out, 0.35f, 0.5f, 0.15f, 0.4f );
        peak = 0.26f;
        loud = false;
        break;
    }
    case SoundE::STICKER_PEEL:
    {
        // The glue letting go: a crackle that runs along as the band of noise rises.
        mono( noiseVoice( rng, 0.42f, 1800.0f, 5200.0f, 1.1f, FilterE::BAND, 0.09f, 0.11f ), 0.0, 0.35f );
        mono( grains( rng, 0.33f, 64, 2500.0f, 7500.0f, 0.3f, 0.85f ), 0.02, 1.0f );   // done before the band fades
        peak = 0.22f;
        loud = false;
        break;
    }
    case SoundE::STICKER_STICK:
    {
        // Pressed on: a soft pat, and the thumb smoothing it down.
        mono( glideVoice( 0.08f, 190.0f, 110.0f, 0.002f, 0.025f ), 0.0, 0.8f );
        mono( noiseVoice( rng, 0.06f, 2200.0f, 900.0f, 0.8f, FilterE::LOW, 0.002f, 0.014f ), 0.0, 0.6f );
        mono( noiseVoice( rng, 0.2f, 1400.0f, 2600.0f, 0.9f, FilterE::BAND, 0.04f, 0.06f ), 0.08, 0.3f );
        peak = 0.3f;
        loud = false;
        break;
    }
    case SoundE::PAGE_TURN:
    {
        // A page lifted and laid over: a papery swish, a few crinkles, a soft flap at the end.
        const float dur = rng.range( 0.38f, 0.48f );
        mono( whoosh( rng, dur, 800.0f, 3600.0f, 0.9f, 0.45f ), 0.0, 0.8f );
        mono( grains( rng, dur * 0.9f, 26, 3000.0f, 7000.0f, 0.12f, 1.0f ), 0.0, 1.0f );
        mono( noiseVoice( rng, 0.08f, 1300.0f, 700.0f, 0.7f, FilterE::LOW, 0.003f, 0.025f ), dur * 0.85f, 0.6f );
        peak = 0.22f;
        loud = false;
        break;
    }
    case SoundE::PHOTO_SHUTTER:
    {
        // An instant camera: the shutter's click-clack, then its little motor pushing the print out.
        mono( click( rng, 3000.0f, 2.0f, 0.003f ), 0.0, 0.8f );
        mono( ringVoice( 0.06f, 1.0f, { { 1900.0f, 0.5f, 0.01f }, { 4300.0f, 0.3f, 0.006f } } ), 0.0, 0.6f );
        mono( click( rng, 1900.0f, 2.0f, 0.004f ), 0.055, 0.6f );
        {
            const float  dur = rng.range( 0.55f, 0.7f );
            const size_t n = static_cast<size_t>( dur * Rate );
            Mono         m( n );
            Svf          f;
            f.set( 900.0f, 1.5f );
            float ph = 0.0f;
            for ( size_t i = 0; i < n; ++i )
            {
                const float x = static_cast<float>( i ) / static_cast<float>( n );
                ph += 118.0f * ( 1.0f + 0.04f * std::sin( Pi * x ) ) / Rate;
                ph -= std::floor( ph );
                const float buzz = ( 2.0f * ph - 1.0f ) * 0.6f + 0.4f * rng.white();
                const float env = std::min( x / 0.08f, 1.0f ) * std::min( ( 1.0f - x ) / 0.12f, 1.0f );
                m[i] = f.run( buzz ) * env * ( 0.8f + 0.2f * std::sin( TwoPi * 41.0f * static_cast<float>( i ) / Rate ) );
            }
            mono( m, 0.13, 0.45f );
            mono( noiseVoice( rng, 0.12f, 2400.0f, 1400.0f, 0.8f, FilterE::BAND, 0.02f, 0.04f ), 0.13 + dur - 0.06, 0.25f );
        }
        peak = 0.4f;
        loud = false;
        break;
    }
    case SoundE::PHOTO_PIN:
    {
        // A pin pushed into cork: a tiny metal tick and a dull little thunk.
        mono( ringVoice( 0.05f, 1.0f, { { 3300.0f, 0.6f, 0.006f }, { 5200.0f, 0.3f, 0.004f } } ), 0.0, 0.5f );
        mono( click( rng, 4200.0f, 1.5f, 0.0015f ), 0.0, 0.3f );
        mono( glideVoice( 0.07f, 250.0f, 150.0f, 0.002f, 0.018f ), 0.012, 0.7f );
        mono( noiseVoice( rng, 0.06f, 900.0f, 600.0f, 0.7f, FilterE::LOW, 0.002f, 0.015f ), 0.012, 0.5f );
        peak = 0.22f;
        loud = false;
        break;
    }
    case SoundE::BALL_PICK:
    {
        // A soft, round blip going up, and a bright little bar on top.
        mono( glideVoice( 0.1f, 880.0f, 1320.0f, 0.002f, 0.04f, 0.15f ), 0.0, 0.8f );
        mono( marimba( rng, 1318.5f, 0.3f, 0.6f ), 0.03, 0.6f );
        peak = 0.24f;
        loud = false;
        break;
    }
    case SoundE::MINI_RAIL:
    {
        // The ball off a wooden rail: a hollow "bonk" of a board.
        const float f = rng.range( 0.94f, 1.06f );
        mono( ringVoice( 0.25f, f, { { 410.0f, 1.0f, 0.045f }, { 1040.0f, 0.5f, 0.02f }, { 2300.0f, 0.25f, 0.01f }, { 3700.0f, 0.1f, 0.006f } } ), 0.0, 0.9f );
        mono( click( rng, 2500.0f, 1.4f, 0.002f ), 0.0, 0.35f );
        mono( glideVoice( 0.1f, 160.0f, 100.0f, 0.002f, 0.03f ), 0.0, 0.4f );
        peak = 0.55f;
        break;
    }
    case SoundE::MINI_WINDMILL:
    {
        // A sail sweeping past and the axle creaking as it turns.
        mono( whoosh( rng, rng.range( 0.6f, 0.75f ), 260.0f, 1300.0f, 0.8f, 0.5f ), 0.0, 0.7f );
        mono( creak( rng, rng.range( 0.45f, 0.6f ), rng.range( 30.0f, 40.0f ), rng.range( 55.0f, 70.0f ), rng.range( 560.0f, 720.0f ) ), 0.12, 0.35f, 0.4f );
        peak = 0.35f;
        loud = false;
        break;
    }
    case SoundE::MINI_CUP:
    {
        // Into the cup in the felt: a short, damped rattle and a dull drop.
        mono( ringVoice( 0.08f, 1.0f, { { 900.0f, 1.0f, 0.012f }, { 2100.0f, 0.4f, 0.006f } } ), 0.0, 0.5f );
        mono( ringVoice( 0.08f, 1.0f, { { 860.0f, 1.0f, 0.01f }, { 2000.0f, 0.4f, 0.005f } } ), 0.07, 0.3f );
        mono( glideVoice( 0.18f, 300.0f, 160.0f, 0.002f, 0.05f, 0.2f ), 0.12, 0.8f );
        mono( noiseVoice( rng, 0.1f, 700.0f, 400.0f, 0.7f, FilterE::LOW, 0.002f, 0.03f ), 0.12, 0.5f );
        peak = 0.5f;
        break;
    }
    case SoundE::MINI_BRIDGE:
    {
        // Over the little wooden bridge: the planks knocking under the rolling ball (faster with the strength), a hollow rumble.
        const float dur = 0.8f - 0.25f * k, rate = 8.0f + 10.0f * k;
        mono( noiseVoice( rng, dur, 520.0f, 380.0f, 0.7f, FilterE::LOW, 0.06f, dur ), 0.0, 0.45f );
        for ( float t = 0.02f; t < dur - 0.05f; t += 1.0f / rate )
            mono( ringVoice( 0.06f, rng.range( 0.92f, 1.08f ), { { 300.0f, 1.0f, 0.02f }, { 760.0f, 0.4f, 0.01f }, { 1500.0f, 0.15f, 0.005f } } ), t,
                  rng.range( 0.4f, 0.65f ) * std::sin( Pi * std::min( 1.0f, t / dur + 0.1f ) ) );
        peak = 0.4f;
        break;
    }
    case SoundE::FROG_JUMP:
    {
        // A frog's short croak, the leap, and its plop into the pond with a few drops after.
        const float f = rng.range( 150.0f, 190.0f );
        mono( formantVoice( rng, 0.1f, arc( f, f * 1.1f, f * 0.85f, 0.3f ), swell( 0.1f, 1.0f ), { { 520.0f, 4.0f, 1.0f }, { 1400.0f, 5.0f, 0.5f } }, 0.2f, 0.7f, 0.8f ),
              0.0, 0.5f );
        const double at = rng.range( 0.17f, 0.24f );
        mono( glideVoice( 0.1f, 460.0f, 1150.0f, 0.003f, 0.03f ), at, 0.9f );
        mono( click( rng, 1500.0f, 1.0f, 0.02f, FilterE::LOW ), at, 0.3f );
        for ( int i = 0; i < 3; ++i )
        {
            const float d = rng.range( 900.0f, 1800.0f );
            mono( glideVoice( 0.05f, d, d * 1.6f, 0.003f, 0.015f ), at + rng.range( 0.08f, 0.3f ), rng.range( 0.1f, 0.25f ), rng.range( 0.3f, 0.7f ) );
        }
        peak = 0.32f;
        break;
    }
    case SoundE::VILLAGE_BELL:
    {
        // One stroke of the village church's bell down in the valley: a bronze bell's partials (hum, prime, the minor
        // third, fifth, nominal ...), a slow beat between the doubled ones, the clapper's strike, the valley's air.
        const float b = rng.range( 560.0f, 640.0f );
        mono( ringVoice( 3.6f, b,
                         { { 0.5f, 0.35f, 1.7f }, { 1.0f, 0.75f, 1.3f }, { 1.003f, 0.25f, 1.2f }, { 1.19f, 0.5f, 0.95f }, { 1.5f, 0.28f, 0.7f }, { 2.0f, 0.7f, 0.9f },
                           { 2.006f, 0.2f, 0.8f }, { 2.51f, 0.22f, 0.5f }, { 2.66f, 0.18f, 0.45f }, { 3.01f, 0.14f, 0.35f }, { 4.03f, 0.07f, 0.25f }, { 5.33f, 0.04f, 0.15f } },
                         0.001f ),
              0.0, 0.8f );
        mono( click( rng, 2800.0f, 1.2f, 0.004f ), 0.0, 0.15f );
        lowpass( out, 4200.0f );
        reverb( out, 0.6f, 0.45f, 0.25f, 1.2f );
        peak = 0.3f;
        loud = false;
        break;
    }
    case SoundE::SLEIGH_BELLS:
    {
        // Small bells on a strap, shaken: many tiny bright rings close together, twice, the second time softer.
        for ( int shake = 0; shake < 2; ++shake )
            for ( int i = 0; i < 16; ++i )
            {
                const float f = rng.range( 2300.0f, 3500.0f ), beat = static_cast<float>( i / 4 ) * 0.17f;
                mono( ringVoice( 0.5f, f, { { 1.0f, 0.8f, 0.14f }, { 1.52f, 0.4f, 0.1f }, { 2.31f, 0.18f, 0.05f } }, 0.002f ), 0.95f * shake + beat + rng.range( 0.0f, 0.045f ),
                      ( shake ? 0.4f : 0.65f ) * ( i / 4 % 2 ? 0.6f : 1.0f ) * rng.range( 0.5f, 1.0f ) );
            }
        lowpass( out, 7000.0f );
        reverb( out, 0.6f, 0.4f, 0.3f, 1.0f );
        peak = 0.2f;
        loud = false;
        break;
    }
    case SoundE::SNOW_BUMP:
    {
        // Packed snow: a dull thump and a crunch, with a few flakes falling after.
        mono( glideVoice( 0.18f, 150.0f, 80.0f, 0.004f, 0.045f, 0.1f ), 0.0, 0.7f );
        mono( click( rng, 520.0f, 0.7f, 0.045f, FilterE::LOW ), 0.0, 0.8f );
        mono( grains( rng, 0.16f, 26, 900.0f, 2600.0f, 0.35f, 1.4f ), 0.004, 0.9f );
        mono( grains( rng, 0.5f, 10, 1800.0f, 4200.0f, 0.12f, 0.8f ), 0.12, 0.5f );
        lowpass( out, 3800.0f );
        peak = 0.45f;
        break;
    }
    case SoundE::PARCEL_BUMP:
    {
        // A cardboard box with wrapping paper round it.
        mono( ringVoice( 0.3f, rng.range( 0.92f, 1.08f ), { { 170.0f, 1.0f, 0.05f }, { 345.0f, 0.55f, 0.032f }, { 610.0f, 0.2f, 0.016f } }, 0.0015f ), 0.0, 0.9f );
        mono( click( rng, 700.0f, 0.8f, 0.012f, FilterE::LOW ), 0.0, 0.4f );
        mono( grains( rng, 0.12f, 14, 2200.0f, 5200.0f, 0.14f, 1.2f ), 0.003, 0.8f );
        peak = 0.42f;
        break;
    }
    case SoundE::FIREWORK_RISE:
    {
        // Far away over the trees: air more than tone.
        const float f = rng.range( 620.0f, 820.0f );
        mono( whoosh( rng, 1.1f, 380.0f, 1150.0f, 1.6f, 0.35f ), 0.0, 0.55f );
        mono( glideVoice( 1.1f, f, f * 1.7f, 0.12f, 0.3f ), 0.0, 0.16f );
        lowpass( out, 2600.0f );
        reverb( out, 0.7f, 0.55f, 0.35f, 0.8f );
        peak = 0.09f * ( 0.4f + 0.6f * k );
        loud = false;
        break;
    }
    case SoundE::FIREWORK_BURST:
    {
        // It opens like a big soft pillow (a slow attack, so nothing startles), then the sparks shimmer down.
        mono( glideVoice( 0.9f, rng.range( 92.0f, 112.0f ), 48.0f, 0.022f, 0.16f, 0.05f ), 0.0, 0.8f );
        mono( noiseVoice( rng, 0.9f, 420.0f, 160.0f, 0.6f, FilterE::LOW, 0.02f, 0.13f ), 0.0, 0.5f );
        for ( int i = 0; i < 26; ++i )
        {
            const float at = 0.16f + 1.7f * std::pow( rng.rnd(), 1.4f ), f = rng.range( 1900.0f, 4300.0f );
            mono( ringVoice( 0.35f, f, { { 1.0f, 0.8f, 0.09f }, { 1.51f, 0.3f, 0.05f } }, 0.004f ), at, 0.055f * ( 1.0f - 0.45f * at ) * rng.range( 0.4f, 1.0f ), rng.range( 0.25f, 0.75f ) );
        }
        lowpass( out, 4600.0f );
        reverb( out, 0.8f, 0.5f, 0.4f, 1.3f );
        peak = 0.2f * ( 0.4f + 0.6f * k );
        loud = false;
        break;
    }
    case SoundE::EGG_FOUND:
    {
        const float notes[3] = { 76.0f, 79.0f, 84.0f };
        for ( int i = 0; i < 3; ++i ) mono( marimba( rng, midiHz( notes[i] ), 0.7f, 0.75f + 0.1f * static_cast<float>( i ) ), 0.075 * i, 0.8f, 0.42f + 0.08f * static_cast<float>( i ) );
        mono( bell( midiHz( 96.0f ), 0.9f, 0.4f ), 0.2, 0.12f );
        reverb( out, 0.35f, 0.5f, 0.16f, 0.4f );
        peak = 0.26f;
        loud = false;
        break;
    }
    case SoundE::TUSCH:
    {
        // ta-ta-ta-taaa: accordion-like pads under glockenspiel, the chord held and let go.
        auto chord = [&]( double at, float dur, float vel, std::initializer_list<float> notes )
        {
            for ( float m : notes )
            {
                mono( pad( midiHz( m ), dur, vel ), at, 0.5f );
                mono( bell( midiHz( m + 12.0f ), 0.9f, vel ), at, 0.22f );
                mono( epiano( midiHz( m ), dur, vel ), at, 0.35f );
            }
            mono( softBass( midiHz( *notes.begin() - 24.0f ), dur + 0.2f, vel ), at, 0.6f );
        };
        chord( 0.0, 0.1f, 0.6f, { 67.0f, 71.0f, 74.0f } );
        chord( 0.17, 0.1f, 0.6f, { 67.0f, 71.0f, 74.0f } );
        chord( 0.34, 0.1f, 0.7f, { 67.0f, 71.0f, 74.0f } );
        chord( 0.51, 1.15f, 0.95f, { 72.0f, 76.0f, 79.0f } );
        for ( int i = 0; i < 10; ++i ) mono( bell( midiHz( 84.0f + 12.0f * rng.rnd() ), 0.5f, 0.3f ), 0.6 + 0.09 * i, 0.06f, rng.range( 0.2f, 0.8f ) );
        reverb( out, 0.45f, 0.5f, 0.2f, 0.9f );
        peak = 0.4f;
        loud = false;
        break;
    }
    case SoundE::SQUIRREL_CHITTER:
    {
        // A quick, cheeky chitter, running faster, and a squeak at the end.
        const int   count = 10 + rng.index( 8 );
        float       t = 0.0f;
        const float base = rng.range( 2300.0f, 2800.0f );
        for ( int i = 0; i < count; ++i )
        {
            const float f = base * rng.range( 0.9f, 1.15f );
            mono( formantVoice( rng, 0.035f, arc( f, f * 1.3f, f * 1.05f, 0.4f ), swell( 0.2f, 1.2f ), { { 3400.0f, 3.0f, 1.0f }, { 6000.0f, 4.0f, 0.35f } }, 0.45f, 0.3f,
                                0.7f ),
                  t, rng.range( 0.55f, 1.0f ) );
            t += rng.range( 0.05f, 0.065f ) * ( 1.0f - 0.25f * static_cast<float>( i ) / static_cast<float>( count ) );
        }
        mono( glideVoice( 0.09f, 2800.0f, 4200.0f, 0.004f, 0.04f, 0.2f ), t + 0.04f, 0.5f );
        peak = 0.22f;
        break;
    }
    case SoundE::IMPACT_THUMP:
    {
        // The push of a ball struck from the middle: a short deep drop and a soft wooden body, no click of its own.
        mono( glideVoice( 0.22f, 118.0f, 52.0f, 0.002f, 0.055f, 0.12f ), 0.0, 1.0f );
        mono( ringVoice( 0.2f, 1.0f, { { 176.0f, 0.6f, 0.05f }, { 352.0f, 0.22f, 0.025f } } ), 0.0, 0.5f );
        peak = 0.62f;
        break;
    }
    case SoundE::IMPACT_SNAP:
    {
        // The ball leaving the face: a dry crack, its short echo from the trees far off.
        mono( click( rng, 2600.0f, 0.9f, 0.0045f ), 0.0, 1.0f );
        mono( click( rng, 5200.0f, 1.2f, 0.002f ), 0.0008, 0.5f );
        mono( ringVoice( 0.12f, 1.0f, { { 1180.0f, 0.5f, 0.014f }, { 2140.0f, 0.3f, 0.009f } } ), 0.0, 0.6f );
        mono( noiseVoice( rng, 0.3f, 1500.0f, 700.0f, 0.7f, FilterE::BAND, 0.03f, 0.08f ), 0.11, 0.05f );
        peak = 0.5f;
        break;
    }
    case SoundE::HIT_THIN:
    {
        // The edge of the club: hard and high, and the shaft goes on humming.
        const float f = rng.range( 0.97f, 1.03f );
        mono( click( rng, 5200.0f, 2.2f, 0.0022f ), 0.0, 0.8f );
        mono( ringVoice( 0.45f, f, { { 1720.0f, 0.7f, 0.06f }, { 2980.0f, 0.5f, 0.045f }, { 4650.0f, 0.25f, 0.02f } } ), 0.0, 0.8f );
        Mono  hum = ringVoice( 0.5f, f, { { 236.0f, 1.0f, 0.13f }, { 472.0f, 0.35f, 0.08f } } );
        for ( size_t i = 0; i < hum.size(); ++i ) hum[i] *= 0.6f + 0.4f * std::sin( TwoPi * 31.0f * static_cast<float>( i ) / Rate );   // the sting in the hands
        mono( hum, 0.004, 0.32f );
        peak = 0.55f;
        break;
    }
    case SoundE::HIT_FAT:
    {
        // The ground first: a dull, heavy thud, then the turf tearing and a few crumbs coming down.
        mono( glideVoice( 0.26f, 96.0f, 46.0f, 0.004f, 0.07f, 0.12f ), 0.0, 1.0f );
        mono( noiseVoice( rng, 0.3f, 520.0f, 240.0f, 0.7f, FilterE::LOW, 0.006f, 0.07f ), 0.0, 0.9f );
        mono( noiseVoice( rng, 0.22f, 1900.0f, 900.0f, 0.8f, FilterE::BAND, 0.02f, 0.06f ), 0.012, 0.22f );
        mono( grains( rng, 0.5f, 16, 700.0f, 1900.0f, 0.16f, 1.2f ), 0.16, 1.0f );
        peak = 0.66f;
        break;
    }
    case SoundE::PUTT_PURE:
    {
        // From the middle of the putter: a warm bar of wood, a fifth over it, gone in half a second.
        mono( ringVoice( 0.6f, 1.0f, { { 392.0f, 1.0f, 0.13f }, { 588.0f, 0.35f, 0.09f }, { 1568.0f, 0.12f, 0.03f } } ), 0.0, 1.0f );
        reverb( out, 0.25f, 0.5f, 0.12f, 0.3f );
        peak = 0.2f;
        break;
    }
    case SoundE::HOLE_GLOW:
    {
        // In: a low, soft swell under the plunk, and three glints rising out of the cup.
        mono( glideVoice( 0.7f, 98.0f, 147.0f, 0.05f, 0.24f, 0.3f ), 0.0, 0.9f );
        const float f[3] = { 784.0f, 1174.7f, 1568.0f };
        for ( int i = 0; i < 3; ++i ) mono( bell( f[i], 1.2f, 0.5f ), 0.1 + 0.07 * i, 0.34f, 0.42f + 0.08f * static_cast<float>( i ) );
        reverb( out, 0.45f, 0.45f, 0.22f, 0.8f );
        peak = 0.3f;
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

Stereo makeSound( SoundE s, float strength, uint32_t seed )
{
    if ( const char *file = sampleFor( s ) )
    {
        // A generated take where tools/make_sfx.py kept one: a variant, a little detuned, softer at low strength.
        Rng  rng( seed * 7919u + static_cast<uint32_t>( s ) );
        Mono m = pickSample( file, seed, 1.0f + 0.04f * rng.white() );
        if ( !m.empty() )
        {
            // The heath's takes are levelled for the far flock (-20 LUFS); the pond's duck a little farther than the
            // companion; the bark and the fox's yip as soft as the other pets.
            const float level = s == SoundE::SHEEP_BLEAT ? 0.6f : s == SoundE::QUACK ? 0.8f : s == SoundE::DOG_BARK || s == SoundE::FOX_YIP ? 0.75f : 1.0f;
            const float k = std::clamp( strength, 0.0f, 1.0f ), gain = ( 0.45f + 0.55f * k ) * level;
            for ( float &x : m ) x *= gain;
            fadeEnd( m, 0.04f );   // a take cut while it still sounds ends softly
            Stereo out;
            out.add( m, 0.0, 0.7071f, 0.5f );   // the centre of add()'s pan has both sides at full: the take's own loudness
            return out;
        }
    }
    return renderSfx( s, strength, seed );
}

}   // namespace evergreen
