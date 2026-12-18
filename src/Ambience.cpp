/**
 * @file Ambience.cpp
 * @brief The soundscape generator: continuous layers (wind, leaves, water, brook, surf, crickets, dry leaves, the rolling
 *        ball) and random events (the birds' phrases, a cuckoo far away, a woodpecker, gulls, cowbells, a marmot's
 *        whistle, a bee passing, an owl).
 * @author Rene Weller
 */
#include "Ambience.h"

#include "Course.h"
#include "Samples.h"
#include "Sfx.h"

#include <algorithm>
#include <array>
#include <mutex>

namespace evergreen
{

using namespace synth;

namespace
{

/** @brief The creatures that sing and sound now and then. */
enum SpeciesE : int
{
    BLACKBIRD = 0,
    TIT,
    BLUETIT,
    CUCKOO,
    WOODPECKER,
    GULL,
    MARMOT,
    COWBELL,
    BEE,
    LARK,         ///< a skylark high over the heath
    SHEEP,        ///< a far bleat
    RAVEN,        ///< a raven's hoarse call
    SWALLOW,      ///< a swallow's twitter
    SPARROW,      ///< house sparrows' chirps
    CHURCHBELL,   ///< the village clock striking the hour, far down the valley
    SPECIES_COUNT
};

/** @brief The courses' characters, indexed by ThemeE. */
struct ThemeSoundS
{
    float m_wind;       ///< how windy it sounds
    float m_leaves;     ///< how much the leaves rustle
    float m_birdRate;   ///< bird events a second
    float m_species[SPECIES_COUNT];   ///< weights
};

const ThemeSoundS Themes[8] = {
    /* PARKLAND */ { 1.0f, 1.0f, 0.20f, { 3, 3, 2, 1.0f, 0.7f, 0, 0, 0, 0 } },
    /* LAKES    */ { 1.0f, 0.5f, 0.15f, { 1, 2.5f, 1.5f, 1.2f, 0.8f, 0, 0, 0, 0 } },
    /* LINKS    */ { 1.4f, 0.1f, 0.15f, { 0.15f, 0.3f, 0, 0, 0, 4, 0, 0, 0 } },
    /* AUTUMN   */ { 1.0f, 1.2f, 0.17f, { 2, 1.5f, 1, 0.6f, 1.5f, 0, 0, 0, 0 } },
    /* ALPINE   */ { 1.1f, 0.25f, 0.13f, { 0.8f, 2, 1, 0.5f, 0, 0, 0.8f, 3, 0 } },
    /* ORCHARD  */ { 0.8f, 1.0f, 0.24f, { 3, 2.5f, 2, 0.7f, 0, 0, 0, 0, 2.5f } },
    /* HEATH    */ { 1.35f, 0.3f, 0.17f, { 0.3f, 0.6f, 0, 0, 0, 0, 0, 0, 1.6f, 3.2f, 1.1f, 0.5f, 0, 0, 0 } },
    /* VINEYARD */ { 0.75f, 1.15f, 0.2f, { 1.8f, 1.2f, 1, 0.4f, 0, 0, 0, 0, 0.7f, 0, 0, 0, 1.6f, 2, 0.4f } } };

/**
 * @brief Adds a smooth tone with a pitch glide and a few harmonics to a mono buffer (a bird's note).
 * @param[in,out] m      the buffer (grown if needed)
 * @param[in]     at     start (s)
 * @param[in]     dur    length (s)
 * @param[in]     f0     start pitch
 * @param[in]     f1     end pitch
 * @param[in]     amp    level
 * @param[in]     h2     second harmonic's level
 * @param[in]     h3     third harmonic's level
 * @param[in]     vibHz  vibrato rate (0 none)
 * @param[in]     vib    vibrato depth (fraction of the pitch)
 * @param[in]     shape  envelope sharpness (smaller is blunter)
 */
void addTone( Mono &m, float at, float dur, float f0, float f1, float amp, float h2 = 0.0f, float h3 = 0.0f, float vibHz = 0.0f, float vib = 0.0f, float shape = 0.6f )
{
    const size_t s0 = static_cast<size_t>( std::max( 0.0f, at ) * Rate ), n = static_cast<size_t>( dur * Rate );
    if ( s0 + n > m.size() ) m.resize( s0 + n, 0.0f );
    float ph = 0.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i ) / static_cast<float>( n );
        const float t = static_cast<float>( i ) / Rate;
        float       f = f0 * std::pow( f1 / f0, x );
        if ( vibHz > 0.0f ) f *= 1.0f + vib * std::sin( TwoPi * vibHz * t );
        ph += TwoPi * f / Rate;
        const float env = std::pow( std::sin( Pi * x ), shape );
        m[s0 + i] += amp * env * ( std::sin( ph ) + h2 * std::sin( 2.0f * ph ) + h3 * std::sin( 3.0f * ph ) );
    }
}

/** @brief Makes a mono sound a far one: darker, a little echo (a valley's, a forest's), and a pan. */
Stereo placed( const Mono &m, float pan, float lowHz, float echoDelay, float echoFeedback, float echoMix )
{
    Stereo s;
    s.add( m, 0.0, 1.0f, pan );
    lowpass( s, lowHz );
    if ( echoMix > 0.0f ) echo( s, echoDelay, echoFeedback, echoMix );
    return s;
}

Stereo blackbird( Rng &rng )
{
    // A relaxed, fluting phrase: a handful of notes that wander, pausing between.
    Mono        m;
    const int   n = 5 + rng.index( 5 );
    float       f = rng.range( 1700.0f, 2500.0f ), t = 0.0f;
    for ( int i = 0; i < n; ++i )
    {
        const float dur = rng.range( 0.09f, 0.32f );
        const float f1 = std::clamp( f * std::pow( 2.0f, rng.range( -0.2f, 0.25f ) ), 1300.0f, 3400.0f );
        addTone( m, t, dur, f, f1, 0.8f, 0.3f, 0.08f, rng.range( 5.0f, 8.0f ), 0.012f, 0.55f );
        t += dur + rng.range( 0.03f, 0.13f );
        f = std::clamp( f1 * std::pow( 2.0f, rng.range( -0.35f, 0.3f ) ), 1300.0f, 3400.0f );
    }
    // The end of the phrase often trails off in a few quick high notes.
    if ( rng.chance( 0.5f ) )
        for ( int i = 0; i < 4; ++i )
        {
            addTone( m, t, 0.05f, 3000.0f - 150.0f * static_cast<float>( i ), 2800.0f, 0.35f, 0.2f, 0.0f, 0.0f, 0.0f, 0.5f );
            t += 0.07f;
        }
    return placed( m, rng.range( 0.15f, 0.85f ), 6500.0f, 0.0f, 0.0f, 0.0f );
}

