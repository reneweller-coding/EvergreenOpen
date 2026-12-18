/**
 * @file Samples.cpp
 * @brief The generated short sounds, decoded once (raylib's stb_vorbis through loadOgg(), so also from the APK).
 * @author Rene Weller
 */
#include "Samples.h"

#include "Audio.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>

namespace evergreen
{

namespace
{

std::mutex                       g_lock;            ///< guards the sets and the last choices
std::map<std::string, SampleSet> g_sets;            ///< loaded so far (a missing sound: an empty set)
std::map<std::string, size_t>    g_last;            ///< the variant played last per name
std::map<std::string, std::shared_ptr<const synth::Stereo>> g_loops;   ///< the loops loaded (nullptr: no file)
std::atomic<bool>                g_enabled{ true };
const SampleSet                  g_none;            ///< when switched off

/** @brief Resamples linearly to the engine's rate (or by a playback rate). */
synth::Mono resample( const synth::Mono &x, double step )
{
    if ( x.empty() || std::fabs( step - 1.0 ) < 1e-6 ) return x;
    const size_t n = static_cast<size_t>( static_cast<double>( x.size() - 1 ) / step );
    synth::Mono  y( n );
    for ( size_t i = 0; i < n; ++i )
    {
        const double p = static_cast<double>( i ) * step;
        const size_t k = static_cast<size_t>( p );
        const float  f = static_cast<float>( p - static_cast<double>( k ) );
        y[i] = x[k] + ( x[std::min( k + 1, x.size() - 1 )] - x[k] ) * f;
    }
    return y;
}

/** @brief Loads a sound's variants (g_lock held). */
const SampleSet &load( const std::string &name )
{
    const auto it = g_sets.find( name );
    if ( it != g_sets.end() ) return it->second;
    SampleSet set;
    for ( int v = 1; v <= 8; ++v )
    {
        std::vector<float> l, r;
        int                rate = 0, ch = 0;
        if ( !loadOgg( "sound/sfx/" + name + "_" + std::to_string( v ) + ".ogg", l, r, rate, ch ) ) break;
        for ( size_t i = 0; i < l.size(); ++i ) l[i] = 0.5f * ( l[i] + r[i] );
        set.push_back( std::make_shared<const synth::Mono>( resample( l, static_cast<double>( rate ) / synth::Rate ) ) );
    }
    return g_sets.emplace( name, std::move( set ) ).first->second;
}

}   // namespace

const std::vector<std::string> &sampleNames()
{
    // tools/sfx.txt's names (the rain is a loop, not a one-shot).
    static const std::vector<std::string> names = { "sheep", "raven", "churchbell", "lark", "gull", "dog_bark", "dog_yip", "dog_whine", "badger",
                                                    "fox", "hedgehog", "duck", "squirrel", "sticker_peel", "page_turn", "windmill" };
    return names;
}

const SampleSet &samples( const std::string &name )
{
    if ( !g_enabled.load() ) return g_none;
    std::lock_guard<std::mutex> lock( g_lock );
    return load( name );
}

void preloadSamples()
{
    for ( const std::string &n : sampleNames() ) samples( n );
}

void setSamplesEnabled( bool on )
{
    g_enabled = on;
}

std::shared_ptr<const synth::Stereo> sampleLoop( const std::string &name )
{
    if ( !g_enabled.load() ) return nullptr;
    std::lock_guard<std::mutex> lock( g_lock );
    const auto                  it = g_loops.find( name );
    if ( it != g_loops.end() ) return it->second;
    std::vector<float> l, r;
    int                rate = 0, ch = 0;
    std::shared_ptr<synth::Stereo> loop;
    if ( loadOgg( "sound/" + name + ".ogg", l, r, rate, ch ) )
    {
        // Resampled as a loop: its start appended, so the wrap stays seamless.
        const double step = static_cast<double>( rate ) / synth::Rate;
        l.push_back( l.front() ), r.push_back( r.front() );
        loop = std::make_shared<synth::Stereo>();
        loop->m_l = resample( l, step ), loop->m_r = resample( r, step );
        const size_t n = std::min( loop->m_l.size(), loop->m_r.size() );
        loop->m_l.resize( n ), loop->m_r.resize( n );
    }
    g_loops[name] = loop;
    return loop;
}

synth::Mono pickSample( const std::string &name, uint32_t seed, float pitch )
{
    const SampleSet &set = samples( name );
    if ( set.empty() ) return {};
    size_t pick = ( seed * 2654435761u >> 7 ) % set.size();
    {
        std::lock_guard<std::mutex> lock( g_lock );
        auto                        it = g_last.find( name );
        if ( set.size() > 1 && it != g_last.end() && it->second == pick ) pick = ( pick + 1 ) % set.size();
        g_last[name] = pick;
    }
    return resample( *set[pick], std::clamp( static_cast<double>( pitch ), 0.5, 2.0 ) );
}

}   // namespace evergreen
