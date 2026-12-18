/**
 * @file Synth.cpp
 * @brief The sound building blocks: buffers, noise and modal voices, the instrument models, the reverb, the WAV writer.
 * @author Rene Weller
 */
#include "Synth.h"

#include <algorithm>
#include <cstdio>
#include <fstream>

namespace evergreen
{
namespace synth
{

namespace
{

/** @return the largest absolute value */
float peakOf( const Mono &m, size_t from = 0, size_t to = ~size_t( 0 ) )
{
    float p = 0.0f;
    to = std::min( to, m.size() );
    for ( size_t i = from; i < to; ++i ) p = std::max( p, std::fabs( m[i] ) );
    return p;
}

/**
 * @brief Scales a voice so its loudest part is the given peak.
 * @param[in,out] m     the voice
 * @param[in]     peak  the target
 */
void normalizeTo( Mono &m, float peak )
{
    const float p = peakOf( m );
    if ( p > 1e-6f ) for ( float &x : m ) x *= peak / p;
}

}   // namespace

void Stereo::add( const Mono &src, double at, float gain, float pan )
{
    long start = std::lround( at * Rate );
    size_t skip = 0;
    if ( start < 0 )
    {
        skip = static_cast<size_t>( -start );
        start = 0;
    }
    if ( skip >= src.size() ) return;
    const size_t n = src.size() - skip, end = static_cast<size_t>( start ) + n;
    if ( end > size() ) resize( end );
    const float a = pan * 1.5707963f, gl = std::cos( a ) * gain * 1.4142f, gr = std::sin( a ) * gain * 1.4142f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = src[skip + i];
        m_l[static_cast<size_t>( start ) + i] += x * gl;
        m_r[static_cast<size_t>( start ) + i] += x * gr;
    }
}

void Stereo::add( const Stereo &src, double at, float gain )
{
    long start = std::lround( at * Rate );
    size_t skip = 0;
    if ( start < 0 )
    {
        skip = static_cast<size_t>( -start );
        start = 0;
    }
    if ( skip >= src.size() ) return;
    const size_t n = src.size() - skip, end = static_cast<size_t>( start ) + n;
    if ( end > size() ) resize( end );
    for ( size_t i = 0; i < n; ++i )
    {
        m_l[static_cast<size_t>( start ) + i] += src.m_l[skip + i] * gain;
        m_r[static_cast<size_t>( start ) + i] += src.m_r[skip + i] * gain;
    }
}

float Stereo::peak() const
{
    return std::max( peakOf( m_l ), peakOf( m_r ) );
}

float Stereo::rms() const
{
    double s = 0.0;
    for ( size_t i = 0; i < size(); ++i ) s += m_l[i] * m_l[i] + m_r[i] * m_r[i];
    return size() ? static_cast<float>( std::sqrt( s / ( 2.0 * static_cast<double>( size() ) ) ) ) : 0.0f;
}

void Stereo::scale( float g )
{
    for ( float &x : m_l ) x *= g;
    for ( float &x : m_r ) x *= g;
}

void fadeEnd( Mono &m, float sec )
{
    const size_t n = std::min( m.size(), static_cast<size_t>( sec * Rate ) );
    for ( size_t i = 0; i < n; ++i ) m[m.size() - 1 - i] *= static_cast<float>( i ) / static_cast<float>( n );
}

void mixInto( Mono &dst, const Mono &src, double at, float gain )
{
    const size_t start = static_cast<size_t>( std::max( 0L, std::lround( at * Rate ) ) );
    if ( start + src.size() > dst.size() ) dst.resize( start + src.size(), 0.0f );
    for ( size_t i = 0; i < src.size(); ++i ) dst[start + i] += src[i] * gain;
}

Mono noiseVoice( Rng &rng, float dur, float f0, float f1, float q, FilterE mode, float attack, float tau )
{
    const size_t n = static_cast<size_t>( std::max( dur, 0.002f ) * Rate );
    Mono         out( n );
    Svf          f;
    const float  ratio = f1 / f0;
    for ( size_t i = 0; i < n; ++i )
    {
        const float t = static_cast<float>( i ) / Rate;
        if ( ( i & 15 ) == 0 ) f.set( f0 * std::pow( ratio, t / dur ), q );
        f.run( rng.white() );
        const float x = mode == FilterE::LOW ? f.m_low : mode == FilterE::BAND ? f.m_band : f.m_high;
        out[i] = x * envAD( t, attack, tau );
    }
    fadeEnd( out, std::min( 0.008f, dur * 0.3f ) );
    return out;
}

Mono ringVoice( float dur, float base, std::initializer_list<PartialS> partials, float attack )
{
    const size_t n = static_cast<size_t>( dur * Rate );
    Mono         out( n, 0.0f );
    for ( const PartialS &p : partials )
    {
        const float f = base * p.m_ratio;
        if ( f > 19000.0f || f < 5.0f ) continue;
        const size_t m = std::min( n, static_cast<size_t>( p.m_tau * 8.0f * Rate ) );
        const float  w = TwoPi * f / Rate;
        for ( size_t i = 0; i < m; ++i )
        {
            const float t = static_cast<float>( i ) / Rate;
            out[i] += p.m_amp * std::sin( w * static_cast<float>( i ) ) * envAD( t, attack, p.m_tau );
        }
    }
    fadeEnd( out, std::min( 0.01f, dur * 0.3f ) );
    return out;
}

Mono glideVoice( float dur, float f0, float f1, float attack, float tau, float h2 )
{
    const size_t n = static_cast<size_t>( dur * Rate );
    Mono         out( n );
    float        ph = 0.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float t = static_cast<float>( i ) / Rate;
        ph += TwoPi * f0 * std::pow( f1 / f0, t / dur ) / Rate;
        out[i] = ( std::sin( ph ) + h2 * std::sin( 2.0f * ph ) ) * envAD( t, attack, tau );
    }
    fadeEnd( out, std::min( 0.01f, dur * 0.3f ) );
    return out;
}

