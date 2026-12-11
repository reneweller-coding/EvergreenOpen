/**
 * @file Audio.cpp
 * @brief The synthesizer: a few voices for the events (noise bursts through a filter, plucked and bell tones), the
 *        ambience (pink noise for the breeze, chirping birds, a trickle of water), a soft title tune.
 * @author Rene Weller
 */
#include "Audio.h"

#include <raylib.h>

#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <vector>

namespace evergreen
{

namespace
{

constexpr int   Rate = 44100;
constexpr float TwoPi = 6.28318530718f;
constexpr int   MaxVoices = 24;

/** @brief A state variable filter: band and low pass. */
struct SvfS
{
    float m_ic1 = 0, m_ic2 = 0, m_a1 = 0, m_a2 = 0, m_a3 = 0, m_low = 0;
    void  set( float fc, float q )
    {
        fc = std::fmin( std::fmax( fc, 20.0f ), Rate * 0.45f );
        const float g = std::tan( 3.14159265f * fc / Rate ), k = 1.0f / q;
        m_a1 = 1.0f / ( 1.0f + g * ( g + k ) );
        m_a2 = g * m_a1;
        m_a3 = g * m_a2;
    }
    float run( float v0 )
    {
        const float v3 = v0 - m_ic2, v1 = m_a1 * m_ic1 + m_a2 * v3, v2 = m_ic2 + m_a2 * m_ic1 + m_a3 * v3;
        m_ic1 = 2.0f * v1 - m_ic1;
        m_ic2 = 2.0f * v2 - m_ic2;
        m_low = v2;
        return v1;
    }
};

/** @brief One sounding voice. */
struct VoiceS
{
    int   m_kind = -1;        ///< 0 noise burst, 1 tone, 2 bell, 3 chirp
    float m_age = 0.0f;       ///< seconds
    float m_len = 0.1f;       ///< seconds
    float m_gain = 0.0f;
    float m_freq = 440.0f, m_freqEnd = 440.0f;
    float m_phase = 0.0f, m_phase2 = 0.0f;
    float m_attack = 0.002f;
    float m_pan = 0.5f;
    SvfS  m_filter;
    bool  m_low = false;      ///< the noise low passed (else band)
};

/** @brief What the game asks for. */
struct SharedS
{
    std::mutex          m_lock;
    std::vector<VoiceS> m_new;   ///< voices to start
    std::atomic<float>  m_birds{ 0.0f }, m_wind{ 0.0f }, m_water{ 0.0f }, m_volume{ 0.8f };
    std::atomic<int>    m_music{ 0 };
};

SharedS g_shared;   ///< shared with the audio thread

/** @brief The synthesizer's state (audio thread only). */
struct SynthS
{
    uint32_t m_seed = 777u;
    VoiceS   m_voices[MaxVoices];
    float    m_pink[7] = {};
    SvfS     m_windF, m_waterF;
    float    m_birdTimer = 1.0f;
    float    m_t = 0.0f;
    float    m_musicGain = 0.0f;
    int      m_step = -1;
    float    m_wind = 0, m_water = 0, m_birds = 0;

