/**
 * @file Audio.cpp
 * @brief The game's sound engine: it mixes the one-shot sounds (rendered by Sfx.cpp when asked for), the ambience
 *        (Ambience.cpp, generated live), the music and the spoken lines in the audio callback, with four mixer volumes
 *        and a master volume.
 *
 * The music is a generated piece (assets/music/<cue>.ogg, made by tools/make_music.py at the engine's 44.1 kHz) decoded
 * as it plays, or, where that file is missing or the setting asks for it, the synthesized score (Music.cpp, rendered
 * once in a worker thread and looped). The OGG's bytes are read through raylib's LoadFileData (so also from inside an
 * Android APK) and decoded with raylib's own stb_vorbis; a decoder is opened in the worker thread and handed to the
 * audio thread, which only decodes and hands it back when done (nothing is opened, closed or freed in the callback).
 *
 * The voice (Voice.h) is one more channel: the builder thread asks the queue for the next line, loads its file lazily
 * (kept for later) and hands it to the callback, which plays it and ducks the music a little meanwhile.
 *
 * @author Rene Weller
 */
#include "Mix.h"
#include "Audio.h"

#include "Ambience.h"
#include "Assets.h"
#include "Config.h"
#include "CrowdSound.h"
#include "Music.h"
#include "Samples.h"
#include "Sfx.h"
#include "Voice.h"

#include <raylib.h>