Mono formantVoice( Rng &rng, float dur, const std::function<float( float )> &pitch, const std::function<float( float )> &env,
                   std::initializer_list<FormantS> formants, float breath, float rough, float bright )
{
    const size_t n = static_cast<size_t>( std::max( dur, 0.01f ) * Rate );
    Mono         out( n, 0.0f );
    Svf          fmt[6];
    float        gain[6] = {};
    int          count = 0;
    for ( const FormantS &f : formants )
    {
        if ( count >= 6 ) break;
        fmt[count].set( std::min( f.m_hz, 0.45f * Rate ), f.m_q );
        gain[count++] = f.m_gain;
    }
    OnePole jit, tilt, tilt2;
    jit.set( 35.0f );
    float ph = 0.0f, tiltHz = -1.0f;
    bool  odd = false;
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = static_cast<float>( i ) / static_cast<float>( n );
        const float f0 = std::max( 20.0f, pitch( x ) );
        const float f = f0 * ( 1.0f + rough * 0.09f * jit.run( rng.white() ) * 3.0f );
        const float dt = std::min( f / Rate, 0.45f );
        ph += dt;
        if ( ph >= 1.0f )
        {
            ph -= 1.0f;
            odd = !odd;
        }
        // A saw with its step smoothed (polyBLEP): no aliasing whistle on the high calls.
        float saw = 2.0f * ph - 1.0f;
        if ( ph < dt )
        {
            const float t = ph / dt;
            saw -= t + t - t * t - 1.0f;
        }
        else if ( ph > 1.0f - dt )
        {
            const float t = ( ph - 1.0f ) / dt;
            saw -= t * t + t + t + 1.0f;
        }
        // Hoarse: every other period a little weaker (a subharmonic), as a rough throat does.
        saw *= 1.0f - 0.55f * rough * ( odd ? 1.0f : 0.0f );
        if ( ( i & 31 ) == 0 )
        {
            const float want = f0 * ( 1.5f + 24.0f * bright * bright );
            if ( std::fabs( want - tiltHz ) > 1.0f )
            {
                tiltHz = want;
                tilt.set( std::min( want, 0.4f * Rate ) );
                tilt2.set( std::min( want * 1.6f, 0.4f * Rate ) );
            }
        }
        const float src = tilt2.run( tilt.run( saw ) ) * ( 1.0f - breath ) + rng.white() * breath * 0.6f;
        float       y = 0.0f;
        for ( int k = 0; k < count; ++k ) y += fmt[k].run( src ) * gain[k];
        out[i] = y * env( x );
    }
    fadeEnd( out, std::min( 0.008f, dur * 0.2f ) );
    return out;
}