    float white()
    {
        m_seed = m_seed * 1664525u + 1013904223u;
        return static_cast<float>( m_seed >> 8 ) / 8388608.0f - 1.0f;
    }
    float rnd() { return 0.5f + 0.5f * white(); }
    float pink( float w )
    {
        float *b = m_pink;
        b[0] = 0.99886f * b[0] + w * 0.0555179f;
        b[1] = 0.99332f * b[1] + w * 0.0750759f;
        b[2] = 0.96900f * b[2] + w * 0.1538520f;
        b[3] = 0.86650f * b[3] + w * 0.3104856f;
        b[4] = 0.55000f * b[4] + w * 0.5329522f;
        b[5] = -0.7616f * b[5] - w * 0.0168980f;
        const float out = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362f;
        b[6] = w * 0.115926f;
        return out * 0.11f;
    }
    void start( const VoiceS &v )
    {
        for ( VoiceS &s : m_voices )
            if ( s.m_kind < 0 )
            {
                s = v;
                return;
            }
        m_voices[0] = v;
    }
};

SynthS g_synth;   ///< audio thread only

/// The title tune: a lullaby-like phrase in D major, eighths at 92 beats a minute (-1 a rest).
const int Tune[32] = { 74, -1, 78, 81, 83, -1, 81, 78, 76, -1, 78, 74, 71, -1, -1, -1,
                       74, -1, 78, 81, 86, -1, 83, 81, 79, -1, 78, 76, 74, -1, -1, -1 };
const int Bass[4] = { 50, 47, 43, 45 };

float midiHz( int m )
{
    return 440.0f * std::pow( 2.0f, ( m - 69 ) / 12.0f );
}

/** @brief The audio callback: fills a block of stereo samples. */
void callback( void *buffer, unsigned int frames )
{
    SynthS &s = g_synth;
    {
        std::unique_lock<std::mutex> lock( g_shared.m_lock, std::try_to_lock );
        if ( lock.owns_lock() )
        {
            for ( const VoiceS &v : g_shared.m_new ) s.start( v );
            g_shared.m_new.clear();
        }
    }
    const float volume = g_shared.m_volume.load();
    const float birds = g_shared.m_birds.load(), wind = g_shared.m_wind.load(), water = g_shared.m_water.load();
    const bool  music = g_shared.m_music.load() == static_cast<int>( MusicE::TITLE );
    float      *out = static_cast<float *>( buffer );
    const float dt = 1.0f / Rate;
    for ( unsigned int i = 0; i < frames; ++i )
    {
        s.m_t += dt;
        s.m_wind += ( wind - s.m_wind ) * 0.0002f;
        s.m_water += ( water - s.m_water ) * 0.0002f;
        s.m_birds += ( birds - s.m_birds ) * 0.0002f;
        float l = 0.0f, r = 0.0f;
        // The breeze: pink noise, slowly swelling.
        if ( ( i & 63 ) == 0 ) s.m_windF.set( 350.0f + 250.0f * std::sin( s.m_t * 0.3f ), 0.7f );
        const float pk = s.pink( s.white() );
        const float br = s.m_windF.run( pk ) * s.m_wind * 0.22f * ( 0.7f + 0.3f * std::sin( s.m_t * 0.47f ) );
        l += br;
        r += br * 0.9f;
        // Water: a bright trickle.
        if ( ( i & 63 ) == 0 ) s.m_waterF.set( 1800.0f + 900.0f * s.rnd(), 2.5f );
        const float wt = s.m_waterF.run( s.white() ) * s.m_water * 0.03f;
        l += wt * 0.8f;
        r += wt;
        // Birds: now and then a little phrase of chirps.
        s.m_birdTimer -= dt;
        if ( s.m_birdTimer <= 0.0f && s.m_birds > 0.02f )
        {
            s.m_birdTimer = 0.6f + s.rnd() * 3.0f / ( 0.3f + s.m_birds );
            const int   n = 1 + static_cast<int>( s.rnd() * 4.0f );
            const float base = 2600.0f + s.rnd() * 2200.0f, pan = s.rnd();
            for ( int k = 0; k < n; ++k )
            {
                VoiceS v;
                v.m_kind = 3;
                v.m_age = -0.11f * k;
                v.m_len = 0.06f + s.rnd() * 0.05f;
                v.m_freq = base * ( 0.9f + 0.2f * s.rnd() );
                v.m_freqEnd = v.m_freq * ( 0.8f + 0.6f * s.rnd() );
                v.m_gain = 0.035f * s.m_birds;
                v.m_pan = pan;
                s.start( v );
            }
        }
        // The title tune: a soft bell melody over a plucked bass.
        s.m_musicGain += ( ( music ? 1.0f : 0.0f ) - s.m_musicGain ) * 0.00005f;
        if ( s.m_musicGain > 0.01f )
        {
            const float eighth = 60.0f / 92.0f / 2.0f;
            const int   step = static_cast<int>( s.m_t / eighth );
            if ( step != s.m_step )
            {
                s.m_step = step;
                const int note = Tune[step % 32];
                if ( note > 0 )
                {
                    VoiceS v;
                    v.m_kind = 2;
                    v.m_len = 1.4f;
                    v.m_freq = v.m_freqEnd = midiHz( note );
                    v.m_gain = 0.07f * s.m_musicGain;
                    v.m_pan = 0.4f + 0.2f * s.rnd();
                    s.start( v );
                }
                if ( step % 8 == 0 )
                {
                    VoiceS v;
                    v.m_kind = 1;
                    v.m_len = 1.6f;
                    v.m_attack = 0.01f;
                    v.m_freq = v.m_freqEnd = midiHz( Bass[( step / 8 ) % 4] );
                    v.m_gain = 0.08f * s.m_musicGain;
                    s.start( v );
                }
            }
        }
        for ( VoiceS &v : s.m_voices )
        {
            if ( v.m_kind < 0 ) continue;
            v.m_age += dt;
            if ( v.m_age < 0.0f ) continue;
            if ( v.m_age > v.m_len )
            {
                v.m_kind = -1;
                continue;
            }
            const float t = v.m_age / v.m_len;
            const float env = std::fmin( v.m_age / v.m_attack, 1.0f ) * ( 1.0f - t ) * ( 1.0f - t );
            const float f = v.m_freq + ( v.m_freqEnd - v.m_freq ) * t;
            float       x = 0.0f;
            switch ( v.m_kind )
            {
            case 0:
                x = v.m_low ? ( v.m_filter.run( s.white() ), v.m_filter.m_low ) : v.m_filter.run( s.white() );
                break;
            case 1:   // a soft tone (sine with a little second harmonic)
                v.m_phase += f * dt;
                x = std::sin( TwoPi * v.m_phase ) + 0.2f * std::sin( 2.0f * TwoPi * v.m_phase );
                break;
            case 2:   // a bell: two inharmonic partials
                v.m_phase += f * dt;
                v.m_phase2 += f * 2.76f * dt;
                x = std::sin( TwoPi * v.m_phase ) + 0.35f * std::sin( TwoPi * v.m_phase2 ) * ( 1.0f - t );
                break;
            case 3:   // a chirp
                v.m_phase += f * dt;
                x = std::sin( TwoPi * v.m_phase ) * std::sin( 3.14159f * t );
                break;
            default: break;
            }
            x *= env * v.m_gain;
            l += x * ( 1.0f - v.m_pan ) * 1.4f;
            r += x * v.m_pan * 1.4f;
        }
        // A soft limiter.
        out[2 * i] = std::tanh( l * volume * 1.4f );
        out[2 * i + 1] = std::tanh( r * volume * 1.4f );
    }
}

AudioStream g_stream = {};   ///< the stream

}   // namespace

bool Audio::init()
{
    InitAudioDevice();
    if ( !IsAudioDeviceReady() ) return false;
    SetAudioStreamBufferSizeDefault( 1024 );
    g_stream = LoadAudioStream( Rate, 32, 2 );
    SetAudioStreamCallback( g_stream, callback );
    PlayAudioStream( g_stream );
    m_ready = true;
    return true;
}

void Audio::shutdown()
{
    if ( !m_ready ) return;
    StopAudioStream( g_stream );
    UnloadAudioStream( g_stream );
    CloseAudioDevice();
    m_ready = false;
}

void Audio::play( SoundE s, float strength )
{
    if ( !m_ready ) return;
    const float k = std::fmin( std::fmax( strength, 0.0f ), 1.0f );
    std::vector<VoiceS> vs;
    auto noise = [&]( float fc, float q, float len, float gain, bool low = false, float attack = 0.002f )
    {
        VoiceS v;
        v.m_kind = 0;
        v.m_filter.set( fc, q );
        v.m_len = len;
        v.m_gain = gain;
        v.m_low = low;
        v.m_attack = attack;
        vs.push_back( v );
    };
    auto tone = [&]( int kind, float f0, float f1, float len, float gain, float delay = 0.0f )
    {
        VoiceS v;
        v.m_kind = kind;
        v.m_freq = f0;
        v.m_freqEnd = f1;
        v.m_len = len;
        v.m_gain = gain;
        v.m_age = -delay;
        vs.push_back( v );
    };
    switch ( s )
    {
    case SoundE::SWING: noise( 900.0f, 1.2f, 0.28f, 0.25f * k, false, 0.12f ); break;
    case SoundE::HIT_WOOD: noise( 1400.0f, 1.5f, 0.10f, 0.9f * k ), tone( 1, 900.0f, 600.0f, 0.06f, 0.25f * k ); break;
    case SoundE::HIT_IRON: noise( 2600.0f, 2.0f, 0.07f, 0.8f * k ), tone( 1, 1500.0f, 1300.0f, 0.05f, 0.18f * k ); break;
    case SoundE::HIT_PUTT: tone( 1, 900.0f, 700.0f, 0.06f, 0.30f * k ), noise( 3000.0f, 2.0f, 0.02f, 0.2f * k ); break;
    case SoundE::PERFECT:
        tone( 2, 1318.5f, 1318.5f, 0.9f, 0.10f ), tone( 2, 1975.5f, 1975.5f, 0.9f, 0.08f, 0.07f );
        break;
    case SoundE::BOUNCE: noise( 300.0f, 1.0f, 0.08f, 0.5f * k, true ); break;
    case SoundE::BOUNCE_HARD: noise( 1800.0f, 2.0f, 0.05f, 0.5f * k ); break;
    case SoundE::SAND: noise( 2500.0f, 0.7f, 0.22f, 0.35f * k ); break;
    case SoundE::SPLASH: noise( 900.0f, 0.6f, 0.6f, 0.6f, false, 0.01f ), noise( 3000.0f, 1.0f, 0.4f, 0.2f ); break;
    case SoundE::LEAVES: noise( 3500.0f, 0.8f, 0.35f, 0.3f * k, false, 0.03f ); break;
    case SoundE::TRUNK: tone( 1, 260.0f, 200.0f, 0.12f, 0.4f * k ), noise( 700.0f, 2.0f, 0.06f, 0.4f * k ); break;
    case SoundE::FLAGSTICK: tone( 2, 1900.0f, 1900.0f, 0.4f, 0.12f ); break;
    case SoundE::CUP:
        for ( int i = 0; i < 4; ++i ) tone( 1, 700.0f - i * 60.0f, 600.0f - i * 60.0f, 0.05f, 0.25f, 0.06f * i + 0.02f * i * i );
        break;
    case SoundE::LIP_OUT: tone( 1, 650.0f, 500.0f, 0.08f, 0.2f ); break;
    case SoundE::METER: tone( 1, 1200.0f, 1200.0f, 0.03f, 0.10f ); break;
    case SoundE::MENU_MOVE: tone( 1, 880.0f, 880.0f, 0.05f, 0.08f ); break;
    case SoundE::MENU_SELECT: tone( 2, 1046.5f, 1046.5f, 0.3f, 0.08f ), tone( 2, 1568.0f, 1568.0f, 0.3f, 0.06f, 0.06f ); break;
    case SoundE::CHEER:
        for ( int i = 0; i < 14; ++i ) noise( 2000.0f + 300.0f * ( i % 5 ), 1.5f, 0.05f, 0.25f, false, 0.001f ), vs.back().m_age = -0.09f * i - 0.03f * ( i % 3 );
        tone( 2, 1046.5f, 1046.5f, 0.8f, 0.06f, 0.1f ), tone( 2, 1318.5f, 1318.5f, 0.8f, 0.05f, 0.2f ),
            tone( 2, 1568.0f, 1568.0f, 1.0f, 0.05f, 0.3f );
        break;
    case SoundE::AWW: tone( 1, 520.0f, 430.0f, 0.7f, 0.06f ), vs.back().m_attack = 0.15f; break;
    case SoundE::CHIRP:
        tone( 3, 3400.0f, 4300.0f, 0.07f, 0.07f * k ), tone( 3, 3900.0f, 3100.0f, 0.09f, 0.06f * k, 0.1f );
        break;
    case SoundE::QUACK: tone( 1, 420.0f, 300.0f, 0.16f, 0.10f * k ), noise( 1100.0f, 3.0f, 0.12f, 0.10f * k ); break;
    case SoundE::PLOP: tone( 3, 650.0f, 180.0f, 0.09f, 0.16f * k ), noise( 1500.0f, 1.0f, 0.12f, 0.12f * k ); break;
    case SoundE::SQUEAK: tone( 3, 1700.0f, 2400.0f, 0.06f, 0.05f * k ), tone( 3, 2300.0f, 1800.0f, 0.07f, 0.04f * k, 0.08f ); break;
    default: break;
    }
    std::lock_guard<std::mutex> lock( g_shared.m_lock );
    for ( VoiceS &v : vs ) v.m_pan = 0.5f;
    g_shared.m_new.insert( g_shared.m_new.end(), vs.begin(), vs.end() );
}

void Audio::setAmbience( float birds, float wind, float water )
{
    g_shared.m_birds = birds;
    g_shared.m_wind = wind;
    g_shared.m_water = water;
}

void Audio::setMusic( MusicE m )
{
    g_shared.m_music = static_cast<int>( m );
}

void Audio::setVolume( float v )
{
    g_shared.m_volume = v;
}

}   // namespace evergreen
