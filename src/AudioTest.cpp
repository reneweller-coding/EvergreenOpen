/**
 * @file AudioTest.cpp
 * @brief --audio-test: every sound, every ambience (20 s) and every piece of music (a full loop) as a WAV file; the
 *        generated music and the spoken lines listed with their numbers; the voice queue's rules run offline.
 * @author Rene Weller
 */
#include "Mix.h"
#include "AudioTest.h"

#include "Ambience.h"
#include "Audio.h"
#include "Config.h"
#include "Lang.h"
#include "Music.h"
#include "Samples.h"
#include "Sfx.h"
#include "Voice.h"
#include "Weather.h"

#include <raylib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>
#include <thread>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace evergreen
{

using namespace synth;

namespace
{

const char *ThemeNames[8] = { "parkland", "lakes", "links", "autumn", "alpine", "orchard", "heath", "vineyard" };
const char *MoodNames[4] = { "morning", "midday", "afternoon", "evening" };

/** @brief How a course's place sounds (the water near the tees, the wind) for the test files. */
AmbienceSceneS sceneFor( int theme, int mood )
{
    AmbienceSceneS s;
    s.m_theme = theme;
    s.m_mood = mood;
    s.m_wind = 0.45f;
    static const float pond[8] = { 0.3f, 0.6f, 0.8f, 0.0f, 0.0f, 0.35f, 0.35f, 0.0f }, stream[8] = { 0.3f, 0.0f, 0.0f, 0.2f, 0.6f, 0.0f, 0.0f, 0.45f };
    s.m_pond = pond[theme];
    s.m_stream = stream[theme];
    return s;
}

/** @brief Writes one file and prints a line about it. */
bool emit( const std::filesystem::path &dir, const std::string &name, const Stereo &s )
{
    const std::string path = ( dir / ( name + ".wav" ) ).string();
    const bool        ok = writeWav( path, s );
    std::printf( "%-26s %7.2f s  peak %.3f  rms %.4f %s\n", name.c_str(), static_cast<double>( s.size() ) / Rate, static_cast<double>( s.peak() ), static_cast<double>( s.rms() ),
                 ok ? "" : "WRITE FAILED" );
    return ok;
}

/** @return whether a name is wanted by the request */
bool wanted( const std::string &what, const std::string &name, const char *group )
{
    return what == "all" || what == group || name.rfind( what, 0 ) == 0;
}

/** @return dBFS of an RMS or peak value */
double db( double v )
{
    return 20.0 * std::log10( std::max( v, 1e-9 ) );
}

/** @return a file's size in bytes (0 when missing) */
uintmax_t fileSize( const std::string &rel )
{
    std::error_code ec;
    const uintmax_t n = std::filesystem::file_size( assetsDir() + "/" + rel, ec );
    return ec ? 0 : n;
}

/**
 * @brief The generated music: per piece its length, rate, level, peak and how its loop meets itself (the step from the
 *        last frame to the first against the piece's own steps), as the game's decoder (stb_vorbis) reads it; and 20 s
 *        around the loop's seam as a WAV for the ear (gen_<cue>_seam.wav).
 * @return the problems found
 */
int listGeneratedMusic( const std::filesystem::path &dir, int &count )
{
    int       failed = 0;
    uintmax_t total = 0;
    for ( int c = 0; c < musicCueCount(); ++c )
    {
        const std::string  rel = std::string( "music/" ) + musicCueName( c ) + ".ogg";
        std::vector<float> l, r;
        int                rate = 0, ch = 0;
        if ( !loadOgg( rel, l, r, rate, ch ) )
        {
            std::printf( "gen %-10s (no file: the synthesized score plays)\n", musicCueName( c ) );
            continue;
        }
        const uintmax_t size = fileSize( rel );
        total += size;
        double sum = 0.0, peak = 0.0, mono = 0.0;
        for ( size_t i = 0; i < l.size(); ++i )
        {
            sum += 0.5 * ( l[i] * l[i] + r[i] * r[i] );
            mono += 0.25 * ( l[i] + r[i] ) * ( l[i] + r[i] );
            peak = std::max( { peak, static_cast<double>( std::fabs( l[i] ) ), static_cast<double>( std::fabs( r[i] ) ) } );
        }
        const double rms = std::sqrt( sum / std::max<size_t>( 1, l.size() ) ), monoRms = std::sqrt( mono / std::max<size_t>( 1, l.size() ) );
        // The seam: the jump from the last frame to the first against the 99th percentile of the piece's own steps.
        std::vector<float> steps;
        for ( size_t i = 1; i < std::min<size_t>( l.size(), 200000 ); ++i ) steps.push_back( std::fabs( l[i] - l[i - 1] ) );
        std::sort( steps.begin(), steps.end() );
        const double ordinary = steps.empty() ? 0.0 : steps[steps.size() * 99 / 100];
        const double seam = std::max( std::fabs( l.front() - l.back() ), std::fabs( r.front() - r.back() ) );
        const bool   loops = std::string( musicCueName( c ) ) != "fanfare";   // the fanfare plays once
        const bool   ok = rate == Rate && peak < 1.0 && ( !loops || seam <= std::max( 0.02, 4.0 * ordinary ) );
        std::printf( "gen %-10s %6.1f s %5d Hz %d ch %6.0f KB  rms %6.1f dB  peak %5.1f dB  mono %+4.1f dB%s%s\n", musicCueName( c ),
                     static_cast<double>( l.size() ) / rate, rate, ch, size / 1024.0, db( rms ), db( peak ), db( monoRms ) - db( rms ),
                     loops ? TextFormat( "  seam step %.4f (steps %.4f)", seam, ordinary ) : "", ok ? "" : "  PROBLEM" );
        failed += ok ? 0 : 1;
        if ( loops && rate == Rate )
        {
            // 10 s before the end and 10 s from the start: what the player hears at the wrap.
            const size_t half = std::min<size_t>( l.size() / 2, static_cast<size_t>( 10 * Rate ) );
            Stereo       s;
            s.resize( 2 * half );
            for ( size_t i = 0; i < half; ++i )
            {
                s.m_l[i] = l[l.size() - half + i], s.m_r[i] = r[r.size() - half + i];
                s.m_l[half + i] = l[i], s.m_r[half + i] = r[i];
            }
            failed += emit( dir, std::string( "gen_" ) + musicCueName( c ) + "_seam", s ) ? 0 : 1;
        }
        ++count;
    }
    std::printf( "generated music: %.1f MB\n", total / 1e6 );
    // The synthesized pieces' level, to compare (the engine plays both at one gain).
    for ( PieceE p : { PieceE::TITLE, PieceE::PARKLAND, PieceE::ALPINE } )
    {
        const Stereo s = renderPiece( p, 1u );
        std::printf( "synth %-10s rms %6.1f dB  peak %5.1f dB\n", pieceName( p ), db( s.rms() ), db( s.peak() ) );
    }
    return failed;
}

/**
 * @brief The spoken lines: per language and speaker how many files and seconds, every listed file there, the longest
 *        and shortest, the size; and the voice queue's rules with a made-up clock.
 * @return the problems found
 */
int listVoices( int &count )
{
    int          failed = 0;
    std::string  report;
    const int    broken = voiceSelfTest( report );
    std::printf( "voice queue (offline, a made-up clock):\n%s", report.c_str() );
    failed += broken;
    std::string list;
    const std::string path = assetsDir() + "/voice/voices.txt";
    if ( char *text = FileExists( path.c_str() ) ? LoadFileText( path.c_str() ) : nullptr )
    {
        list = text;
        UnloadFileText( text );
    }
    VoiceCatalogue cat;
    std::printf( "voice list: %d categories (%s)\n", cat.parse( list ), path.c_str() );
    struct TallyS
    {
        int    m_files = 0, m_missing = 0;
        double m_seconds = 0.0, m_min = 1e9, m_max = 0.0;
        std::string m_minName, m_maxName;
        uintmax_t   m_bytes = 0;
    };
    std::map<std::string, TallyS> tally;
    uintmax_t                     total = 0;
    for ( const auto &e : cat.all() )
    {
        const std::string lang = e.first.substr( 0, 2 );
        const size_t      sp = e.first.find( ' ', 3 );
        const std::string who = e.first.substr( 3, sp - 3 ), category = e.first.substr( sp + 1 );
        TallyS           &t = tally[lang + " " + who];
        for ( int v = 1; v <= e.second; ++v )
        {
            const VoiceLineS   line{ who, category, v, lang == "en" ? 1 : 0, VoicePrioE::COMMENT };
            std::vector<float> l, r;
            int                rate = 0, ch = 0;
            if ( !loadOgg( voiceFile( line ), l, r, rate, ch ) )
            {
                ++t.m_missing;
                std::printf( "  MISSING %s\n", voiceFile( line ).c_str() );
                continue;
            }
            const double sec = static_cast<double>( l.size() ) / rate;
            ++t.m_files;
            t.m_seconds += sec;
            t.m_bytes += fileSize( voiceFile( line ) );
            if ( sec < t.m_min ) t.m_min = sec, t.m_minName = category + "_" + std::to_string( v );
            if ( sec > t.m_max ) t.m_max = sec, t.m_maxName = category + "_" + std::to_string( v );
        }
    }
    for ( const auto &t : tally )
    {
        std::printf( "voice %-12s %4d files %6.1f s %6.0f KB  shortest %.2f s (%s)  longest %.2f s (%s)%s\n", t.first.c_str(), t.second.m_files,
                     t.second.m_seconds, t.second.m_bytes / 1024.0, t.second.m_min, t.second.m_minName.c_str(), t.second.m_max, t.second.m_maxName.c_str(),
                     t.second.m_missing ? TextFormat( "  %d MISSING", t.second.m_missing ) : "" );
        total += t.second.m_bytes;
        count += t.second.m_files;
        failed += t.second.m_missing;
    }
    std::printf( "voices: %.2f MB\n", total / 1e6 );
    return failed;
}

/** @brief Writes an OGG of the assets as it decodes (16 bit at its own rate): for tools/loudness.py. */
void dumpRaw( const std::filesystem::path &dir, const std::string &name, const std::string &ogg )
{
    std::vector<float> l, r;
    int                rate = 0, channels = 0;
    if ( !loadOgg( ogg, l, r, rate, channels ) ) return;
    const uint32_t       ch = channels > 1 ? 2u : 1u, bytes = static_cast<uint32_t>( l.size() ) * ch * 2u;
    std::vector<int16_t> pcm;
    pcm.reserve( l.size() * ch );
    for ( size_t i = 0; i < l.size(); ++i )
        for ( uint32_t c = 0; c < ch; ++c ) pcm.push_back( static_cast<int16_t>( std::clamp( c ? r[i] : l[i], -1.0f, 1.0f ) * 32767.0f ) );
    FILE *f = std::fopen( ( dir / ( name + ".wav" ) ).string().c_str(), "wb" );
    if ( !f ) return;
    auto u32 = [&]( uint32_t v ) { std::fwrite( &v, 4, 1, f ); };
    auto u16 = [&]( uint16_t v ) { std::fwrite( &v, 2, 1, f ); };
    std::fwrite( "RIFF", 1, 4, f ), u32( 36u + bytes ), std::fwrite( "WAVEfmt ", 1, 8, f ), u32( 16u ), u16( 1 ), u16( static_cast<uint16_t>( ch ) );
    u32( static_cast<uint32_t>( rate ) ), u32( static_cast<uint32_t>( rate ) * ch * 2u ), u16( static_cast<uint16_t>( ch * 2u ) ), u16( 16 );
    std::fwrite( "data", 1, 4, f ), u32( bytes ), std::fwrite( pcm.data(), 2, pcm.size(), f );
    std::fclose( f );
}

/** @brief Every generated piece, bed and spoken line decoded (group "raw"). */
int dumpAssets( const std::filesystem::path &dir )
{
    for ( int c = 0; c < musicCueCount(); ++c ) dumpRaw( dir, std::string( "rawmusic_" ) + musicCueName( c ), std::string( "music/" ) + musicCueName( c ) + ".ogg" );
    for ( int t = 0; t < 8; ++t ) dumpRaw( dir, std::string( "rawbed_" ) + ThemeNames[t], std::string( "sound/amb_" ) + ThemeNames[t] + ".ogg" );
    const std::string path = assetsDir() + "/voice/voices.txt";
    VoiceCatalogue    cat;
    if ( char *text = FileExists( path.c_str() ) ? LoadFileText( path.c_str() ) : nullptr )
    {
        cat.parse( text );
        UnloadFileText( text );
    }
    int n = 0;
    for ( const auto &e : cat.all() )
    {
        const std::string lang = e.first.substr( 0, 2 );
        const size_t      sp = e.first.find( ' ', 3 );
        const std::string who = e.first.substr( 3, sp - 3 ), category = e.first.substr( sp + 1 );
        for ( int v = 1; v <= e.second; ++v, ++n )
            dumpRaw( dir, "rawvoice_" + lang + "_" + who + "_" + category + "_" + std::to_string( v ),
                     voiceFile( VoiceLineS{ who, category, v, lang == "en" ? 1 : 0, VoicePrioE::COMMENT } ) );
    }
    return n;
}

}   // namespace

int runAudioTest( const std::string &what, const std::string &outDir )
{
    namespace fs = std::filesystem;
    const fs::path dir = outDir.empty() ? fs::path( "work/audio" ) : fs::path( outDir );
    std::error_code ec;
    fs::create_directories( dir, ec );
    int         failed = 0, count = 0;
    double      slowSfxMs = 0.0, slowBlockMs = 0.0;   // the slowest sound to build, the slowest block of the engine
    std::string slowSfx;
    const std::string mistakes = checkScores();
    if ( !mistakes.empty() )
    {
        std::printf( "SCORE MISTAKES:\n%s", mistakes.c_str() );
        ++failed;
    }
    const auto t0 = std::chrono::steady_clock::now();
    // The event sounds: at full strength, and the ones whose strength shapes them also soft.
    for ( int i = 0; i < static_cast<int>( SoundE::COUNT ); ++i )
    {
        const SoundE      s = static_cast<SoundE>( i );
        const std::string name = std::string( "sfx_" ) + soundName( s );
        if ( !wanted( what, name, "sfx" ) ) continue;
        const auto   r0 = std::chrono::steady_clock::now();
        const Stereo synthesized = renderSfx( s, 1.0f, 1u );
        const double ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - r0 ).count();
        if ( ms > slowSfxMs ) slowSfxMs = ms, slowSfx = name;
        if ( ms > 4.0 ) std::printf( "  (building %s took %.1f ms)\n", name.c_str(), ms );
        // As the game plays it (a generated take where there is one), and then the recipe alone to compare.
        const Stereo played = makeSound( s, 1.0f, 1u );
        const bool   sample = played.size() != synthesized.size() || played.m_l != synthesized.m_l;
        failed += emit( dir, name, played ) ? 0 : 1;
        failed += emit( dir, name + "_soft", makeSound( s, 0.2f, 2u ) ) ? 0 : 1;
        count += 2;
        if ( sample )
        {
            failed += emit( dir, name + "_synth", synthesized ) ? 0 : 1;
            ++count;
        }
        // The 0.5 sounds come in variants: two more of each.
        if ( s >= SoundE::DOG_BARK )
            for ( uint32_t v = 2; v <= 3; ++v )
            {
                failed += emit( dir, name + "_v" + std::to_string( v ), makeSound( s, 1.0f, 10u + v ) ) ? 0 : 1;
                ++count;
            }
    }
    // The ambiences: 20 s each.
    for ( int t = 0; t < 8; ++t )
        for ( int m = 0; m < 4; ++m )
        {
            if ( m != 2 && m != 3 && !( m == 0 && t == 0 ) && !( m == 1 && t >= 5 ) && !( m == 0 && t == 7 ) ) continue;   // afternoon and evening everywhere, a morning and a midday
            const std::string name = std::string( "amb_" ) + ThemeNames[t] + "_" + MoodNames[m];
            if ( !wanted( what, name, "amb" ) ) continue;
            failed += emit( dir, name, Ambience::render( sceneFor( t, m ), 20.0f, 3u + static_cast<uint32_t>( t ) ) ) ? 0 : 1;
            ++count;
        }
    // The weather: a whole summer shower (the 170 s cycle: patter following the rain, a few drops after it, birds back with
    // the rainbow), a steady drizzle, and breezy wind against calm.
    {
        const AmbienceSceneS base = sceneFor( 0, 2 );   // parkland, afternoon
        if ( wanted( what, "amb_rain_shower", "amb" ) )
        {
            failed += emit( dir, "amb_rain_shower",
                            Ambience::renderWeather( base, 170.0f, 21u,
                                                     []( float t, AmbienceSceneS &s )
                                                     {
                                                         s.m_rain = showerRainAt( t + 10.0f );
                                                         s.m_bow = showerBowAt( t + 10.0f );
                                                     } ) )
                          ? 0
                          : 1;
            ++count;
        }
        if ( wanted( what, "amb_rain_drizzle", "amb" ) )
        {
            AmbienceSceneS s = sceneFor( 3, 2 );   // autumn
            s.m_rain = 0.45f;
            s.m_drizzle = true;
            failed += emit( dir, "amb_rain_drizzle", Ambience::render( s, 20.0f, 22u ) ) ? 0 : 1;
            ++count;
        }
        if ( wanted( what, "amb_rain_heavy", "amb" ) )
        {
            AmbienceSceneS s = base;
            s.m_rain = 0.8f;
            failed += emit( dir, "amb_rain_heavy", Ambience::render( s, 20.0f, 23u ) ) ? 0 : 1;
            ++count;
            if ( sampleLoop( "rain" ) )   // the generated rain under it: the synthesized one alone too, to compare
            {
                setSamplesEnabled( false );
                failed += emit( dir, "amb_rain_heavy_synth", Ambience::render( s, 20.0f, 23u ) ) ? 0 : 1;
                AmbienceSceneS d = sceneFor( 3, 2 );
                d.m_rain = 0.45f, d.m_drizzle = true;
                failed += emit( dir, "amb_rain_drizzle_synth", Ambience::render( d, 20.0f, 22u ) ) ? 0 : 1;
                setSamplesEnabled( true );
                count += 2;
            }
        }
        if ( wanted( what, "amb_breezy", "amb" ) )
        {
            AmbienceSceneS s = sceneFor( 0, 2 );
            s.m_wind = 0.8f;
            s.m_breeze = 0.9f;
            failed += emit( dir, "amb_breezy", Ambience::render( s, 20.0f, 24u ) ) ? 0 : 1;
            ++count;
        }
    }
    // The creatures, three events each.
    for ( int i = 0; i < Ambience::speciesCount(); ++i )
    {
        const std::string name = std::string( "amb_creature_" ) + Ambience::speciesName( i );
        if ( !wanted( what, name, "amb" ) ) continue;
        const Stereo heard = Ambience::renderSpecies( i, 3, 5u + static_cast<uint32_t>( i ) );
        failed += emit( dir, name, heard ) ? 0 : 1;
        ++count;
        // Where a generated take stands in, the synthesized creature too (to compare).
        setSamplesEnabled( false );
        const Stereo synthesized = Ambience::renderSpecies( i, 3, 5u + static_cast<uint32_t>( i ) );
        setSamplesEnabled( true );
        if ( synthesized.size() != heard.size() || synthesized.m_l != heard.m_l )
        {
            failed += emit( dir, name + "_synth", synthesized ) ? 0 : 1;
            ++count;
        }
    }
    // The instruments, single notes, to check their tuning (tools/audio_check.py).
    if ( what == "all" || what.rfind( "tune", 0 ) == 0 )
    {
        synth::Rng rng( 5u );
        for ( int midi : { 45, 57, 69, 81 } )
        {
            const float hz = midiHz( static_cast<float>( midi ) );
            const std::pair<const char *, Mono> notes[] = { { "guitar", pluckGuitar( rng, hz, 1.6f, 0.8f, 0.4f ) }, { "marimba", marimba( rng, hz, 1.2f, 0.8f ) },
                                                            { "bell", bell( hz, 1.4f, 0.8f ) }, { "flute", flute( rng, hz, 1.4f, 0.8f, 0.0f ) },
                                                            { "epiano", epiano( hz, 1.4f, 0.8f ) }, { "bass", softBass( hz, 1.4f, 0.8f ) },
                                                            { "pad", pad( hz, 1.4f, 0.8f ) } };
            for ( const auto &n : notes )
            {
                Stereo s;
                s.add( n.second, 0.0, 1.0f );
                failed += emit( dir, std::string( "tune_" ) + n.first + "_" + std::to_string( midi ), s ) ? 0 : 1;
                ++count;
            }
        }
    }
    // Stems of two pieces (the balance of the players), at the level they have in the mix.
    if ( what == "all" || what.rfind( "stem", 0 ) == 0 )
        for ( PieceE piece : { PieceE::TITLE, PieceE::LINKS } )
        {
            // Parts 31 is the mastered piece; 63 (a bit more) is the same band unmastered. A stem gets the master's factor.
            const float  factor = renderPiece( piece, 1u, 31 ).rms() / std::max( renderPiece( piece, 1u, 63 ).rms(), 1e-9f );
            const char *partNames[5] = { "guitar", "chords", "bass", "melody", "bells" };
            for ( int part = 0; part < 5; ++part )
            {
                Stereo st = renderPiece( piece, 1u, 1 << part );
                st.scale( factor );
                failed += emit( dir, std::string( "stem_" ) + pieceName( piece ) + "_" + partNames[part], st ) ? 0 : 1;
                ++count;
            }
        }
    // The music: full loops.
    for ( int p = 0; p < static_cast<int>( PieceE::COUNT ); ++p )
    {
        const PieceE      piece = static_cast<PieceE>( p );
        const std::string name = std::string( "music_" ) + pieceName( piece );
        if ( !wanted( what, name, "music" ) ) continue;
        failed += emit( dir, name, renderPiece( piece, 1u ) ) ? 0 : 1;
        ++count;
    }
    if ( what == "raw" ) count += dumpAssets( dir );
    if ( FILE *f = std::fopen( ( dir / "mixgain.txt" ).string().c_str(), "w" ) )   // for tools/loudness.py
    {
        std::fputs( mixReport().c_str(), f );
        std::fclose( f );
    }
    // The generated music and the voices: numbers (and the seams as short WAVs).
    if ( what == "all" || what.rfind( "gen", 0 ) == 0 ) failed += listGeneratedMusic( dir, count );
    if ( what == "all" || what.rfind( "voice", 0 ) == 0 ) failed += listVoices( count );
    // The engine itself, pulled without a device: one-shots, a scene, the music crossfading, the mixer.
    if ( what == "all" || what.rfind( "engine", 0 ) == 0 )
    {
        Audio audio;
        audio.initOffline();
        audio.setScene( ThemeE::LINKS, MoodE::AFTERNOON, 0.6f, 0.5f, 0.0f );
        audio.setMusic( MusicE::TITLE );
        std::this_thread::sleep_for( std::chrono::seconds( 4 ) );   // the worker renders the title theme
        Stereo           mix;
        std::vector<float> block( 1024 * 2 );
        auto             run = [&]( float seconds, bool paced = false )
        {
            const size_t frames = static_cast<size_t>( seconds * Rate ) / 1024 * 1024;
            for ( size_t done = 0; done < frames; done += 1024 )
            {
                // The voice's queue runs on the wall clock: with a voice the mix is pulled at the speed it plays.
                if ( paced ) std::this_thread::sleep_for( std::chrono::microseconds( 1024 * 1000000 / Rate ) );
                const auto b0 = std::chrono::steady_clock::now();
                audio.pull( block.data(), 1024 );
                slowBlockMs = std::max( slowBlockMs, std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - b0 ).count() );
                const size_t at = mix.size();
                mix.resize( at + 1024 );
                for ( size_t i = 0; i < 1024; ++i ) mix.m_l[at + i] = block[2 * i], mix.m_r[at + i] = block[2 * i + 1];
            }
        };
        run( 3.0f );
        audio.playImpact( ClubKindE::WOOD, SurfaceE::TEE, 0.9f, true );
        run( 1.0f );
        audio.playLanding( SurfaceE::FAIRWAY, 0.8f );
        audio.setRoll( 0.5f, SurfaceE::FAIRWAY );
        run( 1.5f );
        audio.setRoll( 0.0f, SurfaceE::FAIRWAY );
        audio.playShotReaction( 2.0f, true, false );
        audio.setMusic( MusicE::ROUND );
        audio.setScene( ThemeE::ORCHARD, MoodE::MORNING, 0.3f, 0.2f, 0.0f );
        std::this_thread::sleep_for( std::chrono::seconds( 4 ) );
        run( 5.0f );
        audio.playScore( 3, 4 );
        run( 5.0f );
        // The 0.5 sounds through the engine: a generated take (the bark), the background builder (petting, the bell).
        audio.play( SoundE::DOG_BARK );
        run( 0.6f );
        audio.play( SoundE::PET_HAPPY );
        audio.play( SoundE::DOG_WHINE, 0.7f );
        run( 1.5f );
        audio.play( SoundE::VILLAGE_BELL );
        run( 3.0f );
        audio.setMixer( 0.5f, 1.0f, 1.0f );
        audio.setMusic( MusicE::ROUND_SOFT );
        audio.playScore( 5, 4 );
        run( 5.0f );
        // The voice over the soft bed: a hole's call, a shot that ends close to the pin, a birdie; then in English.
        audio.setVoice( true, 1.0f );
        voiceHole( 7, 3 );
        run( 3.5f, true );
        VoiceShotS shot;
        shot.m_lie = SurfaceE::PUTTING_GREEN, shot.m_toPin = 1.1f, shot.m_strokes = 1, shot.m_par = 3, shot.m_golfer = "mats";
        voiceShotEnded( shot );
        run( 4.0f, true );
        shot.m_outcome = OutcomeE::HOLED, shot.m_strokes = 2, shot.m_putt = true, shot.m_holedPutt = 1.1f;
        audio.playScore( 2, 3 );
        voiceShotEnded( shot );
        run( 5.0f, true );
        setLanguage( LangE::EN );
        voiceRoundEnd( -1, 9 );
        audio.setMusic( MusicE::RESULTS );
        std::this_thread::sleep_for( std::chrono::seconds( 2 ) );
        run( 10.0f, true );
        setLanguage( LangE::DE );
        audio.shutdown();
        failed += emit( dir, "engine_mix", mix ) ? 0 : 1;
        ++count;
    }
    // What the sound costs in the package (the APK must stay under 40 MB in all).
    if ( what == "all" || what.rfind( "size", 0 ) == 0 )
    {
        uintmax_t total = 0;
        for ( const char *sub : { "music", "sound", "voice" } )
        {
            uintmax_t       bytes = 0;
            int             files = 0;
            std::error_code e2;
            for ( auto it = fs::recursive_directory_iterator( assetsDir() + "/" + sub, e2 ); !e2 && it != fs::recursive_directory_iterator(); it.increment( e2 ) )
                if ( it->is_regular_file( e2 ) ) bytes += it->file_size( e2 ), ++files;
            std::printf( "size %-6s %4d files %6.2f MB\n", sub, files, bytes / 1e6 );
            total += bytes;
        }
        std::printf( "size audio  %.2f MB\n", total / 1e6 );
    }
    if ( slowSfxMs > 0.0 ) std::printf( "slowest sound to build: %s %.1f ms\n", slowSfx.c_str(), slowSfxMs );
    if ( slowBlockMs > 0.0 ) std::printf( "slowest engine block (1024 frames = 23 ms of sound): %.2f ms\n", slowBlockMs );
    const double secs = std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
    std::printf( "%d files in %s (%.1f s)%s\n", count, dir.string().c_str(), secs, failed ? "  -- PROBLEMS" : "" );
    if ( count == 0 ) std::printf( "nothing matched \"%s\"\n", what.c_str() );
    return failed || count == 0 ? 1 : 0;
}

}   // namespace evergreen
