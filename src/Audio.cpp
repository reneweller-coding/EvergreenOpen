/**
 * @file Audio.cpp
 * @brief The game's sound engine: it mixes the one-shot sounds (rendered by Sfx.cpp when asked for), the ambience
 *        (Ambience.cpp, generated live) and the music (Music.cpp, rendered once in a worker thread and looped) in the
 *        audio callback, with three mixer volumes and a master volume.
 * @author Rene Weller
 */
#include "Audio.h"

#include "Ambience.h"
#include "Music.h"
#include "Sfx.h"

#include <raylib.h>

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <cstdint>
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

/** @brief A rendered piece of music as 16 bit stereo (a full loop is 15 MB, not 30). */
struct MusicBufS
{
    std::vector<int16_t> m_pcm;   ///< left, right, left ...
    size_t frames() const { return m_pcm.size() / 2; }
};

/** @brief A sound waiting to start or playing. */
struct ShotS
{
    std::shared_ptr<const Stereo> m_data;       ///< the sound
    size_t                        m_pos = 0;    ///< where it is
    float                         m_gain = 1.0f;
};

/** @brief The music's player state (audio thread). */
struct MusicPlayS
{
    std::shared_ptr<const MusicBufS> m_buf;
    size_t                           m_pos = 0;
    int                              m_piece = -1;
    float                            m_gain = 0.0f;
};

/** @brief What the game asks for, shared with the audio thread. */
struct SharedS
{
    std::mutex                m_lock;
    std::vector<ShotS>        m_new;            ///< sounds to start
    AmbienceSceneS            m_scene;          ///< the place
    bool                      m_sceneDirty = false;
    std::atomic<float>        m_volume{ 0.8f }, m_musicVol{ 0.8f }, m_sfxVol{ 1.0f }, m_ambVol{ 1.0f };
    std::atomic<int>          m_wantPiece{ -1 };     ///< the music wanted (PieceE or -1)
    std::atomic<float>        m_wantLevel{ 1.0f };   ///< its level
    std::atomic<float>        m_roll{ 0.0f };
    std::atomic<int>          m_rollHard{ 0 };
    int                       m_musicMode = 0;       ///< MusicE (game thread)
    int                       m_theme = 0;           ///< ThemeE (game thread)
};

SharedS g_shared;   ///< shared with the audio thread

/** @brief Renders the music in the background. */
struct MusicWorkerS
{
    std::thread                                  m_thread;
    std::mutex                                   m_lock;
    std::condition_variable                      m_cv;
    bool                                         m_quit = false;
    std::vector<int>                             m_requests;   ///< pieces to render
    std::map<int, std::shared_ptr<const MusicBufS>> m_cache;   ///< the finished ones (at most two kept)
    std::vector<int>                             m_recent;     ///< the pieces asked for last
};

MusicWorkerS g_worker;   ///< the music renderer

/** @brief A sound to build in the background. */
struct SfxRequestS
{
    SoundE m_sound;   ///< which
    bool   m_play;    ///< play it when built (else only keep it for later)
};

/** @brief Builds the slow sounds (jingles, applause ...) off the game thread and keeps the ambience's events coming. */
struct SfxWorkerS
{
    std::thread                                   m_thread;
    std::mutex                                    m_lock;
    std::condition_variable                       m_cv;
    bool                                          m_quit = false;
    std::deque<SfxRequestS>                       m_queue;
    std::map<int, std::shared_ptr<const Stereo>>  m_cache;   ///< the ones that are the same every time
};

SfxWorkerS g_sfxWorker;   ///< the sound builder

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
    case SoundE::FANFARE_ROUND: return true;
    default: return false;
    }
}

/** @return the sound is built once and kept (a jingle is the same every time) */
bool kept( SoundE s )
{
    return s >= SoundE::JINGLE_PAR || s == SoundE::AWW;
}

/** @brief The sound builder's loop. */
void sfxLoop();

