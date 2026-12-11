/**
 * @file AudioTest.cpp
 * @brief --audio-test: every sound, every ambience (20 s) and every piece of music (a full loop) as a WAV file.
 * @author Rene Weller
 */
#include "AudioTest.h"

#include "Ambience.h"
#include "Audio.h"
#include "Music.h"
#include "Sfx.h"

#include <algorithm>
#include <chrono>
#include <thread>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace evergreen
{

using namespace synth;

namespace
{

const char *ThemeNames[6] = { "parkland", "lakes", "links", "autumn", "alpine", "orchard" };
const char *MoodNames[4] = { "morning", "midday", "afternoon", "evening" };

/** @brief How a course's place sounds (the water near the tees, the wind) for the test files. */
AmbienceSceneS sceneFor( int theme, int mood )
{
    AmbienceSceneS s;
    s.m_theme = theme;
    s.m_mood = mood;
    s.m_wind = 0.45f;
    static const float pond[6] = { 0.3f, 0.6f, 0.8f, 0.0f, 0.0f, 0.35f }, stream[6] = { 0.3f, 0.0f, 0.0f, 0.2f, 0.6f, 0.0f };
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
        const Stereo rendered = renderSfx( s, 1.0f, 1u );
        const double ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - r0 ).count();
        if ( ms > slowSfxMs ) slowSfxMs = ms, slowSfx = name;
        if ( ms > 4.0 ) std::printf( "  (building %s took %.1f ms)\n", name.c_str(), ms );
        failed += emit( dir, name, rendered ) ? 0 : 1;
        failed += emit( dir, name + "_soft", renderSfx( s, 0.2f, 2u ) ) ? 0 : 1;
        count += 2;
    }
    // The ambiences: 20 s each.
    for ( int t = 0; t < 6; ++t )
        for ( int m = 0; m < 4; ++m )
        {
            if ( m != 2 && m != 3 && !( m == 0 && t == 0 ) && !( m == 1 && t == 5 ) ) continue;   // afternoon and evening everywhere, a morning and a midday
            const std::string name = std::string( "amb_" ) + ThemeNames[t] + "_" + MoodNames[m];
            if ( !wanted( what, name, "amb" ) ) continue;
            failed += emit( dir, name, Ambience::render( sceneFor( t, m ), 20.0f, 3u + static_cast<uint32_t>( t ) ) ) ? 0 : 1;
            ++count;
        }
    // The creatures, three events each.
    for ( int i = 0; i < Ambience::speciesCount(); ++i )
    {
        const std::string name = std::string( "amb_creature_" ) + Ambience::speciesName( i );
        if ( !wanted( what, name, "amb" ) ) continue;
        failed += emit( dir, name, Ambience::renderSpecies( i, 3, 5u + static_cast<uint32_t>( i ) ) ) ? 0 : 1;
        ++count;
    }
    // The instruments, single notes, to check their tuning (tools/audio_check.py).
    if ( what == "all" || what.rfind( "tune", 0 ) == 0 )
    {
        Rng rng( 5u );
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
        auto             run = [&]( float seconds )
        {
            const size_t frames = static_cast<size_t>( seconds * Rate ) / 1024 * 1024;
            for ( size_t done = 0; done < frames; done += 1024 )
            {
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
        audio.setMixer( 0.5f, 1.0f, 1.0f );
        audio.setMusic( MusicE::ROUND_SOFT );
        audio.playScore( 5, 4 );
        run( 5.0f );
        audio.shutdown();
        failed += emit( dir, "engine_mix", mix ) ? 0 : 1;
        ++count;
    }
    if ( slowSfxMs > 0.0 ) std::printf( "slowest sound to build: %s %.1f ms\n", slowSfx.c_str(), slowSfxMs );
    if ( slowBlockMs > 0.0 ) std::printf( "slowest engine block (1024 frames = 23 ms of sound): %.2f ms\n", slowBlockMs );
    const double secs = std::chrono::duration<double>( std::chrono::steady_clock::now() - t0 ).count();
    std::printf( "%d files in %s (%.1f s)%s\n", count, dir.string().c_str(), secs, failed ? "  -- PROBLEMS" : "" );
    if ( count == 0 ) std::printf( "nothing matched \"%s\"\n", what.c_str() );
    return failed || count == 0 ? 1 : 0;
}

}   // namespace evergreen