Stereo tit( Rng &rng )
{
    // A great tit: "tea-cher, tea-cher".
    Mono        m;
    const int   n = 3 + rng.index( 4 );
    const float a = rng.range( 3500.0f, 4000.0f ), b = a * rng.range( 1.22f, 1.35f ), period = rng.range( 0.22f, 0.3f );
    for ( int i = 0; i < n; ++i )
    {
        addTone( m, i * period, 0.085f, a * 1.04f, a * 0.95f, 0.55f, 0.2f, 0.0f, 0.0f, 0.0f, 0.4f );
        addTone( m, i * period + period * 0.5f, 0.075f, b * 1.02f, b * 0.94f, 0.45f, 0.15f, 0.0f, 0.0f, 0.0f, 0.4f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 8000.0f, 0.0f, 0.0f, 0.0f );
}

Stereo blueTit( Rng &rng )
{
    // A blue tit: a few thin "tsee" calls and a trill.
    Mono        m;
    const float f = rng.range( 5600.0f, 6600.0f );
    for ( int i = 0; i < 3; ++i ) addTone( m, i * 0.14f, 0.1f, f * 1.08f, f * 0.95f, 0.4f, 0.1f, 0.0f, 0.0f, 0.0f, 0.5f );
    const size_t s0 = static_cast<size_t>( 0.5f * Rate ), n = static_cast<size_t>( 0.45f * Rate );
    m.resize( s0 + n, 0.0f );
    float ph = 0.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i ) / static_cast<float>( n );
        ph += TwoPi * f * 0.88f * ( 1.0f - 0.1f * x ) / Rate;
        const float am = 0.5f + 0.5f * std::sin( TwoPi * 26.0f * static_cast<float>( i ) / Rate );
        m[s0 + i] += 0.35f * am * std::sin( Pi * x ) * std::sin( ph );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 9000.0f, 0.0f, 0.0f, 0.0f );
}

Stereo cuckoo( Rng &rng )
{
    // Far away in the woods: "cu-ckoo", a falling third, a few times over.
    Mono        m;
    const int   n = 3 + rng.index( 4 );
    const float f = rng.range( 640.0f, 760.0f ), period = rng.range( 0.72f, 0.85f );
    for ( int i = 0; i < n; ++i )
    {
        addTone( m, i * period, 0.2f, f * 1.0f, f * 0.99f, 0.7f, 0.25f, 0.05f, 0.0f, 0.0f, 0.45f );
        addTone( m, i * period + 0.25f, 0.34f, f * 0.8f, f * 0.79f, 0.8f, 0.25f, 0.05f, 0.0f, 0.0f, 0.45f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 1800.0f, rng.range( 0.22f, 0.32f ), 0.3f, 0.3f );
}

Stereo woodpecker( Rng &rng )
{
    // A woodpecker drumming on a far tree: a quick, even run of taps.
    Mono        m;
    const int   n = 9 + rng.index( 8 );
    const float period = rng.range( 0.052f, 0.064f );
    for ( int i = 0; i < n; ++i )
    {
        const float t = i * period * ( 1.0f + 0.01f * rng.white() ), a = 0.6f + 0.4f * rng.rnd();
        Mono        tap = ringVoice( 0.03f, 1.0f, { { 1250.0f, 1.0f, 0.006f }, { 2500.0f, 0.3f, 0.004f }, { 620.0f, 0.5f, 0.01f } } );
        for ( float &x : tap ) x *= a;
        mixInto( m, tap, t, 1.0f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 3200.0f, rng.range( 0.15f, 0.25f ), 0.25f, 0.25f );
}

Stereo gull( Rng &rng )
{
    // A herring gull far over the beach: now a long call (a rising "kyaaa" and a run of falling "kya-kya-kya"), now a
    // few single "kyow"s; a bright, slightly hoarse voice.
    Mono        m;
    const float f = rng.range( 780.0f, 920.0f );
    const auto  cry = [&]( float at, float dur, float a, float b, float c, float peakAt, float gain )
    {
        auto env = []( float x ) { return x < 0.1f ? x / 0.1f : std::pow( std::max( 0.0f, 1.0f - ( x - 0.1f ) / 0.9f ), 0.6f ); };
        auto pitch = [=]( float x ) { return x < peakAt ? a * std::pow( b / a, x / peakAt ) : b * std::pow( c / b, ( x - peakAt ) / ( 1.0f - peakAt ) ); };
        mixInto( m, formantVoice( rng, dur, pitch, env, { { 1800.0f, 3.0f, 1.0f }, { 2900.0f, 4.0f, 0.6f }, { 950.0f, 3.0f, 0.35f } }, 0.18f, 0.4f, 0.8f ), at, gain );
    };
    if ( rng.chance( 0.45f ) )
    {
        cry( 0.0f, rng.range( 0.4f, 0.55f ), f * 0.8f, f * 1.35f, f * 1.1f, 0.55f, 1.0f );
        float     t = 0.65f;
        const int n = 3 + rng.index( 4 );
        for ( int i = 0; i < n; ++i )
        {
            cry( t, rng.range( 0.13f, 0.17f ), f * 1.1f, f * 1.3f, f * 0.95f, 0.3f, 0.9f - 0.08f * static_cast<float>( i ) );
            t += rng.range( 0.19f, 0.24f );
        }
    }
    else
    {
        const int n = 1 + rng.index( 3 );
        float     t = 0.0f;
        for ( int i = 0; i < n; ++i )
        {
            const float d = rng.range( 0.25f, 0.38f );
            cry( t, d, f * 0.95f, f * 1.3f, f * 0.85f, 0.3f, 1.0f );
            t += d + rng.range( 0.15f, 0.45f );
        }
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 4800.0f, rng.range( 0.2f, 0.3f ), 0.2f, 0.2f );
}

Stereo marmot( Rng &rng )
{
    // A marmot's alarm whistle from a far scree slope, with the mountains' echo.
    Mono        m;
    const int   n = 1 + rng.index( 3 );
    const float f = rng.range( 2300.0f, 2700.0f );
    for ( int i = 0; i < n; ++i )
    {
        addTone( m, i * 0.6f, 0.12f, f * 0.9f, f * 1.2f, 0.7f, 0.08f, 0.0f, 0.0f, 0.0f, 0.4f );
        addTone( m, i * 0.6f + 0.1f, 0.28f, f * 1.2f, f * 0.85f, 0.7f, 0.08f, 0.0f, 0.0f, 0.0f, 0.5f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 4500.0f, rng.range( 0.5f, 0.7f ), 0.35f, 0.4f );
}

Stereo cowbells( Rng &rng )
{
    // Cows grazing on a far slope: a few uneven dings of dull, hollow metal.
    Mono        m;
    const int   n = 3 + rng.index( 5 );
    float       t = 0.0f;
    const float base = rng.range( 420.0f, 640.0f );
    for ( int i = 0; i < n; ++i )
    {
        const float f = base * ( rng.chance( 0.3f ) ? 1.12f : 1.0f );
        Mono        d = ringVoice( 1.3f, f, { { 1.0f, 1.0f, 0.22f }, { 2.1f, 0.6f, 0.14f }, { 3.4f, 0.35f, 0.08f }, { 5.7f, 0.12f, 0.04f } }, 0.0008f );
        for ( float &x : d ) x *= 0.5f + 0.5f * rng.rnd();
        mixInto( m, d, t, 1.0f );
        t += rng.range( 0.18f, 0.7f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 3000.0f, rng.range( 0.28f, 0.4f ), 0.3f, 0.25f );
}

Stereo bee( Rng &rng )
{
    // A bee passing by: a soft hum that swells, bends down as it goes by, and fades; it crosses from one side.
    const float dur = rng.range( 3.0f, 5.5f ), f0 = rng.range( 180.0f, 240.0f );
    const size_t n = static_cast<size_t>( dur * Rate );
    Stereo       s( n );
    float        ph = 0.0f;
    const float  dir = rng.chance( 0.5f ) ? 1.0f : -1.0f;
    OnePole      low;
    low.set( 1300.0f );
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i ) / static_cast<float>( n ), t = static_cast<float>( i ) / Rate;
        const float f = f0 * ( 1.03f - 0.06f * x ) * ( 1.0f + 0.02f * std::sin( TwoPi * 3.1f * t ) );
        ph += TwoPi * f / Rate;
        float v = 0.0f;
        for ( int h = 1; h <= 8; ++h ) v += std::sin( static_cast<float>( h ) * ph ) / std::pow( static_cast<float>( h ), 0.9f );
        v = low.run( v * ( 0.7f + 0.3f * std::sin( TwoPi * 24.0f * t ) ) );
        const float env = std::pow( std::sin( Pi * x ), 1.5f );
        const float pan = 0.5f + dir * 0.4f * ( 2.0f * x - 1.0f );
        s.m_l[i] = v * env * std::cos( pan * 1.5708f ) * 0.6f;
        s.m_r[i] = v * env * std::sin( pan * 1.5708f ) * 0.6f;
    }
    return s;
}

Stereo owl( Rng &rng )
{
    // A tawny owl far off: "hoo ... hu-hoooo".
    Mono        m;
    const float f = rng.range( 360.0f, 420.0f );
    addTone( m, 0.0f, 0.4f, f * 1.03f, f * 0.98f, 0.7f, 0.18f, 0.0f, 0.0f, 0.0f, 0.5f );
    addTone( m, 0.95f, 0.16f, f * 1.0f, f * 0.99f, 0.5f, 0.15f, 0.0f, 0.0f, 0.0f, 0.5f );
    addTone( m, 1.22f, 1.0f, f * 1.02f, f * 0.84f, 0.8f, 0.18f, 0.0f, 5.5f, 0.01f, 0.55f );
    return placed( m, rng.range( 0.1f, 0.9f ), 1300.0f, rng.range( 0.35f, 0.5f ), 0.35f, 0.3f );
}

Stereo lark( Rng &rng )
{
    // A skylark's song from far up: an unbroken stream of short syllables (trills, quick sweeps, buzzy notes), each
    // motif repeated two to four times before the next, high and bright, for several seconds.
    const float dur = rng.range( 5.0f, 9.0f );
    Mono        m( static_cast<size_t>( ( dur + 0.5f ) * Rate ), 0.0f );
    float       t = 0.0f;
    while ( t < dur )
    {
        const int   kind = rng.index( 4 ), reps = 2 + rng.index( 3 );
        const float f0 = rng.range( 2600.0f, 4600.0f ), f1 = f0 * rng.range( 0.7f, 1.45f ), len = kind == 0 ? rng.range( 0.12f, 0.3f ) : rng.range( 0.04f, 0.1f );
        const float rateHz = rng.range( 32.0f, 55.0f ), amp = rng.range( 0.5f, 1.0f );
        for ( int r = 0; r < reps && t < dur; ++r )
        {
            const size_t s0 = static_cast<size_t>( t * Rate ), n = static_cast<size_t>( len * Rate );
            if ( s0 + n >= m.size() ) break;
            float ph = 0.0f;
            for ( size_t i = 0; i < n; ++i )
            {
                const float x = static_cast<float>( i ) / static_cast<float>( n ), tt = static_cast<float>( i ) / Rate;
                float       f = f0 * std::pow( f1 / f0, x ), a = std::pow( std::sin( Pi * x ), 0.5f );
                if ( kind == 0 ) a *= 0.5f + 0.5f * std::sin( TwoPi * rateHz * tt );                // a trill
                else if ( kind == 2 ) f *= 1.0f + 0.08f * std::sin( TwoPi * 130.0f * tt );          // a buzzy note
                else if ( kind == 3 ) f = f0 * ( 1.0f + 0.35f * std::sin( Pi * x ) );               // an arched whistle
                ph += TwoPi * f / Rate;
                m[s0 + i] += 0.5f * amp * a * ( std::sin( ph ) + 0.2f * std::sin( 2.0f * ph ) );
            }
            t += len + rng.range( 0.012f, 0.04f );
        }
        t += rng.range( 0.02f, 0.08f );
    }
    // Swelling and fading as the bird drifts in the sky.
    const size_t n = m.size();
    const float  drift = rng.range( 0.3f, 0.7f );
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i ) / static_cast<float>( n );
        m[i] *= std::pow( std::sin( Pi * x ), 0.6f ) * ( 0.75f + 0.25f * std::sin( TwoPi * drift * static_cast<float>( i ) / Rate ) );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 6000.0f, rng.range( 0.3f, 0.45f ), 0.25f, 0.25f );
}