/** @brief The thread's loop. */
void workerLoop()
{
    for ( ;; )
    {
        int piece = -1;
        {
            std::unique_lock<std::mutex> lock( g_worker.m_lock );
            g_worker.m_cv.wait( lock, [] { return g_worker.m_quit || !g_worker.m_requests.empty(); } );
            if ( g_worker.m_quit ) return;
            piece = g_worker.m_requests.back();
            g_worker.m_requests.pop_back();
            if ( g_worker.m_cache.count( piece ) ) continue;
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
    std::vector<ShotS>  m_shots;
    Ambience            m_amb{ 4711u };
    MusicPlayS          m_cur, m_old;
    std::vector<float>  m_ambBuf;
};

SynthS *g_synth = nullptr;   ///< audio thread only (created in init)

/** @brief Looks a finished piece up. */
std::shared_ptr<const MusicBufS> fetchPiece( int piece )
{
    std::unique_lock<std::mutex> lock( g_worker.m_lock, std::try_to_lock );
    if ( !lock.owns_lock() ) return nullptr;
    const auto it = g_worker.m_cache.find( piece );
    return it == g_worker.m_cache.end() ? nullptr : it->second;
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
            if ( g_shared.m_sceneDirty )
            {
                s.m_amb.setScene( g_shared.m_scene );
                g_shared.m_sceneDirty = false;
            }
        }
    }
    const float master = g_shared.m_volume.load(), musicVol = g_shared.m_musicVol.load(), sfxVol = g_shared.m_sfxVol.load(),
                ambVol = g_shared.m_ambVol.load();
    s.m_amb.setRoll( g_shared.m_roll.load(), g_shared.m_rollHard.load() );
    // The music: the wanted piece fades in over the one before.
    const int want = g_shared.m_wantPiece.load();
    if ( want != s.m_cur.m_piece )
    {
        if ( s.m_cur.m_buf ) s.m_old = s.m_cur;
        s.m_cur = MusicPlayS();
        s.m_cur.m_piece = want;
    }
    if ( want >= 0 && !s.m_cur.m_buf ) s.m_cur.m_buf = fetchPiece( want );
    const float wantLevel = g_shared.m_wantLevel.load() * musicVol;
    const float fade = 1.0f / ( 1.6f * Rate );
    s.m_ambBuf.assign( static_cast<size_t>( frames ) * 2, 0.0f );
    s.m_amb.process( s.m_ambBuf.data(), frames );
    float *out = static_cast<float *>( buffer );
    for ( unsigned i = 0; i < frames; ++i )
    {
        float l = 0.0f, r = 0.0f;
        // One-shot sounds.
        for ( ShotS &v : s.m_shots )
        {
            if ( v.m_pos >= v.m_data->size() ) continue;
            l += v.m_data->m_l[v.m_pos] * v.m_gain * sfxVol;
            r += v.m_data->m_r[v.m_pos] * v.m_gain * sfxVol;
            ++v.m_pos;
        }
        // Ambience.
        l += s.m_ambBuf[2 * i] * ambVol;
        r += s.m_ambBuf[2 * i + 1] * ambVol;
        // Music.
        for ( int w = 0; w < 2; ++w )
        {
            MusicPlayS &m = w == 0 ? s.m_cur : s.m_old;
            if ( !m.m_buf ) continue;
            const float target = w == 0 ? wantLevel : 0.0f;
            m.m_gain += std::clamp( target - m.m_gain, -fade, fade );
            const size_t idx = m.m_pos * 2;
            l += static_cast<float>( m.m_buf->m_pcm[idx] ) * ( 1.0f / 32768.0f ) * m.m_gain;
            r += static_cast<float>( m.m_buf->m_pcm[idx + 1] ) * ( 1.0f / 32768.0f ) * m.m_gain;
            if ( ++m.m_pos >= m.m_buf->frames() ) m.m_pos = 0;
        }
        out[2 * i] = synth::softLimit( l * master );
        out[2 * i + 1] = synth::softLimit( r * master );
    }
    if ( s.m_old.m_buf && s.m_old.m_gain < 0.0005f ) s.m_old = MusicPlayS();
    // Finished sounds go.
    s.m_shots.erase( std::remove_if( s.m_shots.begin(), s.m_shots.end(), []( const ShotS &v ) { return v.m_pos >= v.m_data->size(); } ), s.m_shots.end() );
}