#define STB_VORBIS_HEADER_ONLY
#include "external/stb_vorbis.c"   // raylib's (raudio.c compiles it); only the declarations here

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace evergreen
{

namespace
{

using synth::Rate;
using synth::Stereo;

constexpr size_t MaxShots = 40;
constexpr int    StreamBase = 100;   ///< music ids from here on are generated pieces (StreamBase + cue)
constexpr int    BedBase = 200;      ///< the ambience beds: BedBase + ThemeE (assets/sound/amb_<theme>.ogg)
constexpr float  DuckLevel = 0.62f;  ///< the music under a spoken line (-4 dB)
constexpr float  SoftCutHz = 2600.0f;   ///< ROUND_SOFT: the music's highs rolled off above this (a darker, calmer bed)
// The generated pieces are levelled to about -20.5 LUFS (tools/make_music.py), the synthesized ones measure about the
// same (--audio-test prints both): one gain for both keeps ROUND / ROUND_SOFT where they were.
// The lines are levelled to -17 LUFS, the golfers -18 (tools/make_voices.py). The weights of the groups: Mix.h.

const char *CueNames[] = { "title", "parkland", "lakes", "links", "autumn", "alpine", "orchard", "heath", "vineyard", "results", "fanfare" };
const char *ThemeFiles[] = { "parkland", "lakes", "links", "autumn", "alpine", "orchard", "heath", "vineyard" };   ///< ThemeE's order
constexpr int CueTitle = 0, CueTheme = 1, CueResults = 9, CueFanfare = 10;

/** @brief A rendered piece of music as 16 bit stereo (a full loop is 15 MB, not 30). */
struct MusicBufS
{
    std::vector<int16_t> m_pcm;   ///< left, right, left ...
    size_t frames() const { return m_pcm.size() / 2; }
};

/** @brief A generated piece being decoded as it plays: the file's bytes and a decoder of its own. */
struct OggStreamS
{
    std::shared_ptr<const std::vector<unsigned char>> m_bytes;   ///< the whole OGG file (the decoder reads from it)
    stb_vorbis                                       *m_v = nullptr;
    int                                               m_channels = 2;
    std::vector<float>                                m_mono;    ///< a mono file's scratch

    OggStreamS() = default;
    OggStreamS( const OggStreamS & ) = delete;
    OggStreamS &operator=( const OggStreamS & ) = delete;
    ~OggStreamS()
    {
        if ( m_v ) stb_vorbis_close( m_v );
    }

    /**
     * @brief Decodes the next frames, from the start again at the end (the file is a seamless loop).
     * @param[out] lr      frames * 2 floats
     * @param[in]  frames  how many
     */
    void read( float *lr, unsigned frames )
    {
        unsigned got = 0;
        int      restarts = 0;
        while ( got < frames )
        {
            int n = 0;
            if ( m_channels >= 2 )
                n = stb_vorbis_get_samples_float_interleaved( m_v, 2, lr + 2 * got, static_cast<int>( ( frames - got ) * 2 ) );
            else
            {
                n = stb_vorbis_get_samples_float_interleaved( m_v, 1, m_mono.data(), static_cast<int>( std::min<size_t>( frames - got, m_mono.size() ) ) );
                for ( int i = 0; i < n; ++i ) lr[2 * ( got + i )] = lr[2 * ( got + i ) + 1] = m_mono[i];
            }
            if ( n <= 0 )
            {
                if ( ++restarts > 1 ) break;   // an empty or broken file: silence rather than a spin
                stb_vorbis_seek_start( m_v );
                continue;
            }
            restarts = 0;
            got += static_cast<unsigned>( n );
        }
        for ( ; got < frames; ++got ) lr[2 * got] = lr[2 * got + 1] = 0.0f;
    }
};

/** @brief A sound waiting to start or playing. */
struct ShotS
{
    std::shared_ptr<const Stereo> m_data;       ///< the sound
    size_t                        m_pos = 0;    ///< where it is
    float                         m_gain = 1.0f;
    bool                          m_gallery = false;   ///< it comes from where the spectators stand (Audio::setGallery())
};

/** @brief The music's player state (audio thread). */
struct MusicPlayS
{
    std::shared_ptr<const MusicBufS> m_buf;       ///< a synthesized piece
    std::shared_ptr<OggStreamS>      m_ogg;       ///< or a generated one
    size_t                           m_pos = 0;
    int                              m_piece = -1;
    float                            m_gain = 0.0f;
    float                            m_lpL = 0.0f, m_lpR = 0.0f;   ///< the soft bed's low pass
    bool ready() const { return m_buf || m_ogg; }
};

/** @brief A spoken line: mono at the engine's rate. */
using VoiceClip = std::vector<float>;

/** @brief The voice channel's states (builder thread <-> audio thread). */
enum VoiceStateE : int
{
    VOICE_IDLE = 0,     ///< nothing plays
    VOICE_HANDED = 1,   ///< a line is handed to the audio thread
    VOICE_ENDED = 2     ///< the audio thread finished it
};

/** @brief What the game asks for, shared with the audio thread. */
struct SharedS
{
    std::mutex                m_lock;
    std::vector<ShotS>        m_new;            ///< sounds to start
    std::shared_ptr<const VoiceClip> m_newVoice;   ///< a line to start
    AmbienceSceneS            m_scene;          ///< the place
    bool                      m_sceneDirty = false;
    std::atomic<float>        m_volume{ 0.8f }, m_musicVol{ 0.8f }, m_sfxVol{ 1.0f }, m_ambVol{ 1.0f }, m_voiceVol{ 1.0f };
    std::atomic<int>          m_wantPiece{ -1 };     ///< the music wanted (PieceE, StreamBase + cue, or -1)
    std::atomic<int>          m_wantBed{ -1 };       ///< the ambience bed wanted (BedBase + theme, or -1)
    std::atomic<float>        m_wantLevel{ 1.0f };   ///< its level
    std::atomic<float>        m_wantSoft{ 0.0f };    ///< 1: the soft bed's low pass
    std::atomic<float>        m_roll{ 0.0f };
    std::atomic<int>          m_rollHard{ 0 };
    std::atomic<int>          m_voiceState{ VOICE_IDLE };
    std::atomic<bool>         m_synthOnly{ false };  ///< always the synthesized music
    std::atomic<float>        m_galleryPan{ 0.0f };  ///< where the spectators stand: -1 left .. 1 right
    std::atomic<float>        m_galleryNear{ 0.0f }; ///< how near (0: nobody is there, the unseen gallery all around)
    int                       m_musicMode = 0;       ///< MusicE (game thread)
    int                       m_theme = 0;           ///< ThemeE (game thread)
};

SharedS g_shared;   ///< shared with the audio thread

/** @brief Renders the synthesized music and opens the generated pieces in the background. */
struct MusicWorkerS
{
    std::thread                                     m_thread;
    std::mutex                                      m_lock;
    std::condition_variable                         m_cv;
    bool                                            m_quit = false;
    std::vector<int>                                m_requests;   ///< pieces to render or open
    std::map<int, std::shared_ptr<const MusicBufS>> m_cache;      ///< the rendered ones (at most two kept)
    std::vector<int>                                m_recent;     ///< the pieces asked for last
    int                                             m_bed = -1;   ///< the bed asked for last (kept like a recent piece)
    std::map<int, std::shared_ptr<OggStreamS>>      m_fresh;      ///< an opened decoder per piece, for the audio thread to take
    std::map<int, std::shared_ptr<const std::vector<unsigned char>>> m_bytes;   ///< the OGG files read (the recent ones)
    std::vector<std::shared_ptr<OggStreamS>>        m_retired;    ///< decoders the audio thread is done with (closed here)
};

MusicWorkerS g_worker;   ///< the music worker

/** @brief A sound to build in the background. */
struct SfxRequestS
{
    SoundE m_sound;   ///< which
    bool   m_play;    ///< play it when built (else only keep it for later)
    float  m_gain = 1.0f;   ///< how loud (the strike's own layers, Impact.h; the others are always whole)
    bool   m_alone = false;   ///< a jingle without the applause in it (the spectators' own follows; CrowdSound.h)
};

/** @brief Builds the slow sounds (jingles, applause ...) off the game thread, keeps the ambience's events coming and feeds the voice. */
struct SfxWorkerS
{
    std::thread                                   m_thread;
    std::mutex                                    m_lock;
    std::condition_variable                       m_cv;
    bool                                          m_quit = false;
    std::deque<SfxRequestS>                       m_queue;
    std::map<int, std::shared_ptr<const Stereo>>  m_cache;   ///< the ones that are the same every time
    std::map<std::string, std::shared_ptr<const VoiceClip>> m_voices;   ///< the lines loaded so far
};

SfxWorkerS g_sfxWorker;   ///< the sound builder

/** @brief Which asset files exist (asked once each; game thread and builder thread). */
struct ExistsS
{
    std::mutex                  m_lock;
    std::map<std::string, bool> m_known;
};

ExistsS g_exists;   ///< the cache

/** @return the asset exists (relative to the assets folder) */
bool hasAsset( const std::string &rel )
{
    std::lock_guard<std::mutex> lock( g_exists.m_lock );
    const auto                  it = g_exists.m_known.find( rel );
    if ( it != g_exists.m_known.end() ) return it->second;
    const bool yes = assetExists( ( assetsDir() + "/" + rel ).c_str() );
    g_exists.m_known[rel] = yes;
    return yes;
}

/** @return the generated piece's file, relative to the assets folder */
std::string cueFile( int cue )
{
    return std::string( "music/" ) + CueNames[cue] + ".ogg";
}

/** @return the synthesized piece standing in for a landscape's theme (the heath takes the calm Lakes piece, the vineyard the waltz) */
int synthThemePiece( int theme )
{
    if ( theme == static_cast<int>( ThemeE::HEATH ) ) return static_cast<int>( PieceE::LAKES );
    if ( theme == static_cast<int>( ThemeE::VINEYARD ) ) return static_cast<int>( PieceE::ALPINE );
    return static_cast<int>( PieceE::PARKLAND ) + std::clamp( theme, 0, 5 );
}

/** @return a stream's file: a generated piece or an ambience bed */
std::string streamFile( int piece )
{
    if ( piece >= BedBase ) return std::string( "sound/amb_" ) + ThemeFiles[std::clamp( piece - BedBase, 0, 7 )] + ".ogg";
    return cueFile( piece - StreamBase );
}

/** @return the piece is kept (asked for recently, or the bed) */
bool wantedPiece( int piece )
{
    return piece == g_worker.m_bed || std::find( g_worker.m_recent.begin(), g_worker.m_recent.end(), piece ) != g_worker.m_recent.end();
}

/** @return a whole asset file's bytes, or nullptr */
std::shared_ptr<const std::vector<unsigned char>> readAsset( const std::string &rel )
{
    if ( !hasAsset( rel ) ) return nullptr;
    int            size = 0;
    unsigned char *data = LoadFileData( ( assetsDir() + "/" + rel ).c_str(), &size );
    if ( !data || size <= 0 ) return nullptr;
    auto bytes = std::make_shared<std::vector<unsigned char>>( data, data + size );
    UnloadFileData( data );
    return bytes;
}

/** @return the sound takes long to build (more than a few ms): it is built in the background */
bool heavy( SoundE s )
{
    switch ( s )
    {
    case SoundE::PERFECT:
    case SoundE::MENU_SELECT:
    case SoundE::CHEER:
    case SoundE::AWW:
    case SoundE::TOAST:
    case SoundE::APPLAUSE_S:
    case SoundE::APPLAUSE_M:
    case SoundE::APPLAUSE_L:
    case SoundE::OOH:
    case SoundE::JINGLE_PAR:
    case SoundE::JINGLE_BIRDIE:
    case SoundE::JINGLE_EAGLE:
    case SoundE::JINGLE_ACE:
    case SoundE::MOTIF_BOGEY:
    case SoundE::STING_HOLE:
    case SoundE::STING_UNLOCK:
    case SoundE::FANFARE_ROUND:
    case SoundE::PET_HAPPY:
    case SoundE::VILLAGE_BELL:
    case SoundE::FIREWORK_BURST:
    case SoundE::TUSCH:
    case SoundE::PUTT_PURE:
    case SoundE::HOLE_GLOW:
    case SoundE::SLEIGH_BELLS: return true;
    default: return false;
    }
}

/** @return the sound is built once and kept (a jingle is the same every time) */
bool kept( SoundE s )
{
    return ( s >= SoundE::JINGLE_PAR && s <= SoundE::FANFARE_ROUND ) || s == SoundE::AWW;
}

/** @brief Resamples linearly to the engine's rate (the voices come at 24 kHz). */
std::vector<float> toRate( const std::vector<float> &x, int rate )
{
    if ( rate == Rate || x.empty() ) return x;
    const double       step = static_cast<double>( rate ) / Rate;
    const size_t       n = static_cast<size_t>( static_cast<double>( x.size() ) / step );
    std::vector<float> y( n );
    for ( size_t i = 0; i < n; ++i )
    {
        const double p = static_cast<double>( i ) * step;
        const size_t k = static_cast<size_t>( p );
        const float  f = static_cast<float>( p - static_cast<double>( k ) );
        const float  a = x[std::min( k, x.size() - 1 )], b = x[std::min( k + 1, x.size() - 1 )];
        y[i] = a + ( b - a ) * f;
    }
    return y;
}

/**
 * @brief Builds an event sound: the recipe, or for the round's fanfare the generated one (assets/music/fanfare.ogg)
 *        where it exists and the music is not set to the synthesized score.
 */
Stereo buildSound( SoundE s, float strength, uint32_t seed )
{
    if ( s == SoundE::FANFARE_ROUND && !g_shared.m_synthOnly.load() )
    {
        std::vector<float> l, r;
        int                rate = 0, ch = 0;
        if ( loadOgg( cueFile( CueFanfare ), l, r, rate, ch ) )
        {
            l = toRate( l, rate ), r = toRate( r, rate );
            Stereo out;
            out.resize( std::min( l.size(), r.size() ) );
            for ( size_t i = 0; i < out.size(); ++i ) out.m_l[i] = l[i], out.m_r[i] = r[i];
            return out;
        }
    }
    return makeSound( s, strength, seed );
}

/** @brief The sound builder's loop. */
void sfxLoop();

/** @brief Opens a generated piece's decoder (worker thread). */
std::shared_ptr<OggStreamS> openStream( int piece )
{
    std::shared_ptr<const std::vector<unsigned char>> bytes;
    {
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        const auto                  it = g_worker.m_bytes.find( piece );
        if ( it != g_worker.m_bytes.end() ) bytes = it->second;
    }
    if ( !bytes )
    {
        bytes = readAsset( streamFile( piece ) );
        if ( !bytes ) return nullptr;
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        g_worker.m_bytes[piece] = bytes;
        // Keep the files of the pieces asked for recently (a decoder keeps its own file alive anyway).
        for ( auto it = g_worker.m_bytes.begin(); it != g_worker.m_bytes.end() && g_worker.m_bytes.size() > 3; )
            if ( !wantedPiece( it->first ) )
                it = g_worker.m_bytes.erase( it );
            else
                ++it;
    }
    int         err = 0;
    stb_vorbis *v = stb_vorbis_open_memory( bytes->data(), static_cast<int>( bytes->size() ), &err, nullptr );
    if ( !v ) return nullptr;
    auto s = std::make_shared<OggStreamS>();
    s->m_bytes = bytes;
    s->m_v = v;
    s->m_channels = stb_vorbis_get_info( v ).channels;
    s->m_mono.resize( 4096 );
    return s;
}

/** @brief The thread's loop. */
void workerLoop()
{
    for ( ;; )
    {
        int piece = -1;
        {
            std::unique_lock<std::mutex> lock( g_worker.m_lock );
            g_worker.m_cv.wait_for( lock, std::chrono::milliseconds( 200 ), [] { return g_worker.m_quit || !g_worker.m_requests.empty() || !g_worker.m_retired.empty(); } );
            if ( g_worker.m_quit ) return;
            g_worker.m_retired.clear();   // the decoders the audio thread is done with close here
            if ( g_worker.m_requests.empty() ) continue;
            piece = g_worker.m_requests.back();
            g_worker.m_requests.pop_back();
            if ( piece < StreamBase && g_worker.m_cache.count( piece ) ) continue;
            if ( piece >= StreamBase && g_worker.m_fresh.count( piece ) ) continue;
        }
        if ( piece >= StreamBase )
        {
            std::shared_ptr<OggStreamS> s = openStream( piece );
            std::lock_guard<std::mutex> lock( g_worker.m_lock );
            if ( s ) g_worker.m_fresh[piece] = s;
            // Spare decoders of pieces no longer wanted close.
            for ( auto it = g_worker.m_fresh.begin(); it != g_worker.m_fresh.end(); )
                if ( it->first != piece && !wantedPiece( it->first ) )
                    it = g_worker.m_fresh.erase( it );
                else
                    ++it;
            continue;
        }
        const Stereo s = renderPiece( static_cast<PieceE>( piece ), 1u );
        auto         buf = std::make_shared<MusicBufS>();
        buf->m_pcm.resize( s.size() * 2 );
        for ( size_t i = 0; i < s.size(); ++i )
        {
            buf->m_pcm[2 * i] = static_cast<int16_t>( std::lround( std::clamp( s.m_l[i], -1.0f, 1.0f ) * 32767.0f ) );
            buf->m_pcm[2 * i + 1] = static_cast<int16_t>( std::lround( std::clamp( s.m_r[i], -1.0f, 1.0f ) * 32767.0f ) );
        }
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        g_worker.m_cache[piece] = buf;
        // Keep only the pieces asked for most recently.
        for ( auto it = g_worker.m_cache.begin(); it != g_worker.m_cache.end() && g_worker.m_cache.size() > 2; )
            if ( std::find( g_worker.m_recent.begin(), g_worker.m_recent.end(), it->first ) == g_worker.m_recent.end() )
                it = g_worker.m_cache.erase( it );
            else
                ++it;
    }
}

/** @brief The synthesizer's state (audio thread only). */
struct SynthS
{
    std::vector<ShotS>                       m_shots;
    Ambience                                 m_amb{ 4711u };
    MusicPlayS                               m_cur, m_old;
    MusicPlayS                               m_bedCur, m_bedOld;   ///< the ambience bed (a loop under the synthesized layers)
    std::vector<float>                       m_ambBuf, m_musBuf;
    std::shared_ptr<const VoiceClip>         m_voice;      ///< the line being spoken
    size_t                                   m_voicePos = 0;
    float                                    m_duck = 1.0f, m_soft = 0.0f;
    float                                    m_galL = 1.0f, m_galR = 1.0f;   ///< the spectators' gains (galleryGains())
    std::vector<std::shared_ptr<OggStreamS>> m_toRetire;   ///< decoders to hand back (when the worker's lock was busy)
};

SynthS *g_synth = nullptr;   ///< audio thread only (created in init)

/** @brief Looks a finished piece up: a rendered score, or takes an opened decoder (audio thread). */
void fetchPiece( MusicPlayS &m )
{
    std::unique_lock<std::mutex> lock( g_worker.m_lock, std::try_to_lock );
    if ( !lock.owns_lock() ) return;
    if ( m.m_piece >= StreamBase )
    {
        const auto it = g_worker.m_fresh.find( m.m_piece );
        if ( it == g_worker.m_fresh.end() ) return;
        m.m_ogg = std::move( it->second );   // this decoder is the player's alone now
        g_worker.m_fresh.erase( it );
        // Ask for the next one at once: the same piece may come back while this one still fades.
        g_worker.m_requests.push_back( m.m_piece );
        g_worker.m_cv.notify_one();
        return;
    }
    const auto it = g_worker.m_cache.find( m.m_piece );
    if ( it != g_worker.m_cache.end() ) m.m_buf = it->second;
}

/** @brief A player is done: its decoder goes back to the worker to be closed (audio thread). */
void retire( SynthS &s, MusicPlayS &m )
{
    if ( m.m_ogg ) s.m_toRetire.push_back( std::move( m.m_ogg ) );
    m = MusicPlayS();
    if ( s.m_toRetire.empty() ) return;
    std::unique_lock<std::mutex> lock( g_worker.m_lock, std::try_to_lock );
    if ( !lock.owns_lock() ) return;
    for ( auto &d : s.m_toRetire ) g_worker.m_retired.push_back( std::move( d ) );
    s.m_toRetire.clear();
}

/** @brief The audio callback: fills a block of stereo samples. */
void callback( void *buffer, unsigned int frames )
{
    SynthS &s = *g_synth;
    {
        std::unique_lock<std::mutex> lock( g_shared.m_lock, std::try_to_lock );
        if ( lock.owns_lock() )
        {
            for ( ShotS &v : g_shared.m_new )
            {
                if ( s.m_shots.size() >= MaxShots ) s.m_shots.erase( s.m_shots.begin() );
                s.m_shots.push_back( std::move( v ) );
            }
            g_shared.m_new.clear();
            if ( g_shared.m_newVoice )
            {
                s.m_voice = std::move( g_shared.m_newVoice );
                s.m_voicePos = 0;
            }
            if ( g_shared.m_sceneDirty )
            {
                s.m_amb.setScene( g_shared.m_scene );
                g_shared.m_sceneDirty = false;
            }
        }
    }
    const float master = g_shared.m_volume.load(), musicVol = g_shared.m_musicVol.load(), sfxVol = g_shared.m_sfxVol.load(),
                ambVol = g_shared.m_ambVol.load(), voiceVol = g_shared.m_voiceVol.load() * MixVoice;
    s.m_amb.setRoll( g_shared.m_roll.load(), g_shared.m_rollHard.load() );
    // The music: the wanted piece fades in over the one before.
    const int want = g_shared.m_wantPiece.load();
    if ( want != s.m_cur.m_piece )
    {
        if ( s.m_old.ready() ) retire( s, s.m_old );
        if ( s.m_cur.ready() ) s.m_old = std::move( s.m_cur );
        s.m_cur = MusicPlayS();
        s.m_cur.m_piece = want;
    }
    if ( want >= 0 && !s.m_cur.ready() ) fetchPiece( s.m_cur );
    // The bed likewise, crossfading when the landscape changes.
    const int wantBed = g_shared.m_wantBed.load();
    if ( wantBed != s.m_bedCur.m_piece )
    {
        if ( s.m_bedOld.ready() ) retire( s, s.m_bedOld );
        if ( s.m_bedCur.ready() ) s.m_bedOld = std::move( s.m_bedCur );
        s.m_bedCur = MusicPlayS();
        s.m_bedCur.m_piece = wantBed;
    }
    if ( wantBed >= 0 && !s.m_bedCur.ready() ) fetchPiece( s.m_bedCur );
    const float wantLevel = g_shared.m_wantLevel.load() * musicVol, wantSoft = g_shared.m_wantSoft.load();
    const float fade = 1.0f / ( 1.6f * Rate );
    const float lpA = 1.0f - std::exp( -2.0f * 3.14159265f * SoftCutHz / Rate );
    s.m_ambBuf.assign( static_cast<size_t>( frames ) * 2, 0.0f );
    s.m_amb.process( s.m_ambBuf.data(), frames );
    // The generated pieces decode their block up front.
    if ( s.m_musBuf.size() < static_cast<size_t>( frames ) * 8 ) s.m_musBuf.resize( static_cast<size_t>( frames ) * 8 );
    MusicPlayS *players[4] = { &s.m_cur, &s.m_old, &s.m_bedCur, &s.m_bedOld };
    for ( int w = 0; w < 4; ++w )
        if ( players[w]->m_ogg ) players[w]->m_ogg->read( s.m_musBuf.data() + static_cast<size_t>( w ) * frames * 2, frames );
    const float bedFade = 1.0f / ( 2.5f * Rate );
    const bool  talking = static_cast<bool>( s.m_voice );
    const float duckTo = talking ? DuckLevel : 1.0f;
    const float duckStep = talking ? 1.0f / ( 0.12f * Rate ) : 1.0f / ( 0.6f * Rate );
    const float softStep = 1.0f / ( 1.6f * Rate );
    // The spectators' sounds come from where they stand; the gains glide (the camera turns).
    float       galL = 1.0f, galR = 1.0f;
    galleryGains( g_shared.m_galleryPan.load(), g_shared.m_galleryNear.load(), galL, galR );
    const float galStepL = ( galL - s.m_galL ) / static_cast<float>( std::max( frames, 1u ) ), galStepR = ( galR - s.m_galR ) / static_cast<float>( std::max( frames, 1u ) );
    float      *out = static_cast<float *>( buffer );
    for ( unsigned i = 0; i < frames; ++i )
    {
        float l = 0.0f, r = 0.0f;
        s.m_galL += galStepL, s.m_galR += galStepR;
        // One-shot sounds.
        for ( ShotS &v : s.m_shots )
        {
            if ( v.m_pos >= v.m_data->size() ) continue;
            l += v.m_data->m_l[v.m_pos] * v.m_gain * sfxVol * ( v.m_gallery ? s.m_galL : 1.0f );
            r += v.m_data->m_r[v.m_pos] * v.m_gain * sfxVol * ( v.m_gallery ? s.m_galR : 1.0f );
            ++v.m_pos;
        }
        // Ambience: the synthesized layers and events, the bed under them.
        l += s.m_ambBuf[2 * i] * ambVol * MixAmbience;
        r += s.m_ambBuf[2 * i + 1] * ambVol * MixAmbience;
        for ( int w = 2; w < 4; ++w )
        {
            MusicPlayS &m = *players[w];
            if ( !m.m_ogg ) continue;
            m.m_gain += std::clamp( ( w == 2 ? 1.0f : 0.0f ) - m.m_gain, -bedFade, bedFade );
            const float *p = s.m_musBuf.data() + static_cast<size_t>( w ) * frames * 2 + 2 * i;
            l += p[0] * m.m_gain * ambVol * MixBed;
            r += p[1] * m.m_gain * ambVol * MixBed;
        }
        // Music, ducked under a spoken line, darker as the soft bed.
        s.m_duck += std::clamp( duckTo - s.m_duck, -duckStep, duckStep );
        s.m_soft += std::clamp( wantSoft - s.m_soft, -softStep, softStep );
        float ml = 0.0f, mr = 0.0f;
        for ( int w = 0; w < 2; ++w )
        {
            MusicPlayS &m = w == 0 ? s.m_cur : s.m_old;
            if ( !m.ready() ) continue;
            const float target = w == 0 ? wantLevel : 0.0f;
            m.m_gain += std::clamp( target - m.m_gain, -fade, fade );
            float a, b;
            if ( m.m_ogg )
            {
                const float *p = s.m_musBuf.data() + static_cast<size_t>( w ) * frames * 2 + 2 * i;
                a = p[0], b = p[1];
            }
            else
            {
                const size_t idx = m.m_pos * 2;
                a = static_cast<float>( m.m_buf->m_pcm[idx] ) * ( 1.0f / 32768.0f );
                b = static_cast<float>( m.m_buf->m_pcm[idx + 1] ) * ( 1.0f / 32768.0f );
                if ( ++m.m_pos >= m.m_buf->frames() ) m.m_pos = 0;
            }
            m.m_lpL += ( a - m.m_lpL ) * lpA;
            m.m_lpR += ( b - m.m_lpR ) * lpA;
            ml += ( a + ( m.m_lpL - a ) * s.m_soft ) * m.m_gain;
            mr += ( b + ( m.m_lpR - b ) * s.m_soft ) * m.m_gain;
        }
        l += ml * s.m_duck * MixMusic;
        r += mr * s.m_duck * MixMusic;
        // The voice, in the middle.
        if ( s.m_voice )
        {
            const float v = ( *s.m_voice )[s.m_voicePos] * voiceVol;
            l += v, r += v;
            if ( ++s.m_voicePos >= s.m_voice->size() )
            {
                s.m_voice.reset();   // the builder's cache keeps the clip: nothing is freed here
                g_shared.m_voiceState = VOICE_ENDED;
            }
        }
        out[2 * i] = synth::softLimit( l * master );
        out[2 * i + 1] = synth::softLimit( r * master );
    }
    if ( s.m_old.ready() && s.m_old.m_gain < 0.0005f ) retire( s, s.m_old );
    if ( s.m_bedOld.ready() && s.m_bedOld.m_gain < 0.0005f ) retire( s, s.m_bedOld );
    // Finished sounds go.
    s.m_shots.erase( std::remove_if( s.m_shots.begin(), s.m_shots.end(), []( const ShotS &v ) { return v.m_pos >= v.m_data->size(); } ), s.m_shots.end() );
}

/** @brief Loads a line (kept for the next time), or nullptr when its file is missing (builder thread). */
std::shared_ptr<const VoiceClip> loadVoice( const VoiceLineS &line )
{
    const std::string file = voiceFile( line );
    const auto        it = g_sfxWorker.m_voices.find( file );
    if ( it != g_sfxWorker.m_voices.end() ) return it->second;
    std::vector<float> l, r;
    int                rate = 0, ch = 0;
    std::shared_ptr<const VoiceClip> clip;
    if ( loadOgg( file, l, r, rate, ch ) ) clip = std::make_shared<const VoiceClip>( toRate( l, rate ) );
    if ( clip && clip->empty() ) clip.reset();
    // A few hundred short lines at most (~100 KB each as floats): the oldest are dropped past 96.
    if ( g_sfxWorker.m_voices.size() >= 96 ) g_sfxWorker.m_voices.erase( g_sfxWorker.m_voices.begin() );
    g_sfxWorker.m_voices[file] = clip;
    return clip;
}

/** @brief The voice channel's turn (builder thread): the end of a line, the start of the next. */
void serviceVoice()
{
    int state = g_shared.m_voiceState.load();
    if ( state == VOICE_ENDED )
    {
        voiceFinished();
        g_shared.m_voiceState = state = VOICE_IDLE;
    }
    VoiceLineS line;
    if ( !voiceNext( state != VOICE_IDLE, line ) ) return;
    std::shared_ptr<const VoiceClip> clip = g_shared.m_voiceVol.load() > 0.0f ? loadVoice( line ) : nullptr;
    if ( !clip )
    {
        voiceFinished();   // silent: a missing file is skipped
        return;
    }
    std::lock_guard<std::mutex> lock( g_shared.m_lock );
    g_shared.m_newVoice = clip;
    g_shared.m_voiceState = VOICE_HANDED;
}

void sfxLoop()
{
    static uint32_t seed = 100u;
    preloadSamples();   // the generated short sounds, decoded once before the game asks for them
    for ( ;; )
    {
        SfxRequestS req{ SoundE::COUNT, false };
        {
            std::unique_lock<std::mutex> lock( g_sfxWorker.m_lock );
            g_sfxWorker.m_cv.wait_for( lock, std::chrono::milliseconds( 12 ), [] { return g_sfxWorker.m_quit || !g_sfxWorker.m_queue.empty(); } );
            if ( g_sfxWorker.m_quit ) return;
            if ( !g_sfxWorker.m_queue.empty() )
            {
                // A sound somebody waits for goes before one built in advance.
                auto it = std::find_if( g_sfxWorker.m_queue.begin(), g_sfxWorker.m_queue.end(), []( const SfxRequestS &r ) { return r.m_play; } );
                if ( it == g_sfxWorker.m_queue.end() ) it = g_sfxWorker.m_queue.begin();
                req = *it;
                g_sfxWorker.m_queue.erase( it );
            }
        }
        if ( g_synth ) g_synth->m_amb.service();
        serviceVoice();
        if ( req.m_sound == SoundE::COUNT ) continue;
        std::shared_ptr<const Stereo> data;
        const int                     key = static_cast<int>( req.m_sound ) + ( req.m_alone ? 1000 : 0 );
        if ( kept( req.m_sound ) )
        {
            std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
            const auto                  it = g_sfxWorker.m_cache.find( key );
            if ( it != g_sfxWorker.m_cache.end() ) data = it->second;
        }
        if ( !data )
        {
            data = std::make_shared<const Stereo>( req.m_alone ? jingleAlone( req.m_sound, seed++ ) : buildSound( req.m_sound, 1.0f, seed++ ) );
            if ( kept( req.m_sound ) )
            {
                std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
                g_sfxWorker.m_cache[key] = data;
            }
        }
        if ( req.m_play )
        {
            ShotS v;
            v.m_data = data;
            v.m_gain = soundGain( req.m_sound ) * req.m_gain;
            v.m_gallery = gallerySound( req.m_sound );
            std::lock_guard<std::mutex> lock( g_shared.m_lock );
            g_shared.m_new.push_back( std::move( v ) );
        }
    }
}

/** @brief Starts the builder thread and has the jingles built in advance. */
void startSfxWorker()
{
    g_sfxWorker.m_quit = false;
    g_sfxWorker.m_thread = std::thread( sfxLoop );
    std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
    for ( int i = 0; i < static_cast<int>( SoundE::COUNT ); ++i )
        if ( kept( static_cast<SoundE>( i ) ) ) g_sfxWorker.m_queue.push_back( { static_cast<SoundE>( i ), false } );
}

/** @brief Stops the builder thread. */
void stopSfxWorker()
{
    {
        std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
        g_sfxWorker.m_quit = true;
        g_sfxWorker.m_queue.clear();
    }
    g_sfxWorker.m_cv.notify_all();
    if ( g_sfxWorker.m_thread.joinable() ) g_sfxWorker.m_thread.join();
    g_sfxWorker.m_cache.clear();
    g_sfxWorker.m_voices.clear();
}

AudioStream g_stream = {};   ///< the stream

/** @brief Starts the voice: the list of lines (assets/voice/voices.txt; missing: silent). */
void startVoice()
{
    std::string list;
    const std::string path = assetsDir() + "/voice/voices.txt";
    if ( assetExists( path.c_str() ) )
    {
        char *text = LoadFileText( path.c_str() );
        if ( text )
        {
            list = text;
            UnloadFileText( text );
        }
    }
    voiceStart( list );
    g_shared.m_voiceState = VOICE_IDLE;
}

/** @brief Tells the worker which piece the music wants and sets its level. */
void applyMusic()
{
    const MusicE m = static_cast<MusicE>( g_shared.m_musicMode );
    const int    theme = std::clamp( g_shared.m_theme, 0, 7 );
    const bool   gen = !g_shared.m_synthOnly.load();
    int          piece = -1;
    float        level = 0.0f;
    // A generated piece where its file is there, else the synthesized score.
    auto pick = [&]( int cue, int fallback ) { return gen && hasAsset( cueFile( cue ) ) ? StreamBase + cue : fallback; };
    const int themePiece = pick( CueTheme + theme, synthThemePiece( theme ) );
    if ( m == MusicE::TITLE ) piece = pick( CueTitle, static_cast<int>( PieceE::TITLE ) ), level = 1.0f;
    else if ( m == MusicE::ROUND || m == MusicE::ROUND_SOFT )
    {
        piece = themePiece;
        level = m == MusicE::ROUND ? 0.85f : 0.28f;
    }
    else if ( m == MusicE::RESULTS )
        piece = pick( CueResults, themePiece ), level = 0.85f;
    g_shared.m_wantSoft = m == MusicE::ROUND_SOFT ? 1.0f : 0.0f;
    if ( piece >= 0 )
    {
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        g_worker.m_recent.erase( std::remove( g_worker.m_recent.begin(), g_worker.m_recent.end(), piece ), g_worker.m_recent.end() );
        g_worker.m_recent.push_back( piece );
        if ( g_worker.m_recent.size() > 2 ) g_worker.m_recent.erase( g_worker.m_recent.begin() );
        const bool have = piece >= StreamBase ? g_worker.m_fresh.count( piece ) > 0 : g_worker.m_cache.count( piece ) > 0;
        if ( !have && std::find( g_worker.m_requests.begin(), g_worker.m_requests.end(), piece ) == g_worker.m_requests.end() )
        {
            g_worker.m_requests.push_back( piece );
            g_worker.m_cv.notify_one();
        }
    }
    g_shared.m_wantLevel = level;
    g_shared.m_wantPiece = piece;
}

/** @brief Stops the music worker and drops what it kept. */
void stopMusicWorker()
{
    {
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        g_worker.m_quit = true;
    }
    g_worker.m_cv.notify_all();
    if ( g_worker.m_thread.joinable() ) g_worker.m_thread.join();
    g_worker.m_requests.clear();
    g_worker.m_cache.clear();
    g_worker.m_fresh.clear();
    g_worker.m_bytes.clear();
    g_worker.m_retired.clear();
    g_worker.m_recent.clear();
    g_worker.m_bed = -1;
    g_shared.m_wantBed = -1;
}

}   // namespace

const char *musicCueName( int cue )
{
    return cue >= 0 && cue < musicCueCount() ? CueNames[cue] : "";
}

int musicCueCount()
{
    return static_cast<int>( sizeof( CueNames ) / sizeof( CueNames[0] ) );
}

bool loadOgg( const std::string &path, std::vector<float> &left, std::vector<float> &right, int &rate, int &channels )
{
    left.clear(), right.clear();
    rate = channels = 0;
    const auto bytes = readAsset( path );
    if ( !bytes ) return false;
    int         err = 0;
    stb_vorbis *v = stb_vorbis_open_memory( bytes->data(), static_cast<int>( bytes->size() ), &err, nullptr );
    if ( !v ) return false;
    const stb_vorbis_info info = stb_vorbis_get_info( v );
    rate = static_cast<int>( info.sample_rate );
    channels = info.channels;
    const unsigned     total = stb_vorbis_stream_length_in_samples( v );
    std::vector<float> buf( 4096 * 2 );
    left.reserve( total ), right.reserve( total );
    const int ch = std::min( 2, std::max( 1, channels ) );
    for ( ;; )
    {
        const int n = stb_vorbis_get_samples_float_interleaved( v, ch, buf.data(), static_cast<int>( buf.size() ) );
        if ( n <= 0 ) break;
        for ( int i = 0; i < n; ++i )
        {
            left.push_back( buf[static_cast<size_t>( i ) * ch] );
            right.push_back( buf[static_cast<size_t>( i ) * ch + ( ch - 1 )] );
        }
    }
    stb_vorbis_close( v );
    return !left.empty();
}

bool Audio::init()
{
    InitAudioDevice();
    if ( !IsAudioDeviceReady() ) return false;
    SetAudioStreamBufferSizeDefault( 1024 );
    g_synth = new SynthS();
    g_synth->m_shots.reserve( MaxShots );
    g_synth->m_toRetire.reserve( 8 );
    g_stream = LoadAudioStream( Rate, 32, 2 );
    SetAudioStreamCallback( g_stream, callback );
    g_worker.m_quit = false;
    g_worker.m_thread = std::thread( workerLoop );
    startVoice();
    startSfxWorker();
    PlayAudioStream( g_stream );
    m_ready = true;
    return true;
}

bool Audio::initOffline()
{
    g_synth = new SynthS();
    g_synth->m_shots.reserve( MaxShots );
    g_synth->m_toRetire.reserve( 8 );
    g_worker.m_quit = false;
    g_worker.m_thread = std::thread( workerLoop );
    startVoice();
    startSfxWorker();
    m_ready = m_offline = true;
    return true;
}

void Audio::pull( float *interleaved, unsigned frames )
{
    if ( m_offline ) callback( interleaved, frames );
}

void Audio::shutdown()
{
    if ( !m_ready ) return;
    if ( !m_offline )
    {
        StopAudioStream( g_stream );
        UnloadAudioStream( g_stream );
    }
    voiceStop();
    stopMusicWorker();
    stopSfxWorker();
    if ( !m_offline ) CloseAudioDevice();
    delete g_synth;
    g_synth = nullptr;
    {
        std::lock_guard<std::mutex> lock( g_shared.m_lock );
        g_shared.m_newVoice.reset();
        g_shared.m_new.clear();
    }
    g_shared.m_voiceState = VOICE_IDLE;
    m_ready = m_offline = false;
}

void Audio::play( SoundE s, float strength )
{
    if ( !m_ready || s >= SoundE::COUNT ) return;
    static uint32_t counter = 1u;
    if ( heavy( s ) )
    {
        {
            std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
            const bool layer = s == SoundE::PUTT_PURE || s == SoundE::HOLE_GLOW;
            const bool alone = s >= SoundE::JINGLE_PAR && s <= SoundE::JINGLE_ACE && g_shared.m_galleryNear.load() > 0.0f;
            g_sfxWorker.m_queue.push_back( { s, true, layer ? strength : 1.0f, alone } );
        }
        g_sfxWorker.m_cv.notify_one();
        return;
    }
    ShotS v;
    v.m_data = std::make_shared<const Stereo>( makeSound( s, strength, counter++ ) );
    v.m_gain = soundGain( s );
    std::lock_guard<std::mutex> lock( g_shared.m_lock );
    g_shared.m_new.push_back( std::move( v ) );
}

void Audio::playImpact( ClubKindE kind, SurfaceE lie, float power, bool perfect, float body )
{
    const float k = ( 0.4f + 0.6f * power ) * body;
    play( SoundE::SWING, power );
    if ( kind == ClubKindE::PUTTER )
        play( SoundE::HIT_PUTT, k );
    else if ( lie == SurfaceE::BUNKER )
        play( SoundE::HIT_SAND, k );
    else
        play( kind == ClubKindE::WOOD ? SoundE::HIT_WOOD : kind == ClubKindE::WEDGE ? SoundE::HIT_WEDGE : SoundE::HIT_IRON, k );
    if ( perfect && kind != ClubKindE::PUTTER ) play( SoundE::PERFECT );
}

void Audio::playLanding( SurfaceE surface, float strength )
{
    SoundE s = SoundE::BOUNCE;
    switch ( surface )
    {
    case SurfaceE::BUNKER: s = SoundE::SAND; break;
    case SurfaceE::PATH: s = SoundE::BOUNCE_HARD; break;
    case SurfaceE::PUTTING_GREEN:
    case SurfaceE::FRINGE: s = SoundE::BOUNCE_GREEN; break;
    case SurfaceE::ROUGH:
    case SurfaceE::FOREST: s = SoundE::BOUNCE_ROUGH; break;
    case SurfaceE::WATER: s = SoundE::SPLASH; break;
    default: break;
    }
    play( s, strength );
}

void Audio::playScore( int strokes, int par )
{
    const int d = strokes - par;
    if ( g_shared.m_galleryNear.load() > 0.0f )   // people are there: they clap where they stand, kindly after a bogey too
        play( strokes == 1 || d <= -2 ? SoundE::APPLAUSE_L : d == -1 ? SoundE::APPLAUSE_M : SoundE::APPLAUSE_S );
    if ( strokes == 1 ) play( SoundE::JINGLE_ACE );
    else if ( d <= -2 ) play( SoundE::JINGLE_EAGLE );
    else if ( d == -1 ) play( SoundE::JINGLE_BIRDIE );
    else if ( d == 0 ) play( SoundE::JINGLE_PAR );
    else play( SoundE::MOTIF_BOGEY );
}

void Audio::playShotReaction( float distanceToPin, bool onGreen, bool putt )
{
    if ( putt )
    {
        if ( distanceToPin < 0.7f ) play( SoundE::OOH );
        return;
    }
    if ( distanceToPin < 1.5f ) play( SoundE::APPLAUSE_L );
    else if ( distanceToPin < 3.5f ) play( SoundE::APPLAUSE_M );
    else if ( onGreen && distanceToPin < ( g_shared.m_galleryNear.load() > 0.0f ? 16.0f : 8.0f ) ) play( SoundE::APPLAUSE_S );
}

void Audio::setGallery( float pan, float nearness )
{
    g_shared.m_galleryPan = std::clamp( pan, -1.0f, 1.0f );
    g_shared.m_galleryNear = std::clamp( nearness, 0.0f, 1.0f );
}

void Audio::setWeather( float rain, bool drizzle, float breeze, float rainbow )
{
    rain = std::clamp( rain, 0.0f, 1.0f ), breeze = std::clamp( breeze, 0.0f, 1.0f ), rainbow = std::clamp( rainbow, 0.0f, 1.0f );
    std::lock_guard<std::mutex> lock( g_shared.m_lock );
    AmbienceSceneS             &s = g_shared.m_scene;
    if ( std::fabs( s.m_rain - rain ) < 0.004f && s.m_drizzle == drizzle && std::fabs( s.m_breeze - breeze ) < 0.01f && std::fabs( s.m_bow - rainbow ) < 0.01f ) return;
    s.m_rain = rain, s.m_drizzle = drizzle, s.m_breeze = breeze, s.m_bow = rainbow;
    g_shared.m_sceneDirty = true;
}

void Audio::setScene( ThemeE theme, MoodE mood, float wind, float pond, float stream )
{
    {
        std::lock_guard<std::mutex> lock( g_shared.m_lock );
        g_shared.m_scene.m_theme = static_cast<int>( theme );
        g_shared.m_scene.m_mood = static_cast<int>( mood );
        g_shared.m_scene.m_wind = std::clamp( wind, 0.0f, 1.0f );
        g_shared.m_scene.m_pond = std::clamp( pond, 0.0f, 1.0f );
        g_shared.m_scene.m_stream = std::clamp( stream, 0.0f, 1.0f );
        g_shared.m_sceneDirty = true;
        g_shared.m_theme = static_cast<int>( theme );
    }
    if ( !m_ready ) return;
    // The landscape's bed where tools/make_ambience.py made one (judged a clear gain), else the synthesized layers alone.
    const int t = std::clamp( static_cast<int>( theme ), 0, 7 );
    const int bed = hasAsset( streamFile( BedBase + t ) ) ? BedBase + t : -1;
    if ( bed >= 0 )
    {
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        g_worker.m_bed = bed;
        if ( !g_worker.m_fresh.count( bed ) && std::find( g_worker.m_requests.begin(), g_worker.m_requests.end(), bed ) == g_worker.m_requests.end() )
        {
            g_worker.m_requests.push_back( bed );
            g_worker.m_cv.notify_one();
        }
    }
    g_shared.m_wantBed = bed;
    applyMusic();
}

void Audio::setAmbience( float, float wind, float water )
{
    std::lock_guard<std::mutex> lock( g_shared.m_lock );
    g_shared.m_scene.m_wind = std::clamp( wind, 0.0f, 1.0f );
    g_shared.m_scene.m_pond = std::clamp( water, 0.0f, 1.0f );
    g_shared.m_sceneDirty = true;
}

void Audio::setRoll( float speed, SurfaceE lie )
{
    g_shared.m_roll = speed;
    g_shared.m_rollHard = lie == SurfaceE::PATH ? 2 : lie == SurfaceE::PUTTING_GREEN || lie == SurfaceE::FRINGE ? 1 : 0;
}

void Audio::setMusic( MusicE m )
{
    g_shared.m_musicMode = static_cast<int>( m );
    if ( m_ready ) applyMusic();
}

void Audio::setVolume( float v )
{
    g_shared.m_volume = v;
}

void Audio::setMixer( float music, float effects, float ambience )
{
    g_shared.m_musicVol = std::clamp( music, 0.0f, 1.0f );
    g_shared.m_sfxVol = std::clamp( effects, 0.0f, 1.0f );
    g_shared.m_ambVol = std::clamp( ambience, 0.0f, 1.0f );
}

void Audio::setVoice( bool on, float volume )
{
    g_shared.m_voiceVol = on ? std::clamp( volume, 0.0f, 1.0f ) : 0.0f;
    voiceEnable( on && volume > 0.0f );
}

void Audio::setMusicSynth( bool synth )
{
    if ( g_shared.m_synthOnly.load() == synth ) return;
    g_shared.m_synthOnly = synth;
    {
        // The round's fanfare is built again from its new source.
        std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
        g_sfxWorker.m_cache.erase( static_cast<int>( SoundE::FANFARE_ROUND ) );
    }
    if ( m_ready ) applyMusic();
}

}   // namespace evergreen