Stereo sheep( Rng &rng )
{
    // One to three bleats from a far flock (SHEEP_BLEAT's voice), over the heath's air.
    Mono        m;
    const int   count = 1 + rng.index( 3 );
    float       at = 0.0f;
    for ( int b = 0; b < count; ++b )
    {
        float dur = 0.0f;
        Mono  one = sheepBleat( rng, dur );
        const float g = b ? rng.range( 0.6f, 1.0f ) : 1.0f;   // another sheep answers, nearer or farther
        mixInto( m, one, at, g );
        at += dur + rng.range( 0.3f, 0.8f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 3200.0f, rng.range( 0.3f, 0.45f ), 0.3f, 0.3f );
}

Stereo raven( Rng &rng )
{
    // A raven: one to three deep, hoarse "kraa"s (a rolling, rough throat with a nasal ring) from a far tree.
    Mono        m;
    const int   count = 1 + rng.index( 3 );
    float       at = 0.0f;
    const float base = rng.range( 360.0f, 470.0f );
    for ( int b = 0; b < count; ++b )
    {
        const float dur = rng.range( 0.28f, 0.45f ), f = base * rng.range( 0.95f, 1.05f );
        auto        pitch = [=]( float x ) { return x < 0.2f ? f * ( 1.0f + 0.12f * x / 0.2f ) : f * 1.12f * std::pow( 0.78f, ( x - 0.2f ) / 0.8f ); };
        auto        env = []( float x ) { return x < 0.08f ? x / 0.08f : std::pow( std::max( 0.0f, 1.0f - ( x - 0.08f ) / 0.92f ), 0.7f ); };
        mixInto( m, formantVoice( rng, dur, pitch, env, { { 820.0f, 2.5f, 1.0f }, { 1450.0f, 3.0f, 0.8f }, { 2350.0f, 4.0f, 0.4f } }, 0.35f, 0.95f, 0.75f ), at, 1.0f );
        at += dur + rng.range( 0.3f, 0.6f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 2800.0f, rng.range( 0.4f, 0.6f ), 0.3f, 0.3f );
}

Stereo swallow( Rng &rng )
{
    // Swallows on the wing: a quick, soft twitter of little glides.
    Mono        m;
    const int   n = 8 + rng.index( 8 );
    float       t = 0.0f;
    for ( int i = 0; i < n; ++i )
    {
        const float f = rng.range( 3200.0f, 5200.0f ), dur = rng.range( 0.035f, 0.09f );
        addTone( m, t, dur, f * rng.range( 0.85f, 1.1f ), f * rng.range( 0.85f, 1.25f ), 0.6f, 0.15f, 0.0f, 0.0f, 0.0f, 0.55f );
        t += dur + rng.range( 0.01f, 0.07f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 6800.0f, rng.range( 0.12f, 0.2f ), 0.2f, 0.18f );
}

Stereo sparrow( Rng &rng )
{
    // House sparrows in a walnut tree: short, unhurried "chirp - chirrup - chirp" notes of a dry, cheerful voice.
    Mono        m;
    const int   n = 4 + rng.index( 6 );
    float       t = 0.0f;
    for ( int i = 0; i < n; ++i )
    {
        const float f = rng.range( 2000.0f, 3300.0f ), dur = rng.range( 0.05f, 0.11f );
        addTone( m, t, dur, f, f * rng.range( 0.8f, 1.3f ), 0.7f, 0.4f, 0.12f, rng.chance( 0.3f ) ? 40.0f : 0.0f, 0.04f, 0.4f );
        t += dur + rng.range( 0.07f, 0.4f );
    }
    return placed( m, rng.range( 0.1f, 0.9f ), 5500.0f, rng.range( 0.12f, 0.2f ), 0.2f, 0.15f );
}

Stereo churchBell( Rng &rng )
{
    // The village clock striking a few hours' worth, far away down the valley: a low bronze bell (hum, prime, the minor
    // third, fifth, nominal and the upper partials, the doubled ones beating slowly), strokes about 2.6 s apart.
    Mono        m;
    const int   strokes = 3 + rng.index( 7 );
    const float hz = rng.range( 300.0f, 360.0f );
    for ( int i = 0; i < strokes; ++i )
    {
        Mono d = ringVoice( 5.0f, hz * ( 1.0f + 0.003f * static_cast<float>( rng.index( 3 ) ) ),
                            { { 0.5f, 0.45f, 2.8f }, { 1.0f, 0.8f, 2.2f }, { 1.004f, 0.3f, 2.0f }, { 1.19f, 0.55f, 1.6f }, { 1.5f, 0.3f, 1.2f }, { 2.0f, 0.7f, 1.4f },
                              { 2.007f, 0.2f, 1.2f }, { 2.51f, 0.22f, 0.8f }, { 2.66f, 0.16f, 0.7f }, { 3.01f, 0.12f, 0.5f }, { 4.03f, 0.06f, 0.3f } },
                            0.0015f );
        const float g = 0.85f + 0.15f * rng.rnd();
        mixInto( m, d, static_cast<double>( i ) * 2.6, g );
    }
    return placed( m, rng.range( 0.15f, 0.85f ), 2200.0f, rng.range( 0.5f, 0.7f ), 0.35f, 0.35f );
}

/** @brief A far creature from a generated take (tools/make_sfx.py) where there is one: the take placed far away. */
bool sampled( SpeciesE e, Rng &rng, Stereo &out )
{
    static const char *files[SPECIES_COUNT] = { nullptr, nullptr, nullptr, nullptr, nullptr, "gull", nullptr, nullptr, nullptr, "lark", "sheep", "raven", nullptr, nullptr, "churchbell" };
    const char         *file = files[e];
    if ( !file || samples( file ).empty() ) return false;
    // The takes are levelled to -20 LUFS; this brings them to the level the synthesized creature has in the mix.
    static const float level[SPECIES_COUNT] = { 0, 0, 0, 0, 0, 4.4f, 0, 0, 0, 1.39f, 2.85f, 2.2f, 0, 0, 7.0f };
    Mono m;
    const int count = e == CHURCHBELL ? 3 + rng.index( 7 ) : e == LARK ? 2 : 1;   // the clock strikes the hours; a lark sings on
    for ( int i = 0; i < count; ++i )
    {
        const Mono one = pickSample( file, rng.next(), 1.0f + ( e == CHURCHBELL ? 0.0f : 0.03f * rng.white() ) );
        const double at = e == CHURCHBELL ? i * 2.6 : std::max( 0.0, static_cast<double>( m.size() ) / Rate - 0.15 );
        mixInto( m, one, at, level[e] );
    }
    const float far = e == CHURCHBELL ? 2600.0f : e == RAVEN || e == SHEEP ? 3600.0f : 6000.0f;
    out = placed( m, rng.range( 0.12f, 0.88f ), far, rng.range( 0.3f, 0.5f ), 0.25f, e == CHURCHBELL ? 0.3f : 0.2f );
    return true;
}

Stereo makeEvent( SpeciesE e, Rng &rng )
{
    Stereo taken;
    if ( sampled( e, rng, taken ) ) return taken;
    switch ( e )
    {
    case BLACKBIRD: return blackbird( rng );
    case TIT: return tit( rng );
    case BLUETIT: return blueTit( rng );
    case CUCKOO: return cuckoo( rng );
    case WOODPECKER: return woodpecker( rng );
    case GULL: return gull( rng );
    case MARMOT: return marmot( rng );
    case COWBELL: return cowbells( rng );
    case BEE: return bee( rng );
    case LARK: return lark( rng );
    case SHEEP: return sheep( rng );
    case RAVEN: return raven( rng );
    case SWALLOW: return swallow( rng );
    case SPARROW: return sparrow( rng );
    case CHURCHBELL: return churchBell( rng );
    default: return bee( rng );
    }
}

/** @brief The loudness of a species' events relative to the others. */
float speciesGain( SpeciesE e )
{
    static const float g[SPECIES_COUNT] = { 0.085f, 0.07f, 0.07f, 0.07f, 0.09f, 0.055f, 0.09f, 0.08f, 0.07f, 0.148f, 0.067f, 0.116f, 0.06f, 0.07f, 0.027f };
    return g[e];
}

/** @brief A playing event. */
struct EventS
{
    Stereo m_data;      ///< the sound
    size_t m_pos = 0;   ///< where it is
    float  m_gain = 0;  ///< level
};

/** @brief The generated rain's level at full rain (its file measures about -27 LUFS, its loudest drops rounded off by tools/make_sfx.py). */
constexpr float RainBedGain = 1.0f;

/** @brief A pool voice for a crackle of dry leaves. */
struct CrackleS
{
    Svf   m_f;
    float m_amp = 0.0f, m_tau = 0.01f, m_age = 1.0f, m_pan = 0.5f;
};

/** @brief A pool voice for a bubble of the brook. */
struct BubbleS
{
    float m_ph = 0.0f, m_f = 600.0f, m_rise = 0.0f, m_amp = 0.0f, m_age = 1.0f, m_len = 0.03f, m_pan = 0.5f;
};

}   // namespace

struct Ambience::Impl
{
    Rng              m_rng;
    AmbienceSceneS   m_scene;
    float            m_wind = 0.3f, m_pond = 0.0f, m_stream = 0.0f, m_evening = 0.0f;   ///< smoothed
    float            m_gust = 0.5f, m_gustTarget = 0.5f, m_gustTimer = 0.0f;
    Svf              m_windLo[2], m_rustle[2], m_whistle;
    OnePole          m_flutter[2];
    Svf              m_waterLo, m_waterBand, m_brook[3];
    OnePole          m_brookMod[3];
    float            m_wave1 = 0.0f, m_wave2 = 0.3f;
    Svf              m_surfLo[2], m_surfHi[2];
    float            m_surfPhase = 0.5f, m_surfPeriod = 9.0f;
    std::array<EventS, 24>   m_events;
    std::array<CrackleS, 8>  m_crackles;
    std::array<BubbleS, 14>  m_bubbles;
    std::array<CrackleS, 32> m_drops;       ///< raindrops on leaves and grass
    std::array<CrackleS, 6>  m_drips;       ///< the last drops falling from the trees after a shower
    Svf                      m_rainHiss[2], m_rainLo[2];
    std::shared_ptr<const Stereo> m_rainBed;   ///< a generated rain on leaves and grass (assets/sound/rain.ogg) where judged better
    size_t                   m_rainBedPos = 0;
    float                    m_rainS = 0.0f, m_breezeS = 0.0f, m_bowS = 0.0f, m_wet = 0.0f;   ///< smoothed rain, breeze, rainbow; how wet the trees still are
    float            m_time = 0.0f;
    /** @brief An event the audio thread wants rendered (by service(), not in the audio thread). */
    struct RequestS
    {
        int   m_kind;   ///< a SpeciesE, or Owl, or Plip
        float m_gain;   ///< level
    };
    static constexpr int Owl = 100, Plip = 101;
    std::mutex             m_lock;           ///< guards the two lists
    std::vector<RequestS>  m_requests;       ///< asked for
    std::vector<EventS>    m_incoming;       ///< rendered, waiting for the audio thread
    Rng                    m_srng{ 99u };    ///< the renderer's random source (service() only)
    float            m_birdTimer = 1.0f, m_owlTimer = 8.0f, m_plipTimer = 3.0f, m_cowTimer = 20.0f;
    float            m_cricketPhase[3] = {}, m_cricketT[3] = { 0.0f, 0.4f, 0.8f }, m_cricketPeriod[3] = { 0.9f, 1.1f, 0.7f };
    float            m_cricketHz[3] = { 4600.0f, 5000.0f, 4300.0f };
    float            m_rollSpeed = 0.0f, m_rollTarget = 0.0f, m_rollPhase = 0.0f;
    int              m_rollHard = 0;
    Svf              m_rollLo, m_rollHiF;

    explicit Impl( uint32_t seed ) : m_rng( seed )
    {
        for ( int c = 0; c < 2; ++c ) m_flutter[c].set( 22.0f );
        for ( int c = 0; c < 3; ++c ) m_brookMod[c].set( 3.0f + 2.0f * static_cast<float>( c ) );
        m_surfPeriod = m_rng.range( 7.0f, 11.0f );
        m_plipTimer = m_rng.range( 1.0f, 4.0f );
        m_birdTimer = m_rng.range( 0.3f, 2.0f );
        m_owlTimer = m_rng.range( 3.0f, 12.0f );
        m_rainBed = sampleLoop( "rain" );
    }

    /** @brief Starts an event in a free slot (or the oldest). */
    void start( Stereo &&s, float gain )
    {
        EventS *slot = nullptr;
        for ( EventS &e : m_events )
            if ( e.m_pos >= e.m_data.size() )
            {
                slot = &e;
                break;
            }
        if ( !slot ) slot = &m_events[0];
        slot->m_data = std::move( s );
        slot->m_pos = 0;
        slot->m_gain = gain;
    }

    /** @return the weights of the species now (theme, mood) */
    void weights( float *w ) const
    {
        const ThemeSoundS &th = Themes[std::clamp( m_scene.m_theme, 0, 7 )];
        for ( int i = 0; i < SPECIES_COUNT; ++i ) w[i] = th.m_species[i];
        const int mood = m_scene.m_mood;
        if ( mood == 3 )   // evening: a late blackbird, the rest quiet, no bees
        {
            for ( int i = 0; i < SPECIES_COUNT; ++i ) w[i] *= 0.3f;
            w[BLACKBIRD] = th.m_species[BLACKBIRD] * 1.1f;
            w[BEE] = 0.0f;
            w[COWBELL] = th.m_species[COWBELL];
            w[GULL] = th.m_species[GULL] * 0.8f;
            w[LARK] = 0.0f;
            w[SWALLOW] = 0.0f;
            w[CHURCHBELL] = th.m_species[CHURCHBELL] * 1.2f;
            w[SHEEP] = th.m_species[SHEEP] * 1.5f;
        }
        if ( mood == 0 ) w[CUCKOO] *= 1.4f, w[LARK] *= 1.4f;   // the morning: the larks go up
        if ( mood == 1 ) w[BEE] *= 1.3f, w[BLACKBIRD] *= 0.7f;
    }

    /** @return events a second */
    float birdRate() const
    {
        const ThemeSoundS &th = Themes[std::clamp( m_scene.m_theme, 0, 7 )];
        static const float moodK[4] = { 1.7f, 0.8f, 1.0f, 0.4f };
        // Quiet birds while it rains, still hushed while the trees drip, back with the rainbow.
        const float hush = ( 1.0f - 0.85f * m_rainS ) * ( 1.0f - 0.45f * m_wet * ( 1.0f - m_bowS ) ) * ( 1.0f + 0.7f * m_bowS );
        return th.m_birdRate * moodK[std::clamp( m_scene.m_mood, 0, 3 )] * hush;
    }

    void chooseBird()
    {
        float w[SPECIES_COUNT];
        weights( w );
        float sum = 0.0f;
        for ( float x : w ) sum += x;
        if ( sum <= 0.0f ) return;
        float r = m_rng.rnd() * sum;
        int   pick = 0;
        for ( int i = 0; i < SPECIES_COUNT; ++i )
        {
            r -= w[i];
            if ( r <= 0.0f )
            {
                pick = i;
                break;
            }
        }
        request( pick, speciesGain( static_cast<SpeciesE>( pick ) ) * ( 0.6f + 0.6f * m_rng.rnd() ) * ( 1.0f - 0.55f * m_rainS ) );
    }

    /** @brief Asks for an event (never blocks: the audio thread only tries the lock). */
    void request( int kind, float gain )
    {
        std::unique_lock<std::mutex> lock( m_lock, std::try_to_lock );
        if ( lock.owns_lock() && m_requests.size() < 8 ) m_requests.push_back( { kind, gain } );
    }
};

Ambience::Ambience( uint32_t seed ) : m_p( new Impl( seed ) ) {}

Ambience::~Ambience() = default;

void Ambience::setScene( const AmbienceSceneS &scene, bool immediate )
{
    m_p->m_scene = scene;
    if ( immediate )
    {
        m_p->m_wind = scene.m_wind;
        m_p->m_pond = scene.m_pond;
        m_p->m_stream = scene.m_stream;
        m_p->m_evening = scene.m_mood == 3 ? 1.0f : 0.0f;
        m_p->m_rainS = scene.m_rain;
        m_p->m_wet = scene.m_rain;
        m_p->m_breezeS = scene.m_breeze;
        m_p->m_bowS = scene.m_bow;
    }
}

void Ambience::setRoll( float speed, int hard )
{
    m_p->m_rollTarget = std::clamp( speed, 0.0f, 1.0f );
    m_p->m_rollHard = hard;
}

void Ambience::process( float *out, unsigned frames )
{
    Impl &s = *m_p;
    {
        // Events the service has finished.
        std::unique_lock<std::mutex> lock( s.m_lock, std::try_to_lock );
        if ( lock.owns_lock() )
        {
            for ( EventS &e : s.m_incoming ) s.start( std::move( e.m_data ), e.m_gain );
            s.m_incoming.clear();
        }
    }
    const AmbienceSceneS &sc = s.m_scene;
    const ThemeSoundS    &th = Themes[std::clamp( sc.m_theme, 0, 7 )];
    const float           dt = 1.0f / Rate, smooth = 1.0f / ( 1.5f * Rate );
    const bool            links = sc.m_theme == static_cast<int>( ThemeE::LINKS ), autumn = sc.m_theme == static_cast<int>( ThemeE::AUTUMN );
    const bool            heath = sc.m_theme == static_cast<int>( ThemeE::HEATH ), river = sc.m_theme == static_cast<int>( ThemeE::VINEYARD );
    const float           eveningTarget = sc.m_mood == 3 ? 1.0f : 0.0f;
    for ( unsigned i = 0; i < frames; ++i )
    {
        s.m_time += dt;
        s.m_wind += ( sc.m_wind - s.m_wind ) * smooth;
        s.m_pond += ( sc.m_pond - s.m_pond ) * smooth;
        s.m_stream += ( sc.m_stream - s.m_stream ) * smooth;
        s.m_evening += ( eveningTarget - s.m_evening ) * smooth;
        s.m_rainS += ( sc.m_rain - s.m_rainS ) * smooth;
        s.m_breezeS += ( sc.m_breeze - s.m_breezeS ) * smooth;
        s.m_bowS += ( sc.m_bow - s.m_bowS ) * smooth;
        // The trees stay wet for a while after the rain: that is what keeps dripping.
        s.m_wet = std::max( s.m_rainS, s.m_wet - dt / 28.0f );
        s.m_rollSpeed += ( s.m_rollTarget - s.m_rollSpeed ) * 0.0006f;
        // The gusts: the wind's strength wanders between lulls and puffs.
        s.m_gustTimer -= dt;
        if ( s.m_gustTimer <= 0.0f )
        {
            s.m_gustTimer = s.m_rng.range( 1.0f, 3.5f );
            s.m_gustTarget = 0.15f * ( 1.0f - 0.6f * s.m_breezeS ) + ( 0.85f + 0.15f * s.m_breezeS ) * s.m_rng.rnd();   // breezy: deeper lulls and stronger puffs
        }
        s.m_gust += ( s.m_gustTarget - s.m_gust ) * 0.00002f * ( 1.0f + 1.5f * s.m_breezeS );
        const float gust = s.m_gust;
        float       l = 0.0f, r = 0.0f;
        // ---- Wind in the leaves ----
        {
            const float amp = ( 0.05f + 0.3f * s.m_wind ) * ( 0.45f + 0.55f * gust ) * th.m_wind * ( 1.0f + 0.35f * s.m_breezeS );
            const float wl = s.m_rng.white(), wr = s.m_rng.white();
            if ( ( i & 31 ) == 0 )
            {
                const float fc = 520.0f + 650.0f * gust * s.m_wind;
                s.m_windLo[0].set( fc, 0.7f );
                s.m_windLo[1].set( fc * 1.05f, 0.7f );
                s.m_rustle[0].set( 3200.0f + 1500.0f * gust, 0.8f );
                s.m_rustle[1].set( 3400.0f + 1500.0f * gust, 0.8f );
                s.m_whistle.set( 620.0f + 260.0f * gust, 10.0f );
            }
            s.m_windLo[0].run( wl );
            s.m_windLo[1].run( wr );
            s.m_rustle[0].run( s.m_rng.white() );
            s.m_rustle[1].run( s.m_rng.white() );
            const float fl = std::fabs( s.m_flutter[0].run( s.m_rng.white() ) ) * 9.0f, fr = std::fabs( s.m_flutter[1].run( s.m_rng.white() ) ) * 9.0f;
            const float leaves = th.m_leaves * ( 0.02f + 0.18f * s.m_wind * gust ) * ( 1.0f + 0.6f * s.m_breezeS );
            l += s.m_windLo[0].m_low * amp + s.m_rustle[0].m_band * leaves * ( 0.3f + fl );
            r += s.m_windLo[1].m_low * amp + s.m_rustle[1].m_band * leaves * ( 0.3f + fr );
            if ( links || heath )   // wind whistling in the marram grass and the heather
            {
                const float w = s.m_whistle.run( wl ) * ( links ? 0.035f : 0.026f ) * s.m_wind * gust;
                l += w;
                r += w * 0.9f;
            }
        }
        // ---- Water lapping at a pond (the sea on a links is the surf below) ----
        if ( s.m_pond > 0.003f && !links )
        {
            s.m_wave1 += TwoPi / ( 3.7f * Rate );
            s.m_wave2 += TwoPi / ( 5.3f * Rate );
            if ( ( i & 31 ) == 0 )
            {
                s.m_waterLo.set( 420.0f, 0.7f );
                s.m_waterBand.set( 1100.0f + 400.0f * std::sin( s.m_wave2 ), 1.4f );
            }
            const float n = s.m_rng.white();
            s.m_waterLo.run( n );
            s.m_waterBand.run( n );
            const float swell = std::pow( 0.5f + 0.5f * std::sin( s.m_wave1 + 0.6f * std::sin( s.m_wave2 ) ), 2.0f );
            const float slap = std::pow( 0.5f + 0.5f * std::sin( s.m_wave2 * 1.7f ), 3.0f );
            const float w = ( s.m_waterLo.m_low * ( 0.2f + 0.8f * swell ) * 0.2f + s.m_waterBand.m_band * slap * 0.04f ) * s.m_pond;
            l += w * 0.9f;
            r += w;
        }
        // ---- A brook's babble: three bands wobbling at random, and little bubbles ----
        if ( s.m_stream > 0.003f )
        {
            if ( ( i & 31 ) == 0 )
            {
                // a river is broader and lower than a brook: a murmur rather than a babble
                s.m_brook[0].set( river ? 260.0f : 450.0f, river ? 1.6f : 3.0f );
                s.m_brook[1].set( river ? 620.0f : 900.0f, river ? 1.8f : 3.5f );
                s.m_brook[2].set( river ? 1250.0f : 1700.0f, river ? 2.0f : 4.0f );
            }
            float b = 0.0f;
            for ( int c = 0; c < 3; ++c )
            {
                s.m_brook[c].run( s.m_rng.white() );
                b += s.m_brook[c].m_band * ( 0.25f + std::fabs( s.m_brookMod[c].run( s.m_rng.white() ) ) * 9.0f ) * ( 0.14f - 0.03f * static_cast<float>( c ) );
            }
            l += b * s.m_stream * 0.8f;
            r += b * s.m_stream * 0.8f;
            if ( s.m_rng.rnd() < ( river ? 12.0f : 45.0f ) * dt * s.m_stream )
                for ( BubbleS &bu : s.m_bubbles )
                    if ( bu.m_age >= bu.m_len )
                    {
                        bu.m_age = 0.0f;
                        bu.m_len = s.m_rng.range( 0.02f, 0.05f );
                        bu.m_f = s.m_rng.range( 400.0f, 1500.0f );
                        bu.m_rise = s.m_rng.range( 1.5f, 3.5f );
                        bu.m_amp = s.m_rng.range( 0.01f, 0.04f );
                        bu.m_pan = s.m_rng.range( 0.3f, 0.7f );
                        break;
                    }
        }
        for ( BubbleS &bu : s.m_bubbles )
        {
            if ( bu.m_age >= bu.m_len ) continue;
            const float x = bu.m_age / bu.m_len;
            bu.m_ph += TwoPi * bu.m_f * ( 1.0f + bu.m_rise * x ) / Rate;
            const float v = std::sin( bu.m_ph ) * std::sin( Pi * x ) * bu.m_amp * s.m_stream;
            l += v * ( 1.0f - bu.m_pan );
            r += v * bu.m_pan;
            bu.m_age += dt;
        }
        // ---- The sea (links): waves running up the beach ----
        if ( links )
        {
            s.m_surfPhase += dt / s.m_surfPeriod;
            if ( s.m_surfPhase >= 1.0f )
            {
                s.m_surfPhase -= 1.0f;
                s.m_surfPeriod = s.m_rng.range( 7.0f, 11.5f );
            }
            const float ph = s.m_surfPhase;
            const float rise = std::min( ph / 0.4f, 1.0f ), fall = std::pow( std::max( 0.0f, 1.0f - ( ph - 0.4f ) / 0.6f ), 1.6f );
            const float a = ph < 0.4f ? rise * rise * ( 3.0f - 2.0f * rise ) : fall;
            const float sea = std::max( 0.45f, s.m_pond ) * ( 0.8f + 0.2f * s.m_wind );
            if ( ( i & 31 ) == 0 )
            {
                const float fc = 250.0f + 1500.0f * a;
                s.m_surfLo[0].set( fc, 0.7f );
                s.m_surfLo[1].set( fc * 1.07f, 0.7f );
                s.m_surfHi[0].set( 3000.0f, 0.7f );
                s.m_surfHi[1].set( 3300.0f, 0.7f );
            }
            for ( int c = 0; c < 2; ++c )
            {
                s.m_surfLo[c].run( s.m_rng.white() );
                s.m_surfHi[c].run( s.m_rng.white() );
            }
            const float foam = std::pow( a, 3.0f ) * ( 0.5f + 0.5f * std::sin( TwoPi * 11.0f * s.m_time ) );
            l += ( s.m_surfLo[0].m_low * ( 0.1f + 0.9f * a ) * 0.35f + s.m_surfHi[0].m_band * foam * 0.1f ) * sea * 0.55f;
            r += ( s.m_surfLo[1].m_low * ( 0.1f + 0.9f * a ) * 0.35f + s.m_surfHi[1].m_band * foam * 0.1f ) * sea * 0.55f;
        }
        // ---- Dry leaves (autumn): crackles that come with the gusts ----
        if ( autumn )
        {
            const float rate = 2.0f + 40.0f * s.m_wind * gust * gust;
            if ( s.m_rng.rnd() < rate * dt )
                for ( CrackleS &c : s.m_crackles )
                    if ( c.m_age > 8.0f * c.m_tau )
                    {
                        c.m_age = 0.0f;
                        c.m_tau = s.m_rng.range( 0.003f, 0.011f );
                        c.m_f.set( s.m_rng.range( 2500.0f, 7500.0f ), s.m_rng.range( 0.8f, 2.0f ) );
                        c.m_amp = std::pow( s.m_rng.rnd(), 2.0f ) * 0.4f;
                        c.m_pan = s.m_rng.range( 0.2f, 0.8f );
                        break;
                    }
            for ( CrackleS &c : s.m_crackles )
            {
                if ( c.m_age > 8.0f * c.m_tau ) continue;
                const float v = c.m_f.run( s.m_rng.white() ) * std::exp( -c.m_age / c.m_tau ) * c.m_amp * 0.35f;
                l += v * ( 1.0f - c.m_pan );
                r += v * c.m_pan;
                c.m_age += dt;
            }
        }
        // ---- Rain: a soft hiss of many fine drops, single drops on leaves and grass; a drizzle is finer and lighter ----
        if ( s.m_rainS > 0.01f )
        {
            const float rain = s.m_rainS, fine = sc.m_drizzle ? 1.0f : 0.0f;
            if ( ( i & 31 ) == 0 )
            {
                s.m_rainHiss[0].set( 5200.0f + 1800.0f * fine, 0.6f );
                s.m_rainHiss[1].set( 5600.0f + 1800.0f * fine, 0.6f );
                s.m_rainLo[0].set( 1100.0f, 0.6f );
                s.m_rainLo[1].set( 1200.0f, 0.6f );
            }
            for ( int c = 0; c < 2; ++c )
            {
                const float n = s.m_rng.white();
                s.m_rainHiss[c].run( n );
                s.m_rainLo[c].run( n );
            }
            const float body = std::pow( rain, 1.3f ) * ( 1.0f - 0.35f * fine );
            // a slow swell as the shower's cloud passes, so it never sits like a filter
            const float swell = 0.85f + 0.15f * std::sin( TwoPi * 0.13f * s.m_time ) * std::sin( TwoPi * 0.031f * s.m_time + 1.0f );
            if ( s.m_rainBed )
            {
                // The generated rain carries the patter; the synthesized hiss only a little air over it, the drops stay.
                const Stereo &bed = *s.m_rainBed;
                const float   g = RainBedGain * ( 1.0f - 0.3f * fine ) * body * swell;
                l += bed.m_l[s.m_rainBedPos] * g + s.m_rainHiss[0].m_band * 0.03f * body * swell;
                r += bed.m_r[s.m_rainBedPos] * g + s.m_rainHiss[1].m_band * 0.03f * body * swell;
                if ( ++s.m_rainBedPos >= bed.size() ) s.m_rainBedPos = 0;
            }
            else
            {
                l += ( s.m_rainHiss[0].m_band * 0.12f + s.m_rainLo[0].m_band * 0.05f * ( 1.0f - fine ) ) * body * swell;
                r += ( s.m_rainHiss[1].m_band * 0.12f + s.m_rainLo[1].m_band * 0.05f * ( 1.0f - fine ) ) * body * swell;
            }
            const float dropRate = ( 300.0f * ( 1.0f - 0.55f * fine ) ) * std::pow( rain, 1.4f ) * swell;
            if ( s.m_rng.rnd() < dropRate * dt )
                for ( CrackleS &c : s.m_drops )
                    if ( c.m_age > 8.0f * c.m_tau )
                    {
                        const bool leaf = s.m_rng.rnd() < 0.3f * ( 1.0f - fine );
                        c.m_age = 0.0f;
                        c.m_tau = leaf ? s.m_rng.range( 0.006f, 0.012f ) : s.m_rng.range( 0.002f, 0.005f );
                        c.m_f.set( leaf ? s.m_rng.range( 900.0f, 2200.0f ) : s.m_rng.range( 2800.0f, 7500.0f + 1500.0f * fine ), s.m_rng.range( 1.2f, 3.0f ) );
                        c.m_amp = std::pow( s.m_rng.rnd(), 2.2f ) * ( leaf ? 0.55f : 0.35f ) * ( 1.0f - 0.4f * fine );
                        c.m_pan = s.m_rng.range( 0.1f, 0.9f );
                        break;
                    }
        }
        for ( CrackleS &c : s.m_drops )
        {
            if ( c.m_age > 8.0f * c.m_tau ) continue;
            const float v = c.m_f.run( s.m_rng.white() ) * std::exp( -c.m_age / c.m_tau ) * c.m_amp * 0.3f;
            l += v * ( 1.0f - c.m_pan );
            r += v * c.m_pan;
            c.m_age += dt;
        }
        // The trees keep dripping a while after the rain: a few soft single drops, rarer as they dry.
        {
            const float dripLevel = std::max( 0.0f, s.m_wet - s.m_rainS * 1.2f );
            if ( dripLevel > 0.01f && s.m_rng.rnd() < ( 0.4f + 4.0f * dripLevel ) * dt )
                for ( CrackleS &c : s.m_drips )
                    if ( c.m_age > 8.0f * c.m_tau )
                    {
                        c.m_age = 0.0f;
                        c.m_tau = s.m_rng.range( 0.012f, 0.03f );
                        c.m_f.set( s.m_rng.range( 1300.0f, 3400.0f ), s.m_rng.range( 5.0f, 9.0f ) );
                        c.m_amp = s.m_rng.range( 0.25f, 0.7f ) * std::min( 1.0f, dripLevel * 2.0f );
                        c.m_pan = s.m_rng.range( 0.15f, 0.85f );
                        break;
                    }
        }
        for ( CrackleS &c : s.m_drips )
        {
            if ( c.m_age > 8.0f * c.m_tau ) continue;
            const float v = c.m_f.run( s.m_rng.white() ) * std::exp( -c.m_age / c.m_tau ) * c.m_amp * 0.25f;
            l += v * ( 1.0f - c.m_pan );
            r += v * c.m_pan;
            c.m_age += dt;
        }
        // ---- Crickets in the evening ----
        if ( s.m_evening > 0.01f )
        {
            for ( int c = 0; c < 3; ++c )
            {
                s.m_cricketT[c] += dt;
                if ( s.m_cricketT[c] > s.m_cricketPeriod[c] )
                {
                    s.m_cricketT[c] = 0.0f;
                    s.m_cricketPeriod[c] = s.m_rng.range( 0.55f, 1.4f );
                }
                const float t = s.m_cricketT[c], pp = std::fmod( t, 0.0357f ) / 0.0357f;
                if ( t < 0.107f )
                {
                    s.m_cricketPhase[c] += TwoPi * s.m_cricketHz[c] / Rate;
                    const float env = std::pow( std::sin( Pi * pp ), 2.0f );
                    const float v = std::sin( s.m_cricketPhase[c] ) * env * 0.012f * s.m_evening * ( links ? 0.4f : 1.0f );
                    l += v * ( c == 0 ? 0.8f : c == 1 ? 0.5f : 0.25f );
                    r += v * ( c == 0 ? 0.25f : c == 1 ? 0.5f : 0.8f );
                }
            }
        }
        // ---- The ball rolling ----
        if ( s.m_rollSpeed > 0.01f )
        {
            if ( ( i & 31 ) == 0 )
            {
                const float fc = s.m_rollHard == 0 ? 520.0f : s.m_rollHard == 1 ? 700.0f : 1500.0f;
                s.m_rollLo.set( fc * ( 0.7f + 0.6f * s.m_rollSpeed ), 0.7f );
                s.m_rollHiF.set( s.m_rollHard == 2 ? 3000.0f : 2200.0f, 0.8f );
            }
            const float n = s.m_rng.white();
            s.m_rollLo.run( n );
            s.m_rollHiF.run( n );
            s.m_rollPhase += TwoPi * ( 3.0f + 9.0f * s.m_rollSpeed ) / Rate;
            const float v = ( s.m_rollLo.m_low + 0.3f * s.m_rollHiF.m_band ) * std::pow( s.m_rollSpeed, 1.2f ) * 0.5f * ( 0.8f + 0.2f * std::sin( s.m_rollPhase ) );
            l += v;
            r += v;
        }
        // ---- Events: the birds and other creatures ----
        s.m_birdTimer -= dt;
        if ( s.m_birdTimer <= 0.0f )
        {
            const float rate = s.birdRate();
            s.m_birdTimer = std::max( 0.8f, -std::log( std::max( s.m_rng.rnd(), 0.001f ) ) / std::max( rate, 0.02f ) );
            s.chooseBird();
        }
        s.m_owlTimer -= dt;
        if ( s.m_owlTimer <= 0.0f )
        {
            s.m_owlTimer = s.m_rng.range( 20.0f, 50.0f );
            if ( sc.m_mood == 3 && !links ) s.request( Impl::Owl, 0.1f );
        }
        s.m_plipTimer -= dt;
        if ( s.m_plipTimer <= 0.0f )
        {
            s.m_plipTimer = s.m_rng.range( 1.5f, 5.0f );
            if ( s.m_pond > 0.05f && !links ) s.request( Impl::Plip, 0.05f * s.m_pond );
        }
        for ( EventS &e : s.m_events )
        {
            if ( e.m_pos >= e.m_data.size() ) continue;
            l += e.m_data.m_l[e.m_pos] * e.m_gain;
            r += e.m_data.m_r[e.m_pos] * e.m_gain;
            ++e.m_pos;
        }
        out[2 * i] += l;
        out[2 * i + 1] += r;
    }
}

void Ambience::service()
{
    Impl &s = *m_p;
    std::vector<Impl::RequestS> todo;
    {
        std::lock_guard<std::mutex> lock( s.m_lock );
        todo.swap( s.m_requests );
    }
    for ( const Impl::RequestS &q : todo )
    {
        EventS e;
        e.m_gain = q.m_gain;
        if ( q.m_kind == Impl::Owl )
            e.m_data = owl( s.m_srng );
        else if ( q.m_kind == Impl::Plip )
        {
            const float f = s.m_srng.range( 500.0f, 1400.0f );
            Mono        p;
            addTone( p, 0.0f, 0.08f, f, f * 1.8f, 0.7f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f );
            e.m_data = placed( p, s.m_srng.range( 0.2f, 0.8f ), 5000.0f, 0.0f, 0.0f, 0.0f );
        }
        else
            e.m_data = makeEvent( static_cast<SpeciesE>( q.m_kind ), s.m_srng );
        std::lock_guard<std::mutex> lock( s.m_lock );
        s.m_incoming.push_back( std::move( e ) );
    }
}

int Ambience::speciesCount()
{
    return SPECIES_COUNT;
}

const char *Ambience::speciesName( int species )
{
    static const char *names[SPECIES_COUNT] = { "blackbird", "tit", "bluetit", "cuckoo", "woodpecker", "gull", "marmot", "cowbell", "bee", "lark", "sheep", "raven", "swallow", "sparrow", "churchbell" };
    return species >= 0 && species < SPECIES_COUNT ? names[species] : "?";
}

Stereo Ambience::renderSpecies( int species, int count, uint32_t seed )
{
    Rng    rng( seed );
    Stereo out;
    double at = 0.0;
    for ( int i = 0; i < count; ++i )
    {
        Stereo e = makeEvent( static_cast<SpeciesE>( species ), rng );
        out.add( e, at, speciesGain( static_cast<SpeciesE>( species ) ) );
        at += static_cast<double>( e.size() ) / Rate + 1.0;
    }
    return out;
}

Stereo Ambience::renderWeather( const AmbienceSceneS &scene, float seconds, uint32_t seed,
                                const std::function<void( float, AmbienceSceneS & )> &weather )
{
    Ambience       a( seed );
    AmbienceSceneS sc = scene;
    weather( 0.0f, sc );
    a.setScene( sc, true );
    const size_t       n = static_cast<size_t>( seconds * Rate );
    Stereo             out( n );
    std::vector<float> buf( 1024 * 2 );
    for ( size_t done = 0; done < n; done += 1024 )
    {
        const unsigned frames = static_cast<unsigned>( std::min<size_t>( 1024, n - done ) );
        weather( static_cast<float>( done ) / Rate, sc );
        a.setScene( sc, false );
        std::fill( buf.begin(), buf.end(), 0.0f );
        a.process( buf.data(), frames );
        a.service();
        for ( unsigned i = 0; i < frames; ++i ) out.m_l[done + i] = buf[2 * i], out.m_r[done + i] = buf[2 * i + 1];
    }
    return out;
}

Stereo Ambience::render( const AmbienceSceneS &scene, float seconds, uint32_t seed )
{
    Ambience a( seed );
    a.setScene( scene, true );
    const size_t n = static_cast<size_t>( seconds * Rate );
    Stereo       out( n );
    std::vector<float> buf( 1024 * 2 );
    for ( size_t done = 0; done < n; done += 1024 )
    {
        const unsigned frames = static_cast<unsigned>( std::min<size_t>( 1024, n - done ) );
        std::fill( buf.begin(), buf.end(), 0.0f );
        a.process( buf.data(), frames );
        a.service();
        for ( unsigned i = 0; i < frames; ++i ) out.m_l[done + i] = buf[2 * i], out.m_r[done + i] = buf[2 * i + 1];
    }
    return out;
}

}   // namespace evergreen