void sfxLoop()
{
    static uint32_t seed = 100u;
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
        if ( req.m_sound == SoundE::COUNT ) continue;
        std::shared_ptr<const Stereo> data;
        if ( kept( req.m_sound ) )
        {
            std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
            const auto                  it = g_sfxWorker.m_cache.find( static_cast<int>( req.m_sound ) );
            if ( it != g_sfxWorker.m_cache.end() ) data = it->second;
        }
        if ( !data )
        {
            data = std::make_shared<const Stereo>( renderSfx( req.m_sound, 1.0f, seed++ ) );
            if ( kept( req.m_sound ) )
            {
                std::lock_guard<std::mutex> lock( g_sfxWorker.m_lock );
                g_sfxWorker.m_cache[static_cast<int>( req.m_sound )] = data;
            }
        }
        if ( req.m_play )
        {
            ShotS v;
            v.m_data = data;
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
}

AudioStream g_stream = {};   ///< the stream

/** @brief Tells the worker which piece the music wants and sets its level. */
void applyMusic()
{
    const MusicE m = static_cast<MusicE>( g_shared.m_musicMode );
    int          piece = -1;
    float        level = 0.0f;
    if ( m == MusicE::TITLE ) piece = static_cast<int>( PieceE::TITLE ), level = 1.0f;
    else if ( m == MusicE::ROUND || m == MusicE::ROUND_SOFT )
    {
        piece = static_cast<int>( PieceE::PARKLAND ) + std::clamp( g_shared.m_theme, 0, 5 );
        level = m == MusicE::ROUND ? 0.85f : 0.28f;
    }
    if ( piece >= 0 )
    {
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        g_worker.m_recent.erase( std::remove( g_worker.m_recent.begin(), g_worker.m_recent.end(), piece ), g_worker.m_recent.end() );
        g_worker.m_recent.push_back( piece );
        if ( g_worker.m_recent.size() > 2 ) g_worker.m_recent.erase( g_worker.m_recent.begin() );
        if ( !g_worker.m_cache.count( piece ) && std::find( g_worker.m_requests.begin(), g_worker.m_requests.end(), piece ) == g_worker.m_requests.end() )
        {
            g_worker.m_requests.push_back( piece );
            g_worker.m_cv.notify_one();
        }
    }
    g_shared.m_wantLevel = level;
    g_shared.m_wantPiece = piece;
}

}   // namespace

bool Audio::init()
{
    InitAudioDevice();
    if ( !IsAudioDeviceReady() ) return false;
    SetAudioStreamBufferSizeDefault( 1024 );
    g_synth = new SynthS();
    g_synth->m_shots.reserve( MaxShots );
    g_stream = LoadAudioStream( Rate, 32, 2 );
    SetAudioStreamCallback( g_stream, callback );
    g_worker.m_quit = false;
    g_worker.m_thread = std::thread( workerLoop );
    startSfxWorker();
    PlayAudioStream( g_stream );
    m_ready = true;
    return true;
}

bool Audio::initOffline()
{
    g_synth = new SynthS();
    g_synth->m_shots.reserve( MaxShots );
    g_worker.m_quit = false;
    g_worker.m_thread = std::thread( workerLoop );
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
    {
        std::lock_guard<std::mutex> lock( g_worker.m_lock );
        g_worker.m_quit = true;
    }
    g_worker.m_cv.notify_all();
    if ( g_worker.m_thread.joinable() ) g_worker.m_thread.join();
    stopSfxWorker();
    if ( !m_offline ) CloseAudioDevice();
    delete g_synth;
    g_synth = nullptr;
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
            g_sfxWorker.m_queue.push_back( { s, true } );
        }
        g_sfxWorker.m_cv.notify_one();
        return;
    }
    ShotS v;
    v.m_data = std::make_shared<const Stereo>( renderSfx( s, strength, counter++ ) );
    std::lock_guard<std::mutex> lock( g_shared.m_lock );
    g_shared.m_new.push_back( std::move( v ) );
}

void Audio::playImpact( ClubKindE kind, SurfaceE lie, float power, bool perfect )
{
    const float k = 0.4f + 0.6f * power;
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
    else if ( onGreen && distanceToPin < 8.0f ) play( SoundE::APPLAUSE_S );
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
    if ( m_ready ) applyMusic();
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

}   // namespace evergreen