Mono pluckGuitar( Rng &rng, float hz, float dur, float vel, float bright )
{
    const size_t n = static_cast<size_t>( dur * Rate );
    Mono         out( n, 0.0f );
    float        target = Rate / hz - 0.5f;
    int          len = static_cast<int>( target );
    float        d = target - static_cast<float>( len );
    if ( d < 0.1f )
    {
        --len;
        d += 1.0f;
    }
    len = std::max( len, 4 );
    const float c = ( 1.0f - d ) / ( 1.0f + d );
    // The string at rest after the pluck: smoothed noise, plucked a fifth of the way along (a comb), no DC.
    Mono  exc( len ), buf( len );
    float s = 0.0f;
    const float smooth = 0.18f + 0.6f * bright * ( 0.5f + 0.5f * vel );
    for ( int i = 0; i < len; ++i ) exc[i] = s += smooth * ( rng.white() - s );
    const int pp = std::max( 1, static_cast<int>( len * 0.17f ) );
    for ( int i = 0; i < len; ++i ) buf[i] = exc[i] - ( i >= pp ? exc[i - pp] : exc[len - pp + i] ) * 0.85f;
    float mean = 0.0f;
    for ( float x : buf ) mean += x;
    mean /= static_cast<float>( len );
    for ( float &x : buf ) x -= mean;
    const float t60 = std::clamp( 4.6f * std::pow( 220.0f / hz, 0.4f ), 1.0f, 5.5f );
    const float g = std::pow( 10.0f, -3.0f / ( hz * t60 ) );
    int         idx = 0;
    float       prev = 0.0f, apx = 0.0f, apy = 0.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float y = buf[idx];
        const float lp = g * 0.5f * ( y + prev );
        prev = y;
        const float ap = c * lp + apx - c * apy;
        apx = lp;
        apy = ap;
        buf[idx] = ap;
        if ( ++idx >= len ) idx = 0;
        out[i] = y;
    }
    // The soft body: a gentle low pass, a hint of the wood's low resonance.
    OnePole lowp;
    lowp.set( 1800.0f + 5200.0f * bright );
    Svf body;
    body.set( 190.0f, 4.0f );
    for ( size_t i = 0; i < n; ++i )
    {
        const float x = lowp.run( out[i] );
        body.run( x );
        out[i] = x + 0.5f * body.m_band * std::exp( -static_cast<float>( i ) / ( 0.12f * Rate ) );
    }
    normalizeTo( out, 0.7f * vel );
    fadeEnd( out, 0.02f );
    return out;
}

Mono marimba( Rng &rng, float hz, float dur, float vel )
{
    const float t1 = std::clamp( 0.9f * std::pow( 261.0f / hz, 0.6f ), 0.12f, 1.5f );
    const float len = std::min( dur, t1 * 6.0f );
    Mono        m = ringVoice( len, hz, { { 1.0f, 1.0f, t1 }, { 3.99f, 0.28f * vel, t1 * 0.30f }, { 9.8f, 0.07f * vel, t1 * 0.10f } } );
    const Mono  tick = noiseVoice( rng, 0.008f, 2400.0f, 2400.0f, 1.2f, FilterE::BAND, 0.0f, 0.002f );
    mixInto( m, tick, 0.0, 0.10f * vel );
    normalizeTo( m, 0.6f * vel );
    return m;
}

Mono bell( float hz, float dur, float vel )
{
    const float t1 = std::clamp( 1.3f * std::pow( 523.0f / hz, 0.4f ), 0.35f, 2.5f );
    Mono        m = ringVoice( std::min( dur, t1 * 7.0f ), hz,
                               { { 1.0f, 1.0f, t1 }, { 2.76f, 0.45f, t1 * 0.5f }, { 5.4f, 0.25f, t1 * 0.28f }, { 8.93f, 0.12f, t1 * 0.14f } },
                               0.0008f );
    normalizeTo( m, 0.55f * vel );
    return m;
}

Mono flute( Rng &rng, float hz, float dur, float vel, float vib )
{
    const float release = 0.16f;
    const size_t n = static_cast<size_t>( ( dur + release ) * Rate );
    Mono         out( n );
    float        ph = 0.0f, vph = 0.0f;
    Svf          breath;
    breath.set( hz * 2.0f, 1.2f );
    const float vibRate = 4.8f + 0.5f * rng.rnd();
    for ( size_t i = 0; i < n; ++i )
    {
        const float t = static_cast<float>( i ) / Rate;
        vph += TwoPi * vibRate / Rate;
        const float vibAmt = vib * 0.0055f * std::fmin( std::fmax( ( t - 0.18f ) / 0.35f, 0.0f ), 1.0f );
        const float scoop = 1.0f - 0.012f * std::exp( -t / 0.05f );
        ph += TwoPi * hz * scoop * ( 1.0f + vibAmt * std::sin( vph ) ) / Rate;
        float env = std::fmin( t / 0.075f, 1.0f );
        env = env * env * ( 3.0f - 2.0f * env );
        if ( t > dur ) env *= std::exp( -( t - dur ) / ( release * 0.35f ) );
        const float swell = 0.92f + 0.08f * std::sin( vph * 0.5f );
        const float tone = std::sin( ph ) + 0.2f * std::sin( 2.0f * ph ) + 0.05f * std::sin( 3.0f * ph );
        breath.run( rng.white() );
        const float chiff = 0.6f * std::exp( -t / 0.035f );
        out[i] = ( tone + breath.m_band * ( 0.20f + chiff ) ) * env * swell;
    }
    normalizeTo( out, 0.55f * vel );
    fadeEnd( out, 0.01f );
    return out;
}

