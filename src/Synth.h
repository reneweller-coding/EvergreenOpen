/**
 * @file Synth.h
 * @brief The sound building blocks: a random source, filters, buffers, and small instrument models (plucked guitar,
 *        marimba, flute, electric piano, bell, bass, pad) plus a reverb and a WAV writer. Everything is synthesized
 *        from maths; there are no samples. Used by the event sounds (Sfx.cpp), the ambience (Ambience.cpp), the music
 *        (Music.cpp) and the offline render (--audio-test).
 *
 * All voices render a mono buffer of floats at 44.1 kHz; a Stereo buffer collects them with a pan.
 *
 * @author Rene Weller
 */
#pragma once

#include <cmath>
#include <functional>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace evergreen
{
namespace synth
{

constexpr int   Rate = 44100;             ///< sample rate
constexpr float Pi = 3.14159265358979f;   ///< pi
constexpr float TwoPi = 6.28318530717959f;   ///< two pi

/**
 * @param[in] m  a MIDI note number (69 is A4 = 440 Hz)
 * @return its frequency in Hz
 */
inline float midiHz( float m )
{
    return 440.0f * std::pow( 2.0f, ( m - 69.0f ) / 12.0f );
}

/** @brief A small, fast, seedable random source. */
struct Rng
{
    uint32_t m_s = 1u;   ///< state

    /** @param[in] seed  the seed (any value) */
    explicit Rng( uint32_t seed = 1u ) : m_s( seed * 2654435761u + 12345u ) {}

    /** @return the next raw 32 bits */
    uint32_t next()
    {
        m_s ^= m_s << 13;
        m_s ^= m_s >> 17;
        m_s ^= m_s << 5;
        return m_s;
    }
    /** @return white noise in [-1, 1) */
    float white() { return static_cast<float>( next() >> 8 ) / 8388608.0f - 1.0f; }
    /** @return a number in [0, 1) */
    float rnd() { return static_cast<float>( next() >> 8 ) / 16777216.0f; }
    /**
     * @param[in] a  low
     * @param[in] b  high
     * @return a number in [a, b)
     */
    float range( float a, float b ) { return a + ( b - a ) * rnd(); }
    /**
     * @param[in] n  how many
     * @return an index in [0, n)
     */
    int index( int n ) { return n <= 1 ? 0 : static_cast<int>( rnd() * static_cast<float>( n ) ) % n; }
    /**
     * @param[in] p  the probability
     * @return true with that probability
     */
    bool chance( float p ) { return rnd() < p; }
};

/** @brief A state variable filter (low, band and high pass at once). */
struct Svf
{
    float m_ic1 = 0.0f, m_ic2 = 0.0f;   ///< state
    float m_a1 = 0.0f, m_a2 = 0.0f, m_a3 = 0.0f, m_k = 1.0f;   ///< coefficients
    float m_low = 0.0f, m_band = 0.0f, m_high = 0.0f;   ///< the last outputs

    /**
     * @param[in] fc  cut-off / centre in Hz
     * @param[in] q   resonance (0.5 flat, larger is narrower)
     */
    void set( float fc, float q )
    {
        fc = std::fmin( std::fmax( fc, 15.0f ), Rate * 0.45f );
        const float g = std::tan( Pi * fc / Rate );
        m_k = 1.0f / q;
        m_a1 = 1.0f / ( 1.0f + g * ( g + m_k ) );
        m_a2 = g * m_a1;
        m_a3 = g * m_a2;
    }
    /**
     * @param[in] x  input
     * @return the band pass output (low and high in m_low, m_high)
     */
    float run( float x )
    {
        const float v3 = x - m_ic2, v1 = m_a1 * m_ic1 + m_a2 * v3, v2 = m_ic2 + m_a2 * m_ic1 + m_a3 * v3;
        m_ic1 = 2.0f * v1 - m_ic1;
        m_ic2 = 2.0f * v2 - m_ic2;
        m_low = v2;
        m_band = v1;
        m_high = x - m_k * v1 - v2;
        return v1;
    }
};

/** @brief A one-pole low pass. */
struct OnePole
{
    float m_a = 0.1f, m_y = 0.0f;   ///< coefficient and state
    /** @param[in] fc  cut-off in Hz */
    void set( float fc ) { m_a = 1.0f - std::exp( -TwoPi * fc / Rate ); }
    /**
     * @param[in] x  input
     * @return output
     */
    float run( float x ) { return m_y += m_a * ( x - m_y ); }
};

/** @brief Which output of a filter. */
enum class FilterE : int
{
    LOW = 0,    ///< low pass
    BAND = 1,   ///< band pass
    HIGH = 2    ///< high pass
};

/** @brief A mono sound. */
using Mono = std::vector<float>;

/** @brief A stereo sound. */
struct Stereo
{
    Mono m_l, m_r;   ///< the channels

    /** @param[in] n  length in samples */
    explicit Stereo( size_t n = 0 ) : m_l( n, 0.0f ), m_r( n, 0.0f ) {}
    /** @return the length in samples */
    size_t size() const { return m_l.size(); }
    /** @param[in] n  new length (new samples silent) */
    void resize( size_t n ) { m_l.resize( n, 0.0f ), m_r.resize( n, 0.0f ); }
    /**
     * @brief Adds a mono sound (the buffer grows if needed).
     * @param[in] src   the sound
     * @param[in] at    start in seconds (may be negative: the start is cut)
     * @param[in] gain  factor
     * @param[in] pan   0 left, 0.5 centre, 1 right (equal power)
     */
    void add( const Mono &src, double at, float gain = 1.0f, float pan = 0.5f );
    /**
     * @brief Adds a stereo sound.
     * @param[in] src   the sound
     * @param[in] at    start in seconds
     * @param[in] gain  factor
     */
    void add( const Stereo &src, double at, float gain = 1.0f );
    /** @return the largest absolute sample */
    float peak() const;
    /** @return the RMS of both channels */
    float rms() const;
    /** @param[in] g  factor for every sample */
    void scale( float g );
};

/**
 * @param[in] t       time since the start (s)
 * @param[in] attack  the attack's time constant (s)
 * @param[in] tau     the decay's time constant (s)
 * @return an envelope: a quick rise and an exponential fall
 */
inline float envAD( float t, float attack, float tau )
{
    return ( attack > 0.0f ? 1.0f - std::exp( -t / attack ) : 1.0f ) * std::exp( -t / tau );
}

/**
 * @brief Fades the end of a sound out so it never clicks.
 * @param[in,out] m    the sound
 * @param[in]     sec  the fade's length
 */
void fadeEnd( Mono &m, float sec = 0.01f );

/**
 * @brief Mixes a sound into another.
 * @param[in,out] dst   the target (grown if needed)
 * @param[in]     src   the sound
 * @param[in]     at    start in seconds
 * @param[in]     gain  factor
 */
void mixInto( Mono &dst, const Mono &src, double at, float gain = 1.0f );

/**
 * @brief Filtered noise with a sweeping centre and an envelope.
 * @param[in,out] rng     the random source
 * @param[in]     dur     length (s)
 * @param[in]     f0      filter frequency at the start (Hz)
 * @param[in]     f1      at the end (exponential sweep)
 * @param[in]     q       resonance
 * @param[in]     mode    low, band or high pass
 * @param[in]     attack  attack time constant (s)
 * @param[in]     tau     decay time constant (s)
 * @return the sound
 */
Mono noiseVoice( Rng &rng, float dur, float f0, float f1, float q, FilterE mode, float attack, float tau );

/** @brief One decaying partial of a struck object. */
struct PartialS
{
    float m_ratio;   ///< frequency as a multiple of the base (or Hz when the base is 1)
    float m_amp;     ///< amplitude
    float m_tau;     ///< decay time constant (s)
};

/**
 * @brief A struck object as a sum of decaying sine partials (wood, metal, bars, bells).
 * @param[in] dur     length (s)
 * @param[in] base    base frequency (Hz)
 * @param[in] partials  the partials
 * @param[in] attack  a short fade-in against clicks (s)
 * @return the sound
 */
Mono ringVoice( float dur, float base, std::initializer_list<PartialS> partials, float attack = 0.0004f );

/**
 * @brief A sine with a gliding pitch and a little harmonic content (thumps, plops, whistles).
 * @param[in] dur     length (s)
 * @param[in] f0      start frequency (Hz)
 * @param[in] f1      end frequency (exponential glide)
 * @param[in] attack  attack time constant (s)
 * @param[in] tau     decay time constant (s)
 * @param[in] h2      level of the second harmonic
 * @return the sound
 */
Mono glideVoice( float dur, float f0, float f1, float attack, float tau, float h2 = 0.0f );

/** @brief A resonance of an animal's throat and mouth. */
struct FormantS
{
    float m_hz;     ///< centre (Hz)
    float m_q;      ///< resonance
    float m_gain;   ///< level
};

/**
 * @brief A voiced call (a bark, a bleat, a quack, a croak): a band-limited buzz at a moving pitch, some breath noise,
 *        through a few formants, shaped by an envelope.
 * @param[in,out] rng       the random source
 * @param[in]     dur       length (s)
 * @param[in]     pitch     the pitch over the call, x 0..1 -> Hz
 * @param[in]     env       the loudness over the call, x 0..1 -> 0..1
 * @param[in]     formants  the resonances (fixed over the call)
 * @param[in]     breath    0 a clean buzz .. 1 only breath
 * @param[in]     rough     0 smooth .. 1 hoarse (pitch jitter and a subharmonic: ravens, barks)
 * @param[in]     bright    0 dark .. 1 the full buzz
 * @return the sound
 */
Mono formantVoice( Rng &rng, float dur, const std::function<float( float )> &pitch, const std::function<float( float )> &env,
                   std::initializer_list<FormantS> formants, float breath, float rough, float bright );

/**
 * @brief A plucked guitar string (Karplus-Strong with a tuned loop, a picking position and a body).
 * @param[in,out] rng     the random source
 * @param[in]     hz      pitch
 * @param[in]     dur     length incl. the ring-out (s)
 * @param[in]     vel     velocity 0..1
 * @param[in]     bright  0 dark nylon .. 1 bright steel
 * @return the sound
 */
Mono pluckGuitar( Rng &rng, float hz, float dur, float vel, float bright );

/**
 * @brief A marimba bar (modal synthesis, tuned 1 : 4 : 10) with a mallet tick.
 * @param[in,out] rng  the random source
 * @param[in]     hz   pitch
 * @param[in]     dur  length (s)
 * @param[in]     vel  velocity 0..1
 * @return the sound
 */
Mono marimba( Rng &rng, float hz, float dur, float vel );

/**
 * @brief A glockenspiel / small bell (inharmonic partials).
 * @param[in] hz   pitch
 * @param[in] dur  length (s)
 * @param[in] vel  velocity 0..1
 * @return the sound
 */
Mono bell( float hz, float dur, float vel );

/**
 * @brief A flute: a pure tone with a little breath, vibrato and a soft attack.
 * @param[in,out] rng   the random source
 * @param[in]     hz    pitch
 * @param[in]     dur   the held length (s); the release follows
 * @param[in]     vel   0..1
 * @param[in]     vib   vibrato depth 0..1
 * @return the sound
 */
Mono flute( Rng &rng, float hz, float dur, float vel, float vib = 0.6f );

/**
 * @brief A soft electric piano (two detuned FM pairs with a decaying modulation).
 * @param[in] hz   pitch
 * @param[in] dur  the held length (s)
 * @param[in] vel  0..1
 * @return the sound
 */
Mono epiano( float hz, float dur, float vel );

/**
 * @brief A round bass (sine and a little second harmonic, plucked).
 * @param[in] hz   pitch
 * @param[in] dur  length (s)
 * @param[in] vel  0..1
 * @return the sound
 */
Mono softBass( float hz, float dur, float vel );

/**
 * @brief A warm pad: slow, detuned, band-limited tones.
 * @param[in] hz   pitch
 * @param[in] dur  the held length (s)
 * @param[in] vel  0..1
 * @return the sound
 */
Mono pad( float hz, float dur, float vel );

/**
 * @brief A reverb (Freeverb-like, eight combs and four all passes a channel).
 * @param[in,out] s     the sound (it grows by `tail` seconds)
 * @param[in]     room  0..1 size
 * @param[in]     damp  0..1 how fast the highs die
 * @param[in]     wet   amount (0.3 is a gentle room)
 * @param[in]     tail  seconds appended for the ring-out
 */
void reverb( Stereo &s, float room, float damp, float wet, float tail );

/**
 * @brief A short echo on a stereo sound (for far sounds).
 * @param[in,out] s         the sound
 * @param[in]     delay     seconds
 * @param[in]     feedback  0..0.8
 * @param[in]     mix       0..1
 */
void echo( Stereo &s, float delay, float feedback, float mix );

/**
 * @brief A low pass over the whole sound (distance, a muffled gallery).
 * @param[in,out] s   the sound
 * @param[in]     fc  cut-off in Hz
 */
void lowpass( Stereo &s, float fc );

/**
 * @brief The last stage before the speakers: a soft limiter.
 * @param[in] x  a sample
 * @return the limited sample
 */
inline float softLimit( float x )
{
    return std::tanh( x );
}

/**
 * @brief Writes 16 bit stereo WAV file.
 * @param[in] path  the file
 * @param[in] s     the sound (clipped at +-1)
 * @return written
 */
bool writeWav( const std::string &path, const Stereo &s );

}   // namespace synth
}   // namespace evergreen