Mono epiano( float hz, float dur, float vel )
{
    const float release = 0.3f;
    const size_t n = static_cast<size_t>( ( dur + release ) * Rate );
    Mono         out( n );
    const float  det[2] = { 0.9992f, 1.0013f };
    float        ph[2] = {}, mph[2] = {};
    const float  amp = 0.6f + 1.4f * vel;
    for ( size_t i = 0; i < n; ++i )
    {
        const float t = static_cast<float>( i ) / Rate;
        const float index = amp * std::exp( -t / 0.30f ) + 0.12f;
        float       x = 0.0f;
        for ( int k = 0; k < 2; ++k )
        {
            mph[k] += TwoPi * hz * det[k] / Rate;
            ph[k] += TwoPi * hz * det[k] / Rate;
            x += std::sin( ph[k] + index * std::sin( mph[k] ) );
        }
        const float tine = 0.05f * std::sin( 14.0f * mph[0] ) * std::exp( -t / 0.04f );
        float       env = envAD( t, 0.003f, std::clamp( 2.4f * std::pow( 261.0f / hz, 0.3f ), 0.8f, 3.0f ) );
        if ( t > dur ) env *= std::exp( -( t - dur ) / ( release * 0.35f ) );
        out[i] = ( x * 0.5f + tine ) * env;
    }
    normalizeTo( out, 0.5f * vel );
    fadeEnd( out, 0.01f );
    return out;
}

Mono softBass( float hz, float dur, float vel )
{
    const size_t n = static_cast<size_t>( dur * Rate );
    Mono         out( n );
    float        ph = 0.0f;
    for ( size_t i = 0; i < n; ++i )
    {
        const float t = static_cast<float>( i ) / Rate;
        ph += TwoPi * hz / Rate;
        const float x = std::sin( ph ) + 0.30f * std::sin( 2.0f * ph ) * std::exp( -t / 0.25f ) + 0.08f * std::sin( 3.0f * ph ) * std::exp( -t / 0.1f );
        out[i] = x * envAD( t, 0.006f, std::fmax( dur * 0.45f, 0.2f ) );
    }
    normalizeTo( out, 0.6f * vel );
    fadeEnd( out, 0.03f );
    return out;
}

Mono pad( float hz, float dur, float vel )
{
    const float  attack = 0.55f, release = 0.8f;
    const size_t n = static_cast<size_t>( ( dur + release ) * Rate );
    Mono         out( n, 0.0f );
    const float  det[3] = { 0.9965f, 1.0f, 1.0035f };
    for ( int k = 0; k < 3; ++k )
        for ( int h = 1; h <= 5; ++h )
        {
            const float w = TwoPi * hz * det[k] * static_cast<float>( h ) / Rate, a = 1.0f / std::pow( static_cast<float>( h ), 1.5f );
            if ( hz * static_cast<float>( h ) > 9000.0f ) break;
            for ( size_t i = 0; i < n; ++i ) out[i] += a * std::sin( w * static_cast<float>( i ) + static_cast<float>( k * 2 + h ) );
        }
    for ( size_t i = 0; i < n; ++i )
    {
        const float t = static_cast<float>( i ) / Rate;
        float       env = std::fmin( t / attack, 1.0f );
        env = env * env * ( 3.0f - 2.0f * env );
        if ( t > dur ) env *= std::exp( -( t - dur ) / ( release * 0.3f ) );
        out[i] *= env * ( 0.92f + 0.08f * std::sin( 0.9f * t ) );
    }
    normalizeTo( out, 0.45f * vel );
    fadeEnd( out, 0.02f );
    return out;
}

namespace
{

/** @brief A feedback comb filter with a damped loop. */
struct CombS
{
    Mono  m_buf;
    int   m_i = 0;
    float m_store = 0.0f;
    void  init( int n ) { m_buf.assign( static_cast<size_t>( n ), 0.0f ); }
    float run( float x, float feedback, float damp )
    {
        const float y = m_buf[m_i];
        m_store = y * ( 1.0f - damp ) + m_store * damp;
        m_buf[m_i] = x + m_store * feedback;
        if ( ++m_i >= static_cast<int>( m_buf.size() ) ) m_i = 0;
        return y;
    }
};

/** @brief A Schroeder all pass. */
struct AllPassS
{
    Mono m_buf;
    int  m_i = 0;
    void init( int n ) { m_buf.assign( static_cast<size_t>( n ), 0.0f ); }
    float run( float x )
    {
        const float b = m_buf[m_i], y = b - x;
        m_buf[m_i] = x + b * 0.5f;
        if ( ++m_i >= static_cast<int>( m_buf.size() ) ) m_i = 0;
        return y;
    }
};

}   // namespace

void reverb( Stereo &s, float room, float damp, float wet, float tail )
{
    const size_t n = s.size() + static_cast<size_t>( tail * Rate );
    s.resize( n );
    static const int combs[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
    static const int aps[4] = { 556, 441, 341, 225 };
    CombS            cl[8], cr[8];
    AllPassS         al[4], ar[4];
    for ( int k = 0; k < 8; ++k ) cl[k].init( combs[k] ), cr[k].init( combs[k] + 23 );
    for ( int k = 0; k < 4; ++k ) al[k].init( aps[k] ), ar[k].init( aps[k] + 23 );
    const float fb = 0.70f + 0.28f * std::clamp( room, 0.0f, 1.0f ), dp = std::clamp( damp, 0.0f, 0.95f);
    for ( size_t i = 0; i < n; ++i )
    {
        const float in = ( s.m_l[i] + s.m_r[i] ) * 0.015f;
        float       l = 0.0f, r = 0.0f;
        for ( int k = 0; k < 8; ++k ) l += cl[k].run( in, fb, dp ), r += cr[k].run( in, fb, dp );
        for ( int k = 0; k < 4; ++k ) l = al[k].run( l ), r = ar[k].run( r );
        s.m_l[i] += l * wet * 3.0f;
        s.m_r[i] += r * wet * 3.0f;
    }
}

void echo( Stereo &s, float delay, float feedback, float mix )
{
    const size_t d = static_cast<size_t>( delay * Rate );
    const size_t n = s.size() + d * 5;
    const size_t orig = s.size();
    s.resize( n );
    Mono wl( n, 0.0f ), wr( n, 0.0f );
    for ( size_t i = d; i < n; ++i )
    {
        wl[i] = ( i - d < orig ? s.m_l[i - d] : 0.0f ) + feedback * wl[i - d];
        wr[i] = ( i - d < orig ? s.m_r[i - d] : 0.0f ) + feedback * wr[i - d];
    }
    for ( size_t i = 0; i < n; ++i ) s.m_l[i] += mix * wl[i], s.m_r[i] += mix * wr[i];
}

void lowpass( Stereo &s, float fc )
{
    OnePole a, b;
    a.set( fc );
    b.set( fc );
    for ( size_t i = 0; i < s.size(); ++i ) s.m_l[i] = a.run( s.m_l[i] ), s.m_r[i] = b.run( s.m_r[i] );
}

bool writeWav( const std::string &path, const Stereo &s )
{
    std::ofstream f( path, std::ios::binary );
    if ( !f ) return false;
    const uint32_t frames = static_cast<uint32_t>( s.size() ), dataBytes = frames * 4u, riff = 36u + dataBytes;
    auto           w32 = [&]( uint32_t v ) { f.write( reinterpret_cast<const char *>( &v ), 4 ); };
    auto           w16 = [&]( uint16_t v ) { f.write( reinterpret_cast<const char *>( &v ), 2 ); };
    f.write( "RIFF", 4 );
    w32( riff );
    f.write( "WAVEfmt ", 8 );
    w32( 16 );
    w16( 1 );
    w16( 2 );
    w32( Rate );
    w32( Rate * 4 );
    w16( 4 );
    w16( 16 );
    f.write( "data", 4 );
    w32( dataBytes );
    for ( uint32_t i = 0; i < frames; ++i )
    {
        const int16_t l = static_cast<int16_t>( std::lround( std::clamp( s.m_l[i], -1.0f, 1.0f ) * 32767.0f ) );
        const int16_t r = static_cast<int16_t>( std::lround( std::clamp( s.m_r[i], -1.0f, 1.0f ) * 32767.0f ) );
        f.write( reinterpret_cast<const char *>( &l ), 2 );
        f.write( reinterpret_cast<const char *>( &r ), 2 );
    }
    return static_cast<bool>( f );
}

}   // namespace synth
}   // namespace evergreen
