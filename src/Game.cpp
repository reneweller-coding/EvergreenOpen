/**
 * @file Game.cpp
 * @brief The game's flow, the player's controls, the drawing of a frame.
 * @author Rene Weller
 */
#include "Night.h"
#include "PhotoTasks.h"
#include "Game.h"

#include "Palette.h"
#include "Critters.h"
#include "Crowd.h"
#include "CrowdGame.h"

#include "Achievements.h"
#include "Album.h"
#include "BallLook.h"
#include "Bench.h"
#include "CharacterEditor.h"
#include "Clubs.h"
#include "CritterAlbum.h"
#include "Events.h"
#include "FaceSheet.h"
#include "FeastDecor.h"
#include "FeastHud.h"
#include "Feasts.h"
#include "Friends.h"
#include "GhostPlay.h"
#include "CrashLog.h"
#include "HudStyle.h"
#include "Lang.h"
#include "LightTest.h"
#include "Master.h"
#include "MiniEvents.h"
#include "Platform.h"
#include "PhotoFrames.h"
#include "MeshBuilder.h"
#include "Records.h"
#include "Rumble.h"
#include "Scorecard.h"
#include "Season.h"
#include "Stats.h"
#include "Stickers.h"
#include "TeamHud.h"
#include "TeamPlay.h"
#include "Steam.h"
#include "Voice.h"
#include "WaterHint.h"
#include "Weather.h"
#include "Xmas.h"

#include <rlgl.h>

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstdio>

namespace evergreen
{

namespace
{

constexpr float IntroTime = 5.0f;     ///< the flyover (s)
const Color     Gold = { 250, 206, 92, 255 };
const Color     Friendly = { 140, 214, 120, 255 };
const Color     Calm = { 236, 230, 220, 255 };

/** @return the club kind for the golfer's club head */
int headKind( int c )
{
    switch ( club( c ).m_kind )
    {
    case ClubKindE::WOOD: return 0;
    case ClubKindE::WEDGE: return 2;
    case ClubKindE::PUTTER: return 3;
    default: return 1;
    }
}

}   // namespace

Game::Game( SettingsS &settings, const LaunchS &launch )
    : m_settings( settings ), m_launch( launch ), m_pilot( 0.72f, launch.m_seed )
{
}

int Game::characterOf( int p ) const
{
    return std::clamp( m_round.m_character[std::clamp( p, 0, 3 )], 0, std::max( 0, characterCount() - 1 ) );
}

const CharacterS &Game::golfer() const
{
    if ( m_screen == ScreenE::TITLE )
    {
        if ( const CharacterS *pv = m_menuUi.previewGolfer() ) return *pv;   // the characters page, the editor
    }
    return lookOf( m_player );
}

const CharacterS &Game::lookOf( int p ) const
{
    const int q = std::clamp( p, 0, 3 );
    return m_round.m_hasLook[q] ? m_round.m_look[q] : character( characterOf( q ) );
}

unsigned Game::holeSeed() const
{
    return eventHoleSeed( m_launch.m_seed * 31u + static_cast<unsigned>( std::max( 0, m_loadedHole ) ) * 7u );
}

bool Game::computerTurn() const
{
    return m_demo || eventPilot( m_round, m_player ) != nullptr || teamPilot( m_round, m_player ) != nullptr;
}

void Game::init()
{
    m_touch.init( m_launch.m_touch );
    m_input.setTouchMode( m_touch.enabled() );
    if ( m_launch.m_language >= 0 ) m_settings.m_language = m_launch.m_language;
    setLanguage( m_settings.m_language == 1 ? LangE::EN : LangE::DE );
    if ( m_launch.m_difficulty >= 0 )
    {
        m_settings.m_difficulty = std::clamp( m_launch.m_difficulty, 0, 2 );
        m_settings.m_assists = assistsFor( m_settings.m_difficulty );
    }
    if ( m_launch.background() || !m_launch.m_page.empty() ) shareTestRun();   // GhostShare.h: a test stays out of the player's documents
    achievementsBind( &m_settings );   // before the outfits: an album reward's outfit asks the album
    stickersCheck();                   // the sticker book's moments an older save already earned (Stickers.h)
    customLoadAll( m_settings );       // the custom golfers after the built-in ones (CharacterEditor.h)
    if ( m_launch.m_character >= 0 ) m_settings.m_playerChar[0] = m_launch.m_character;
    if ( m_launch.m_characterId.rfind( "custom", 0 ) == 0 )
    {
        // --character customN: that custom golfer; a free slot gets a random one for this run (test runs never save).
        const int slot = std::clamp( std::atoi( m_launch.m_characterId.c_str() + 6 ), 0, CustomSlots - 1 );
        while ( customCount( m_settings ) <= slot )
            m_settings.m_custom[customCount( m_settings )] = customToText( randomCustom( 101u + static_cast<unsigned>( customCount( m_settings ) ) * 7u ) );
        customLoadAll( m_settings );
        m_settings.m_playerChar[0] = builtinCharacterCount() + slot;
    }
    if ( m_launch.m_players > 0 ) m_settings.m_players = m_launch.m_players;
    for ( int &c : m_settings.m_playerChar ) c = std::clamp( c, 0, std::max( 0, characterCount() - 1 ) );
    m_settings.m_teamPartner = std::clamp( m_settings.m_teamPartner, 0, std::max( 0, characterCount() - 1 ) );
    m_settings.m_character = m_settings.m_playerChar[0];
    friendStart( m_settings );   // the companions' friendship: what was played before counts, once (Friends.h)
    for ( int c = 0; c < characterCount(); ++c )   // the outfits (settings "outfit:<id>", --outfit N for this run)
    {
        const auto it = m_settings.m_outfits.find( character( c ).m_id );
        setCharacterOutfit( c, m_launch.m_outfit >= 0 ? m_launch.m_outfit : it != m_settings.m_outfits.end() ? it->second : 0 );
    }
    if ( !m_launch.m_demo && !m_launch.m_sim && m_launch.m_page.empty() && !m_launch.background() && steamInit() ) steamCatchUp( m_settings );   // Steam.h: only real runs
    setVision( static_cast<VisionE>( m_settings.m_colorBlind ) );
    const bool title = m_launch.m_page.empty() && !m_launch.m_demo && !m_launch.m_play;
    if ( !m_launch.m_demo && !m_launch.m_play )
    {
        // The clubhouse's meshes on a worker (no GL there) while the renderer and the golfers load; its photos too.
        feastsBegin( m_settings, m_launch );   // Feasts.h, Xmas.h: their things are made along with the clubhouse
        m_clubhouse.startBuild();
        m_clubhouse.refreshPhotos();
    }
    if ( title )
    {
        // The title shows the first hole behind the menu: its ground is worked out on a worker thread meanwhile (pure
        // CPU; loadHole() waits for it and keeps it).
        m_round = gameMode( m_settings.m_mode ).m_setup( m_settings.m_course );
        const CourseSpecS &c = course( m_round.m_course );
        if ( !c.m_holes.empty() )
        {
            const int idx = m_round.m_holes.empty() ? 0 : m_round.m_holes[std::min( m_round.m_current, static_cast<int>( m_round.m_holes.size() ) - 1 )];
            m_groundHole = idx;
            m_groundCourse = m_round.m_course;
            m_groundJob = std::async( std::launch::async, [this, spec = eventHoleSpec( c.m_holes[idx] )]() { m_terrain.build( spec ); } );
        }
    }
    m_renderer.init();
    m_renderer.setQuality( m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics );
    applyFrameRate();
    logLine( "%s, profile %s, graphics %d%s, %dx%d", glRendererName(), renderProfile().m_name, m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics,
             m_settings.m_graphicsAuto ? " (automatic)" : "", GetRenderWidth(), GetRenderHeight() );
    benchStartup( "renderer" );
    m_ui.init();
    m_show.init( m_launch.m_show, m_launch.m_cam );
    if ( !m_launch.m_film.empty() && !m_film.open( m_launch.m_film ) ) logLine( "no film: %s cannot be written", m_launch.m_film.c_str() );
    if ( !m_launch.m_mute && ( m_film.active() ? m_audio.initOffline() : m_audio.init() ) )
    {
        m_audio.setVolume( m_settings.m_volume );
        m_audio.setMixer( m_settings.m_music ? m_settings.m_musicVolume : 0.0f, m_settings.m_effectsVolume, m_settings.m_ambienceVolume );
        m_audio.setVoice( m_settings.m_voices, m_settings.m_voiceVolume );
        m_audio.setMusicSynth( m_settings.m_musicSynth );
    }
    m_golfer.load( assetsDir() );
    benchStartup( "golfer" );
    critterSetCloseup( m_launch.m_critterCloseup, m_launch.m_closeAngle );
    m_decor = makeDecorLayers();
    m_ballMesh = GenMeshSphere( BallRadius, 10, 14 );
    ballLooksInit();   // the ball's colours and patterns (BallLook.h)
    {
        MeshBuilder mb;
        for ( int k = 0; k < 16; ++k )
        {
            const float a0 = 2.0f * Pi * k / 16, a1 = 2.0f * Pi * ( k + 1 ) / 16;
            auto        v = [&]( float a, float r )
            {
                const Vector3 p = { std::cos( a ) * r, 0.0f, std::sin( a ) * r };
                mb.vertex( p, { 0, 1, 0 }, WHITE, { 0.5f + p.x * 0.5f, 0.5f + p.z * 0.5f } );
            };
            v( 0, 0 ), v( a1, 1 ), v( a0, 1 );
        }
        m_discMesh = mb.build();
    }
    m_demo = m_launch.m_demo;
    if ( !m_launch.m_page.empty() )
    {
        preparePage();
        if ( std::getenv( "EVERGREEN_BEST" ) && ( m_screen == ScreenE::SCORECARD || m_screen == ScreenE::HOLE_DONE ) )   // a card with all it can hold
            toastShow( L( "Neue Bestrunde", "New best round" ), L( "Schöner als je zuvor auf diesem Platz.", "Lovelier than ever on this course." ), { 246, 186, 72, 255 }, true );
    }
    else if ( m_demo || m_launch.m_play )
    {
        if ( !m_cosy.startFromEnv( *this ) )   // EVERGREEN_EVENT=minigolf|walk (Cosy.h)
        {
            eventRequestFromEnv( m_settings, m_launch.m_course );   // EVERGREEN_EVENT=tournament|match|range ... (test runs)
            startRound();
        }
    }
    else
    {
        // The title shows the first hole behind the menu (m_round was set up above, with its ground on the way).
        loadHole();
        m_screen = ScreenE::TITLE;
        m_menuUi.open( PageE::TITLE );
        m_audio.setMusic( m_settings.m_music ? MusicE::TITLE : MusicE::NONE );
        voiceWelcome();
        if ( logLastCrashed() )
            toastShow( L( "Beim letzten Mal abgestürzt", "It crashed last time" ), L( "Wo das Protokoll liegt: Optionen, Über das Spiel.", "Where the log is: Options, About the game." ), { 246, 186, 72, 255 } );
    }
}

void Game::shutdown()
{
    steamShutdown();
    rumbleStop();
    m_best.shutdown();
    m_cosy.shutdown( *this );   // the garden's meshes
    eventShutdown();   // the tournament field's worker ends before anything it reads goes away
    if ( m_launch.m_bench && !m_frameTimes.empty() )
    {
        std::sort( m_frameTimes.begin(), m_frameTimes.end() );
        static const char *const quality[3] = { "low", "medium", "high" };
        std::printf( "bench %s: frames %d, median %.2f ms, 95%% %.2f ms\n",
                     quality[std::clamp( m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics, 0, 2 )], static_cast<int>( m_frameTimes.size() ),
                     m_frameTimes[m_frameTimes.size() / 2] * 1000.0f, m_frameTimes[m_frameTimes.size() * 95 / 100] * 1000.0f );
        benchReport( stdout );
    }
    for ( auto &d : m_decor ) d->unloadHole();
    m_decor.clear();
    m_scenery.unload();
    if ( m_minimap.id > 0 ) UnloadTexture( m_minimap );
    m_clubhouse.unload();
    UnloadMesh( m_ballMesh );
    ballLooksRelease();
    UnloadMesh( m_discMesh );
    m_golfer.unload();
    m_audio.shutdown();
    m_ui.shutdown();
    m_show.shutdown();
    m_renderer.shutdown();
}

void Game::say( const std::string &text, const std::string &sub, Color c )
{
    if ( m_cosyShot ) return;   // the walk counts nothing
    m_banner = text;
    m_subBanner = sub;
    m_bannerColor = c;
    m_bannerAge = 0.0f;
    m_show.say( text, sub, c );
}

void Game::startRound()
{
    int mode = m_settings.m_mode;
    if ( !m_launch.m_holes.empty() )   // --holes 3|9|9b|18
    {
        const std::string &hs = m_launch.m_holes;
        const int          found = gameModeIndex( hs == "3" ? "quick" : hs == "9" ? "front9" : hs == "9b" ? "back9" : "full18" );
        if ( found >= 0 ) mode = found;
    }
    if ( m_tutorialRun ) mode = gameModeIndex( "quick" ) >= 0 ? gameModeIndex( "quick" ) : mode;
    const int courseIdx = m_launch.m_course >= 0 ? m_launch.m_course : m_settings.m_course;
    m_round = gameMode( mode ).m_setup( courseIdx );
    if ( m_launch.m_hole > 1 )
    {
        const int skip = std::min( m_launch.m_hole - 1, static_cast<int>( m_round.m_holes.size() ) - 1 );
        m_round.m_holes.erase( m_round.m_holes.begin(), m_round.m_holes.begin() + skip );
    }
    m_round.m_players = m_tutorialRun ? 1 : std::clamp( m_demo ? std::max( 1, m_launch.m_players ) : m_settings.m_players, 1, 4 );
    for ( int p = 0; p < 4; ++p )
        m_round.m_character[p] = std::clamp( m_settings.m_playerChar[p], 0, std::max( 0, characterCount() - 1 ) );
    if ( ghostChallengeOn() ) m_round.m_players = 1;   // against a friend's ghost (GhostPlay.h)
    m_round.m_practice = m_settings.m_practice || m_tutorialRun;
    m_round.begin( m_settings.m_assists.m_mulligans );
    joysRoundStart( m_launch.background() ? m_launch.m_seed : static_cast<unsigned>( GetTime() * 1000.0 ) );   // the little surprises' dice (MiniEvents.h)
    for ( int p = 1; p < m_round.m_players; ++p )   // hot seat: a player's own outfit (two Miras wear different ones)
    {
        const int c = m_round.m_character[p], o = playerOutfit( m_round.m_character, m_settings.m_playerOutfit, p );
        m_round.m_hasLook[p] = o != characterOutfit( c );
        if ( m_round.m_hasLook[p] ) m_round.m_look[p] = dressed( character( c ), o );
    }
    const bool event = eventSetupRound( m_round, m_settings );   // a tournament, a match, a drill
    crowdRoundStart();
    if ( event ) m_loadedHole = -1;
    teamRoundStart( m_round, m_settings, !event && !m_tutorialRun && !ghostChallengeOn(), m_demo, m_launch.m_seed );   // together (TeamPlay.h), but not against a friend's ghost
    m_team = TeamStageS{};
    ghostRoundStart( m_round, m_settings, !m_demo && m_launch.m_screenshot.empty() && !m_tutorialRun && !teamRound().active(), m_demo );
    m_best.roundStart( m_settings.m_bestShots && !m_tutorialRun );   // the best shots (HighlightShow.h)
    for ( int &n : m_powerLeft ) n = 3;
    m_powerShots = 3;
    m_swing = SwingStageS{};
    m_player = 0;
    m_note.clear();
    m_tutorialPending = !m_demo && !m_settings.m_tutorialSeen && m_launch.m_screenshot.empty() && !m_launch.m_play;
    if ( m_tutorialRun ) m_tutorialPending = true;
    m_audio.setMusic( MusicE::ROUND_SOFT );
    m_menuUi.close();
    m_screen = ScreenE::INTRO;
    loadHole();
}

bool Game::nightWished() const
{
    return ( m_settings.m_teeMood == TeeMoodNight && !eventDaily() ) || std::getenv( "EVERGREEN_NIGHT" ) != nullptr;
}

MoodE Game::moodFor( const CourseSpecS &c ) const
{
    const char *moodEnv = std::getenv( "EVERGREEN_MOOD" );
    if ( moodEnv ) return static_cast<MoodE>( std::clamp( std::atoi( moodEnv ), 0, 3 ) );
    if ( const int day = eventMood(); day >= 0 ) return static_cast<MoodE>( std::clamp( day, 0, 3 ) );   // the daily round's
    if ( const int feast = feastMoodWish( m_screen == ScreenE::TITLE && !m_cosy.active(), m_settings.m_teeMood ); feast >= 0 ) return static_cast<MoodE>( std::clamp( feast, 0, 3 ) );   // Feasts.h
    if ( m_settings.m_teeMood >= 0 ) return static_cast<MoodE>( std::clamp( m_settings.m_teeMood, 0, 3 ) );
    if ( m_screen == ScreenE::TITLE )
    {
        // The clubhouse looks out at the light of the last round played (Clubhouse.h).
        int last = -1;
        clubhouseRecall( m_settings, nullptr, &last );
        if ( last >= 0 ) return static_cast<MoodE>( last );
    }
    return c.m_mood;
}

bool Game::recording() const
{
    return keeping() && !teamRound().active();   // a team's score is nobody's own
}

bool Game::keeping() const
{
    return !m_demo && m_launch.m_screenshot.empty() && !m_round.m_practice && !m_tutorialRun;
}

void Game::beginHolePlayers()
{
    const int n = std::clamp( m_round.m_players, 1, 4 );
    for ( int p = 0; p < n; ++p )
    {
        m_plays[p] = m_play;
        m_plays[p].setStrokeLimit( m_settings.m_assists.m_strokeLimit ? 0 : 60 );
    }
    m_player = teamRound().active() ? teamHoleStart( teamRound(), m_round.m_current ) : m_round.m_honour[0];
    m_play = m_plays[m_player];
    m_powerShots = m_powerLeft[m_player];
    m_note.clear();
}

void Game::selectPlayer( int p )
{
    if ( p == m_player ) return;
    m_plays[m_player] = m_play;
    m_powerLeft[m_player] = m_powerShots;
    const float t = m_play.windTime();
    m_player = p;
    m_play = m_plays[p];
    m_play.setWindTime( t );
    m_powerShots = m_powerLeft[p];
}

void Game::loadHole()
{
    const CourseSpecS &c = course( m_round.m_course );
    if ( c.m_holes.empty() ) return;
    feastFinaleStop();
    {
        // The feasts and Christmas time (Feasts.h) come or go: decorate again. In the daily round nothing of them stands on
        // the ground. Asked first, because they say what "as the course" means.
        const bool feasts = feastsBegin( m_settings, m_launch ), ground = setFeastGround( !eventDaily() );
        if ( feasts || ( ground && ( xmasActive() || !( feastsNow() == FeastStateS{} ) ) ) ) m_loadedHole = -1;
    }
    // EVERGREEN_MOOD=0..3 overrides the course's mood (to look at the light of every mood).
    const MoodE mood = moodFor( c );
    const int idx = m_round.m_holes.empty() ? 0 : m_round.m_holes[std::min( m_round.m_current, static_cast<int>( m_round.m_holes.size() ) - 1 )];
    // The season (Season.h): the wish (--season, the setup's row) or the course's own look.
    const ThemeE  theme = resolveLook( c.m_look ).m_theme;
    // A feast only fills in where nothing is fixed: the daily round keeps its date's season (the same everywhere).
    int seasonWish = m_launch.m_season >= 0 ? m_launch.m_season : feastSeasonWish( eventSeason( m_settings.m_season ) );
    if ( seasonWish < 0 && m_screen == ScreenE::TITLE ) clubhouseRecall( m_settings, &seasonWish, nullptr );   // the last round's season
    const SeasonE season = resolveSeason( seasonWish, theme );
    if ( season != activeSeason() ) m_loadedHole = -1;   // another season: build the hole again
    if ( crowdHole( m_round, m_settings, idx, m_screen == ScreenE::TITLE || m_tutorialRun || m_cosy.active() ) ) m_loadedHole = -1;   // spectators come or go (Crowd.h)
    if ( idx != m_loadedHole || m_round.m_course != m_loadedCourse )
    {
        // Too slow for the level nobody chose: a lower one from here on, where the woods are built anew anyway.
        if ( const int down = m_watch.verdict(); down > 0 && m_settings.m_graphicsAuto && m_launch.m_graphics < 0 && m_settings.m_graphics > 0 )
        {
            m_settings.m_graphics = std::max( 0, m_settings.m_graphics - down );
            m_renderer.setQuality( m_settings.m_graphics );
            logLine( "too slow: graphics %d", m_settings.m_graphics );
            toastShow( L( "Grafik angepasst", "Graphics adjusted" ), L( "Damit es flüssig läuft. Ändern: Optionen, Anzeige.", "So that it runs smoothly. To change it: Options, Display." ), { 120, 176, 214, 255 } );
        }
        logLine( "hole %s %d, season %d, screen %d", c.m_id.c_str(), idx + 1, static_cast<int>( season ), static_cast<int>( m_screen ) );
        for ( auto &d : m_decor ) d->unloadHole();
        if ( m_groundJob.valid() ) m_groundJob.get();   // the title hole's ground from init()'s worker
        if ( m_groundHole != idx || m_groundCourse != m_round.m_course ) m_terrain.build( eventHoleSpec( c.m_holes[idx] ) );
        m_groundHole = m_groundCourse = -1;
        std::vector<ObstacleS> ground = feastGroundObstacles( m_terrain, season );   // snowmen, presents ...: the ball bounces off (Obstacles.h)
        crowdGround( m_terrain, idx, ground );                                       // ... and softly off the spectators' rope
        m_terrain.setObstacles( masterObstacles( m_terrain, std::move( ground ) ) );
        benchStartup( "terrain" );
        m_scenery.setMood( mood );
        m_scenery.setLook( resolveLook( c.m_look ) );   // EVERGREEN_THEME=0..5 overrides the landscape
        m_scenery.setSeason( season, idx, static_cast<int>( c.m_holes.size() ) );
        m_scenery.build( m_terrain, m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics );
        if ( m_minimap.id > 0 ) UnloadTexture( m_minimap );
        benchStartup( "scenery" );
        m_minimap = makeMinimap( m_terrain );
        for ( auto &d : m_decor ) d->loadHole( m_terrain );
        benchStartup( "decor" );
        m_loadedHole = idx;
        m_loadedCourse = m_round.m_course;
    }
    // The round's weather and the hour of this hole (Weather.h): before the light and the wind are made.
    weatherSetSeason( season, nativeSeason( theme ) );
    // The night (Night.h); never in the daily round, whose light is the day's own on every device.
    weatherSetNight( nightWished() );
    // The clubhouse at the end of an evening round's day: the twilight, the lit windows (the last holes' light).
    const int clock = m_screen == ScreenE::TITLE && mood == MoodE::EVENING ? 15 : idx;
    m_round.m_weather = weatherForHole( m_round.m_weather, m_launch.m_weather >= 0 ? m_launch.m_weather : eventWeather( m_settings.m_weather ), m_scenery.look().m_theme, mood, clock,
                                        m_launch.background() ? m_launch.m_seed : 0u );
    m_scenery.setLawnSnow( m_screen == ScreenE::TITLE );   // the clubhouse looks out on a snowed-in course
    if ( m_screen == ScreenE::TITLE && !m_cosy.active() && feastActive( FeastE::NEW_YEAR ) ) weatherRaiseDusk( 1.0f, 0.75f );   // a darker sky behind the terrace's rockets
    if ( m_screen != ScreenE::TITLE ) lanternDusk( mood );
    if ( m_screen == ScreenE::TITLE ) m_clubhouse.place( m_terrain, static_cast<int>( season ), mood == MoodE::EVENING );
    else
    {
        m_clubhouse.hide();
        if ( keeping() ) clubhouseRemember( m_settings, static_cast<int>( season ), static_cast<int>( mood ) );
    }
    m_light = lightFor( mood, m_scenery.look() );
    m_play.start( m_terrain, eventHoleSeed( m_launch.m_seed * 31u + static_cast<unsigned>( idx ) * 7u ), eventWindScale( difficultyFor( m_settings.m_difficulty ).m_wind ) );
    m_scenery.setWind( m_play.wind().mean() );
    m_audio.setScene( c.m_look.m_theme, mood, clampf( Vector3Length( m_play.wind().mean() ) / 7.0f, 0.15f, 1.0f ),
                      m_terrain.hole().m_ponds.empty() && m_terrain.hole().m_bands.empty() ? 0.0f : 0.35f, m_terrain.hole().m_streams.empty() ? 0.0f : 0.45f );
    if ( m_launch.m_start == "approach" )
    {
        const float len = m_terrain.centreLine().empty() ? 0.0f : m_terrain.centreLine().back().m_along;
        // Not on a step no ball stays on (the bank before a high tee, Goldbuche 16): on to the flat behind it.
        float along = std::max( 0.0f, len - 115.0f );
        for ( int k = 0; k < 20; ++k, along += 1.0f )
        {
            const Vector2 a = m_terrain.centreAt( std::max( 0.0f, along - 0.5f ) ), b = m_terrain.centreAt( along + 0.5f );
            if ( std::fabs( m_terrain.heightAt( b.x, b.y ) - m_terrain.heightAt( a.x, a.y ) ) < 0.6f * std::max( 0.1f, Vector2Distance( a, b ) ) ) break;
        }
        m_play.placeBall( m_terrain.centreAt( along ) );
    }
    else if ( m_launch.m_start == "rough" || m_launch.m_start == "edge" )
    {
        // To look at the grass: beside the fairway 100 m before the green, well in the rough or just over the edge.
        const float along =
            std::max( 0.0f, m_terrain.centreLine().empty() ? 0.0f : m_terrain.centreLine().back().m_along - 100.0f );
        const Vector2 mid = m_terrain.centreAt( along ),
                      d = Vector2Normalize( m_terrain.centreAt( along + 4.0f ) - mid ), side = { d.y, -d.x };
        const bool    deep = m_launch.m_start == "rough";
        for ( float w = 0.0f; w < 70.0f; w += 0.25f )
        {
            const Vector2  p = mid + side * w;
            const SurfaceE s = m_terrain.surfaceAt( p.x, p.y );
            if ( s != ( deep ? SurfaceE::ROUGH : SurfaceE::SEMIROUGH ) ) continue;
            m_play.placeBall( p + side * ( deep ? 2.5f : 0.6f ) );
            break;
        }
    }
    else if ( m_launch.m_start == "green" )
    {
        const Vector3 pin = m_terrain.pin(), tee = m_terrain.tee();
        const Vector2 back = Vector2Normalize( { tee.x - pin.x, tee.z - pin.z } );
        for ( float d : { 7.0f, 5.0f, 3.5f } )
        {
            const Vector2 p = Vector2{ pin.x, pin.z } + back * d;
            if ( m_terrain.surfaceAt( p.x, p.y ) == SurfaceE::PUTTING_GREEN )
            {
                m_play.placeBall( p );
                break;
            }
        }
    }
    eventHoleStart( m_play, holeSeed(), difficultyFor( m_settings.m_difficulty ).m_wind );   // a drill's first ball
    beginHolePlayers();
    if ( m_screen != ScreenE::TITLE && !m_demo ) m_note = masterHint( m_terrain, c.m_id, m_settings );   // a master hole's choice, the first time
    ghostHoleStart( idx, c.m_holes[idx].m_par );
    m_slopePoints.clear();   // another green
    m_holeLoaded = true;
    {
        const auto rec = m_settings.m_best.find( "drive:" + c.m_id );
        m_show.holeStart( m_terrain, rec == m_settings.m_best.end() ? 0.0f : rec->second / 10.0f );
    }
    DecorEventS e{ DecorEventE::HOLE_START, m_terrain.tee() };
    for ( auto &d : m_decor ) d->onEvent( e );
    if ( m_screen != ScreenE::TITLE ) voiceHole( idx + 1, c.m_holes[idx].m_par );
    m_screenTime = 0.0f;
    if ( m_launch.m_noIntro || !m_settings.m_flyover || m_screen == ScreenE::TITLE || ( !m_launch.m_start.empty() && m_launch.m_start != "tee" ) )
    {
        beginShot();
        m_camera.snap();
    }
    else
    {
        m_screen = ScreenE::INTRO;
        m_audio.setMusic( MusicE::ROUND_SOFT );
        m_audio.play( SoundE::STING_HOLE );
        // The name plate shows during the flyover (GameHud's "intro" element).
    }
}

float Game::targetDistance() const
{
    return m_play.distanceToPin();
}

void Game::beginShot()
{
    std::string giver;
    if ( m_screen != ScreenE::TITLE && m_round.m_players == 2 && m_settings.m_assists.m_gimmies && eventConcedes( m_round, m_player, m_play, m_plays[1 - m_player], &giver ) )
    {
        m_play.giveGimmie();
        shotEnded( OutcomeE::HOLED );
        say( L( "Geschenkt!", "Conceded!" ), TextFormat( L( "%s schenkt dir den Putt.", "%s gives you the putt." ), giver.c_str() ), Friendly );
        return;
    }
    if ( m_settings.m_assists.m_gimmies && !m_demo && m_screen != ScreenE::TITLE && m_play.gimmeAvailable( 0.5f ) )
    {
        m_play.giveGimmie();
        if ( !teamRound().active() ) achievementUnlock( "gimme" );
        shotEnded( OutcomeE::HOLED );
        return;
    }
    const AssistsS  &as = m_settings.m_assists;
    const SurfaceE   lie = m_play.lie();
    const bool       tee = m_play.onTee();
    const Vector3    ball = m_play.ballPos(), pin = drillAimPoint( m_terrain.pin() );   // a target game aims at its object (Training.h)
    const float      d = drillHasTarget() ? Vector2Distance( { ball.x, ball.z }, { pin.x, pin.z } ) : m_play.distanceToPin();
    const float      toPin = std::atan2( pin.x - ball.x, pin.z - ball.z );
    const CharacterS &g = golfer();
    m_outcome = OutcomeE::NONE;
    m_react = 0.0f;
    m_follow = 0.0f;
    m_pose.m_phase = 0.0f;
    m_pose.m_top = 1.0f;
    m_pose.m_react = 0.0f;
    m_trail.clear();
    m_look = false;
    m_idle = 0.0f;
    m_spinBudget = 1.0f;
    m_landingCam = false;

    m_setup.m_type = as.m_autoShotType ? suggestType( d, lie ) : ( lie == SurfaceE::PUTTING_GREEN ? ShotTypeE::PUTT : ShotTypeE::NORMAL );
    m_setup.m_impact = { 0, 0 };
    m_setup.m_powerShot = false;
    m_setup.m_favourite = FavouriteE::NONE, m_setup.m_side = 0, m_setup.m_lead = 0.0f;
    m_swing.m_planned = false;
    m_setup.m_puttRange = puttRangeFor( d );
    m_shotWindTime = m_play.windTime();
    const Vector3 wind = m_play.wind().shown( m_shotWindTime ) * m_play.windScale();
    const float   tail = wind.x * std::sin( toPin ) + wind.z * std::cos( toPin );
    if ( m_setup.m_type == ShotTypeE::PUTT )
        m_setup.m_club = putterIndex();
    else if ( m_setup.m_type == ShotTypeE::CHIP )
        m_setup.m_club = d > 24.0f ? putterIndex() - 4 : putterIndex() - 2;
    else if ( as.m_autoClub || !clubAllowed( m_setup.m_club, lie, tee ) || m_setup.m_club == putterIndex() )
        m_setup.m_club = suggestClub( d, lie, tee, g, tail );
    m_setup.m_aim = toPin;
    Autopilot *ap = m_demo ? &m_pilot : eventPilot( m_round, m_player );
    if ( !ap ) ap = teamPilot( m_round, m_player );   // the computer partner
    if ( as.m_autoAim && !ap && m_screen != ScreenE::TITLE && !drillHasTarget() )
    {
        // The auto aim: the line, the club and the shot an error-free computer golfer would play with this character.
        Autopilot       helper( 1.0f, 1u );
        const ShotPlanS p = helper.plan( m_play, g );
        m_setup.m_aim = p.m_setup.m_aim;
        if ( as.m_autoClub || m_setup.m_type == ShotTypeE::PUTT ) m_setup.m_club = p.m_setup.m_club;
        if ( as.m_autoShotType ) m_setup.m_type = p.m_setup.m_type;
        m_setup.m_puttRange = p.m_setup.m_puttRange;
        favouritePlanned( p.m_rest );
    }
    if ( ap )
    {
        m_plan = ap->plan( m_play, g );
        m_setup = m_plan.m_setup;
        if ( drillHasTarget() )   // a target game: the computer plays at the object with the club for its distance
            m_setup.m_aim = toPin, m_setup.m_type = ShotTypeE::NORMAL, m_setup.m_club = suggestClub( d, lie, tee, g, tail ), m_setup.m_powerShot = false, m_setup.m_favourite = FavouriteE::NONE, m_setup.m_lead = 0.0f;
    }
    else if ( m_launch.m_aimOffset != 0.0f )
        m_setup.m_aim += m_launch.m_aimOffset * DegToRad;   // --aim-offset: the pin is out of the picture
    clubChanged();
    if ( !ap && as.m_autoAim && m_puttAim.m_valid && m_launch.m_aimOffset == 0.0f ) m_setup.m_aim = m_puttAim.m_aim;   // read as the aim point shows it
    if ( ap ) m_aiSwing = ap->swing( m_plan, m_meter.window() );
    if ( ap && drillHasTarget() ) m_aiSwing.m_power = std::min( m_pinPower.m_power, 1.0f );   // ... at the power its mark says
    placeGolfer();
    teamShotBegins();
    m_screen = ScreenE::AIM;
    m_screenTime = 0.0f;
    if ( m_round.m_players > 1 && !m_demo && !( m_round.m_computer[m_player] && m_play.lie() == SurfaceE::PUTTING_GREEN && eventCanConcede( m_round, m_player, m_play ) ) )
        say( TextFormat( m_play.onTee() && !teamRound().active() ? L( "%s hat die Ehre", "%s has the honour" ) : L( "%s ist dran", "%s to play" ), golfer().m_name.c_str() ), "",
             golfer().m_shirt );
    if ( m_tutorialPending && m_play.onTee() )
    {
        m_tutorialPending = false;
        openMenuOver( PageE::TUTORIAL );
    }
}

void Game::clubChanged()
{
    const CharacterS &g = golfer();
    const SurfaceE    lie = m_play.lie();
    if ( m_setup.m_club == putterIndex() ) m_setup.m_type = ShotTypeE::PUTT;
    else if ( m_setup.m_type == ShotTypeE::PUTT ) m_setup.m_type = ShotTypeE::NORMAL;
    if ( m_setup.m_type == ShotTypeE::PUTT ) m_setup.m_powerShot = false;
    favouriteCheck();
    const DifficultyS diff = difficultyFor( m_settings.m_difficulty );
    const float window = meterWindow( m_setup, g, lie, diff );
    updatePinPower();
    // A putt up a slope needs more than its metres: the meter's range grows until the pin sits well inside of it.
    if ( m_setup.m_type == ShotTypeE::PUTT && !computerTurn() )
        for ( int k = 0; k < 6 && m_pinPower.m_power > 0.86f && m_setup.m_puttRange < 44.0f; ++k )
        {
            m_setup.m_puttRange = puttRangeFor( m_setup.m_puttRange + 0.1f );
            updatePinPower();
        }
    if ( favouriteAim(); m_setup.m_lead != 0.0f && !computerTurn() ) updatePinPower();   // along its own start line
    const float rec = m_settings.m_assists.m_powerMark && m_pinPower.m_reach ? m_pinPower.m_power : -1.0f;
    m_meter.arm( window, diff.m_meterTime, m_settings.m_assists.m_twoClick && !m_demo, rec );
    updatePuttAim();
    m_previewDirty = true;
}

void Game::updatePuttAim()
{
    // Worked out once a setup (the ball, the putt's range, the mark), never every frame: a few rolls on the green.
    m_puttAim = PuttAimS{};
    if ( m_setup.m_type != ShotTypeE::PUTT || !m_settings.m_assists.m_puttAim || computerTurn() || m_demo || !m_pinPower.m_reach ) return;
    m_puttAim = puttAimPoint( m_play.world(), m_play.ballPos(), m_setup, golfer(), m_pinPower.m_power );
}

void Game::updatePinPower()
{
    // The wind is always in the mark (the preview's wind assist only draws the curve): the wind as it blew when the shot
    // was set up, so a gust while aiming does not move the mark.
    BallWorldS w = m_play.world();
    w.m_windTime = m_shotWindTime;
    w.m_pin = drillAimPoint( w.m_pin );   // a target game: the mark for its object
    m_pinPower = powerToPin( w, m_play.ballPos(), m_setup, golfer(), m_play.lie() );
    m_pinPowerImpact = m_setup.m_impact;
}

void Game::aimAtPin()
{
    const AssistsS &as = m_settings.m_assists;
    const Vector3   ball = m_play.ballPos(), pin = drillAimPoint( m_terrain.pin() );
    m_previewDirty = true;
    if ( m_puttAim.m_valid && m_setup.m_type == ShotTypeE::PUTT )
    {
        m_setup.m_aim = m_puttAim.m_aim;   // the putt's aim point: the line that brings it to the hole at the mark
        return;
    }
    m_setup.m_aim = std::atan2( pin.x - ball.x, pin.z - ball.z );
    if ( ( as.m_autoAim || as.m_windAim ) && !drillHasTarget() )
    {
        // The planned line: the one an error-free computer golfer would play, wind included.
        Autopilot         helper( 1.0f, 1u );
        const ShotPlanS   p = helper.plan( m_play, golfer() );
        m_setup.m_aim = p.m_setup.m_aim;
        favouritePlanned( p.m_rest );
    }
    m_previewDirty = true;
}

bool Game::leftHanded() const
{
    return ( m_demo || !computerTurn() ) && m_settings.m_leftHanded[std::clamp( m_player, 0, 3 )];
}

void Game::placeGolfer()
{
    const float   line = m_setup.m_aim + m_setup.m_lead;   // a curved favourite starts beside the aim: the golfer stands to that line
    const Vector3 f = { std::sin( line ), 0.0f, std::cos( line ) };
    // From the golfer towards the ball: a left-hander stands on the other side of the line (the model is drawn mirrored).
    const float   side = leftHanded() ? -1.0f : 1.0f;
    const Vector3 z = { -f.z * side, 0.0f, f.x * side };
    const ClubS  &c = club( m_setup.m_club );
    const bool    putt = m_setup.m_type == ShotTypeE::PUTT;
    const Vector3 b = m_golfer.addressBall( c.m_lie, putt, golfer() );
    const Vector3 ball = m_play.ballPos();
    Vector3       feet = ball - f * b.x - z * b.z;
    feet.y = m_terrain.heightAt( feet.x, feet.z );
    m_golferAt = feet;
    m_golferYaw = std::atan2( z.x, z.z );
    m_pose.m_clubLength = c.m_length;
    m_pose.m_clubLie = c.m_lie;
    m_pose.m_clubKind = headKind( m_setup.m_club );
    m_pose.m_putt = putt;
    m_pose.m_chip = m_setup.m_type == ShotTypeE::CHIP || ( m_launch.m_chip && !putt );
    m_pose.m_tee = m_play.onTee() && !putt;
    const Vector3 l = feet + f * 0.2f, r = feet - f * 0.2f;
    m_pose.m_groundL = clampf( m_terrain.heightAt( l.x, l.z ) - feet.y, -0.15f, 0.15f );
    m_pose.m_groundR = clampf( m_terrain.heightAt( r.x, r.z ) - feet.y, -0.15f, 0.15f );
}

void Game::lanternDusk( MoodE mood ) const
{
    if ( mood == MoodE::EVENING && !eventDaily() && feastActive( FeastE::LANTERN ) ) weatherRaiseDusk( 0.6f );
}

void Game::gazeAtBall( bool follow, Vector3 ball )
{
    // In the model's own space: a left-hander is drawn mirrored.
    m_pose.m_gazeW = follow ? 1.0f : 0.0f;
    if ( !follow ) return;
    const Vector3 d = ball - m_golferAt, z = { std::sin( m_golferYaw ), 0.0f, std::cos( m_golferYaw ) }, x = { z.z, 0.0f, -z.x };
    m_pose.m_gaze = { Vector3DotProduct( d, x ) * ( leftHanded() ? -1.0f : 1.0f ), d.y, Vector3DotProduct( d, z ) };
}

void Game::updatePreview()
{
    m_previewDirty = false;
    m_preview.clear();
    m_previewLand = 0;
    const AssistsS &as = m_settings.m_assists;
    const bool      putt = m_setup.m_type == ShotTypeE::PUTT;
    if ( !putt && as.m_preview == PreviewE::OFF ) return;
    if ( putt && !as.m_puttLine && m_setup.m_favourite != FavouriteE::CALM_PUTT ) return;
    const CharacterS &g = golfer();
    const SurfaceE    lie = m_play.lie();
    SwingResultS      sw;
    if ( m_meter.state() == SwingMeter::StateE::IDLE &&
         ( m_pinPowerImpact.x != m_setup.m_impact.x || m_pinPowerImpact.y != m_setup.m_impact.y ) )
    {
        // Another impact point runs out differently.
        updatePinPower();
        m_meter.setRecommend( as.m_powerMark && m_pinPower.m_reach ? m_pinPower.m_power : -1.0f );
    }
    if ( m_meter.state() == SwingMeter::StateE::IDLE ) favouriteAim();
    sw.m_power = m_pinPower.m_power;
    if ( !putt && ( m_meter.state() == SwingMeter::StateE::FALLING || m_meter.state() == SwingMeter::StateE::RISING ) )
        sw.m_power = std::max( m_meter.power(), 0.02f );   // while it rises the ring follows the marker
    const BallLaunchS l = computeLaunch( m_setup, sw, g, lie );
    BallS             b;
    launchBall( b, m_play.ballPos(), l.m_vel, l.m_spin );
    BallWorldS w = m_play.world();
    w.m_windTime = m_shotWindTime;
    if ( !as.m_windAim && m_setup.m_favourite != FavouriteE::WIND_READER ) w.m_windScale = 0.0f;
    w.m_flagstick = !putt;
    int k = 0;
    m_preview.push_back( b.m_pos );
    while ( ( b.m_phase == BallPhaseE::FLIGHT || b.m_phase == BallPhaseE::ROLL ) && b.m_time < 25.0f )
    {
        const bool landed = b.m_landed;
        stepBall( b, w, 1.0f / 120.0f, nullptr );
        if ( !landed && b.m_landed )
        {
            m_preview.push_back( b.m_landing );
            m_previewLand = m_preview.size() - 1;
        }
        else if ( ( ++k % 4 ) == 0 )
            m_preview.push_back( b.m_pos );
    }
    m_preview.push_back( b.m_pos );
    if ( m_previewLand == 0 ) m_previewLand = m_preview.size() - 1;
}

void Game::updatePreviewFocus()
{
    if ( m_meter.state() != SwingMeter::StateE::RISING && !m_preview.empty() )
        m_aimFocus = m_preview[std::min( m_previewLand, m_preview.size() - 1 )];
}

void Game::strike()
{
    const CharacterS  &g = golfer();
    const SurfaceE     lie = m_play.lie();
    const SwingResultS r = m_meter.result();
    const BallLaunchS  l = computeLaunch( m_setup, r, g, lie );
    if ( m_setup.m_powerShot ) m_powerShots = std::max( 0, m_powerShots - 1 );
    m_note.clear();
    // The player's dying balls are let tumble in, the more the easier the game.
    static const float help[3] = { 1.0f, 0.75f, 0.35f };
    m_play.setCupHelp( computerTurn() ? 0.0f : help[std::clamp( m_settings.m_difficulty, 0, 2 )] );
    m_play.hit( l );
    ghostStrike( m_player, m_play.shotOrigin() );
    if ( r.m_perfect && recording() && !m_round.m_computer[m_player] ) m_settings.count( "perfects" );
    favouriteStruck( r );
    strikeFelt( r, lie );
    const ClubS &c = club( m_setup.m_club );
    if ( r.m_perfect && m_setup.m_type != ShotTypeE::PUTT ) voicePerfect( g.m_id );
    {
        // The presentation: the shot's tag, the divot, the camera plan.
        ShotFactsS f;
        f.m_origin = m_play.shotOrigin();
        f.m_lie = lie;
        f.m_club = c.m_kind;
        f.m_type = m_setup.m_type;
        f.m_swing = r;
        f.m_leftHanded = leftHanded();
        f.m_glitter = m_settings.m_swingImpact == static_cast<int>( ImpactLevelE::OFF );
        f.m_stroke = m_play.strokes();
        f.m_par = m_terrain.hole().m_par;
        f.m_toPin = Vector2Distance( { f.m_origin.x, f.m_origin.z }, { m_terrain.pin().x, m_terrain.pin().z } );
        f.m_aim = m_setup.m_aim;
        m_show.shotStruck( m_play, f );
    }
    DecorEventS e{ DecorEventE::SHOT_STRUCK, m_play.ballPos(), r.m_power };
    for ( auto &d : m_decor ) d->onEvent( e );
    // Where it will come down (the landing camera waits there).
    BallS b = m_play.ball();
    BallWorldS w = m_play.world();
    while ( b.m_phase == BallPhaseE::FLIGHT && !b.m_landed && b.m_time < 20.0f ) stepBall( b, w, 1.0f / 120.0f, nullptr );
    m_landing = b.m_landed ? b.m_landing : b.m_pos;
    m_follow = 0.0f;
    m_pose.m_phase = 2.0f;
    m_trail.clear();
    m_screen = ScreenE::FLIGHT;
    m_screenTime = 0.0f;
}

void Game::shotEnded( OutcomeE o )
{
    m_outcome = o;
    m_resultTimer = 2.4f;   // long enough for the golfer's reaction to read
    const SurfaceE lie = m_play.lie();
    const float    d = m_play.distanceToPin();
    const int      par = m_terrain.hole().m_par;
    switch ( o )
    {
    case OutcomeE::HOLED:
    {
        const int s = m_play.strokes();
        say( m_play.gimmie() ? L( "Geschenkt!", "Gimme!" ) : scoreName( s, par ),
             m_play.gimmie() ? L( "Der Putt war so gut wie drin.", "That putt was as good as in." )
             : s <= par      ? L( "Wunderschön!", "Beautiful!" )
                             : L( "Eingelocht – gut gemacht.", "In the hole – well done." ),
             s < par ? Gold : s == par ? Friendly : Calm );
        holedFelt();
        if ( !m_cosyShot ) m_audio.playScore( s, par );
        if ( !m_play.gimmie() && !m_cosyShot ) m_show.score( s, par, s <= par ? L( "Wunderschön!", "Beautiful!" ) : L( "Eingelocht – gut gemacht.", "In the hole – well done." ) );
        m_react = 1.0f;
        m_pose.m_reaction = s < par ? ReactionE::HOP : s == par ? ReactionE::FIST : ReactionE::NOD;
        m_resultTimer = 2.6f;
        DecorEventS e{ DecorEventE::HOLED, m_terrain.pin(), 1.0f, s, par };
        for ( auto &dl : m_decor ) dl->onEvent( e );
        break;
    }
    case OutcomeE::WATER:
        say( L( "Platsch!", "Splash!" ), L( "Ein Strafschlag – der Ball liegt am Ufer bereit.", "One penalty stroke – your ball waits on the bank." ), Calm );
        m_note = L( "Wasser: 1 Strafschlag, Drop hier", "Water: 1 penalty stroke, drop here" );
        m_audio.play( SoundE::AWW );
        m_react = -1.0f;
        m_pose.m_reaction = ReactionE::FOREHEAD;
        break;
    case OutcomeE::OB:
        say( L( "Im Aus", "Out of bounds" ), L( "Ein Strafschlag, noch einmal von dort.", "One penalty stroke, again from there." ), Calm );
        m_note = L( "Aus: 1 Strafschlag, noch einmal von dort", "Out of bounds: 1 penalty stroke, play again from there" );
        m_audio.play( SoundE::AWW );
        m_react = -1.0f;
        m_pose.m_reaction = ReactionE::FOREHEAD;
        break;
    case OutcomeE::PICKUP:
        say( L( "Aufgenommen", "Picked up" ),
             L( "Dreifaches Par – das passiert den Besten. Weiter geht's!", "Triple par – it happens to the best. On we go!" ), Calm );
        m_react = -0.5f;
        m_pose.m_reaction = ReactionE::SHRUG;
        break;
    default:
        // The golfer's reaction to how it went: pleased on the green or the fairway, a shrug or a scratch of the head
        // elsewhere, a hand to the forehead for a putt that only just missed.
        if ( m_setup.m_type == ShotTypeE::PUTT )
            m_react = -0.8f, m_pose.m_reaction = d < 0.6f ? ReactionE::FOREHEAD : d > 3.0f ? ReactionE::SCRATCH : ReactionE::SHRUG;
        else if ( lie == SurfaceE::PUTTING_GREEN )
            m_react = 1.0f, m_pose.m_reaction = d < 2.0f ? ReactionE::HOP : ReactionE::FIST;
        else if ( lie == SurfaceE::FAIRWAY || lie == SurfaceE::FRINGE )
            m_react = 0.8f, m_pose.m_reaction = ReactionE::NOD;
        else if ( lie == SurfaceE::BUNKER || lie == SurfaceE::FOREST )
            m_react = -0.8f, m_pose.m_reaction = ReactionE::SCRATCH;
        else
            m_react = -0.6f, m_pose.m_reaction = ReactionE::SHRUG;
        if ( lie == SurfaceE::PUTTING_GREEN && m_setup.m_type != ShotTypeE::PUTT )
        {
            say( L( "Auf dem Grün!", "On the green!" ), TextFormat( L( "Noch %s m", "%s m to go" ), number( d, 1 ).c_str() ), Friendly );
        }
        else if ( m_setup.m_type == ShotTypeE::PUTT && d < 0.6f )
            say( L( "Fast!", "So close!" ), "", Calm );
        else if ( lie == SurfaceE::FAIRWAY && m_play.strokes() == 1 )
        {
            say( L( "Schön im Fairway", "Nicely on the fairway" ), "", Friendly );
        }
        else if ( lie == SurfaceE::BUNKER )
            say( L( "Im Sand", "In the sand" ), L( "Ein schöner Bunkerschlag wartet.", "A nice sand shot awaits." ), Calm );
        if ( m_play.relieved() )   // it lay against something solid (Obstacles.h)
        {
            int body = 0;   // which thing: the nearest to where the ball lies now
            obstacleDistance( m_terrain.obstacles(), m_play.ballPos().x, m_play.ballPos().z, &body );
            const ObstacleS thing = m_terrain.obstacles().empty() ? ObstacleS{} : m_terrain.obstacles()[static_cast<size_t>( body )];
            const bool      people = thing.m_kind == ObstacleKindE::CROWD, mark = !people && thing.m_thing == MasterThing;   // a master hole's landmark
            say( L( "Freier Drop", "Free drop" ),
                 people ? L( "Die Zuschauer stehen im Weg – ein Stück daneben, ohne Strafschlag.", "The spectators are in the way – a step aside, no penalty." )
                 : mark ? L( "Das Wahrzeichen steht im Weg – ein Stück daneben, ohne Strafschlag.", "The landmark is in the way – a step aside, no penalty." )
                        : L( "Die Deko steht im Weg – ein Stück daneben, ohne Strafschlag.", "The decoration is in the way – a step aside, no penalty." ),
                 Friendly );
            m_note = people ? L( "Zuschauer im Weg: freier Drop, kein Strafschlag", "Spectators in the way: free drop, no penalty stroke" )
                     : mark ? L( "Wahrzeichen im Weg: freier Drop, kein Strafschlag", "Landmark in the way: free drop, no penalty stroke" )
                            : L( "Deko im Weg: freier Drop, kein Strafschlag", "Decoration in the way: free drop, no penalty stroke" );
        }
        break;
    }
    {
        // The announcer and the golfer (src/Voice.cpp classifies as the banners above do).
        VoiceShotS v;
        v.m_outcome = o, v.m_lie = lie, v.m_toPin = d, v.m_putt = m_setup.m_type == ShotTypeE::PUTT, v.m_strokes = m_play.strokes(), v.m_par = par;
        v.m_gimme = m_play.gimmie(), v.m_chipIn = m_play.chipIn(), v.m_holedPutt = m_play.holedPutt(), v.m_golfer = golfer().m_id;
        if ( !m_cosyShot ) voiceShotEnded( v );
    }
    m_resultTimer += m_show.shotEnded( o, m_play );
    teamShotEnded( o );
    if ( m_demo && m_launch.m_scorecard && m_play.finished() ) m_resultTimer = 0.5f;
    m_screen = ScreenE::RESULT;
    m_screenTime = 0.0f;
}

void Game::finishHole()
{
    const CourseSpecS &c = course( m_round.m_course );
    const int          holeIdx = m_loadedHole;
    unsigned           flags = REC_NONE;
    for ( int p = 0; p < m_round.m_players; ++p )
    {
        const HoleScoreS score = holeScoreOf( m_plays[p] );
        m_round.m_card[p].push_back( score );
        ghostHoleDone( p, score.m_strokes );
        if ( recording() && !m_round.m_computer[p] ) flags |= recordHole( m_settings, c, holeIdx, score );
    }
    if ( keeping() || ( eventDaily() && !m_demo && m_launch.m_screenshot.empty() ) ) friendsHole();   // the companions that came along
    m_round.updateHonour();
    if ( teamRound().active() ) teamHoleFinished();
    ++m_round.m_current;
    m_note.clear();
    {
        std::string banner, sub;
        eventHoleDone( m_round, banner, sub );   // the field moves on, the match's state, a decided match ends the round
        if ( !banner.empty() ) say( banner, sub, Gold );
    }
    if ( flags & REC_ACE ) toastShow( L( "Ein Ass!", "A hole in one!" ), L( "Das vergisst man nicht.", "You won't forget this one." ), { 246, 186, 72, 255 } );
    else if ( flags & REC_HOLE ) toastShow( L( "Neue Bestleistung", "New best" ), L( "Auf diesem Loch noch nie besser.", "Never better on this hole." ), { 140, 214, 120, 255 } );
    else if ( flags & REC_DRIVE ) toastShow( L( "Weitester Abschlag", "Longest drive" ), L( "Neuer Rekord auf diesem Platz.", "A new record on this course." ), { 140, 214, 120, 255 } );
    else if ( flags & REC_PUTT ) toastShow( L( "Längster Putt", "Longest putt" ), L( "Neuer Rekord auf diesem Platz.", "A new record on this course." ), { 140, 214, 120, 255 } );
    m_screen = ScreenE::HOLE_DONE;
    m_screenTime = 0.0f;
    if ( m_round.over() && feastActive( FeastE::NEW_YEAR ) && !eventSkipScorecard() && !m_launch.m_scorecard )
    {
        // New Year's Eve: the dusk falls, the camera looks up over the flag, fireworks (FeastDecor.cpp).
        feastFinaleStart( feastFinaleView( m_terrain, m_golferAt ) );
        teamFinale();
        m_camera.snap();
        say( feastGreeting(), L( "Danke für die schöne Runde.", "Thank you for a lovely round." ), Gold );
    }
    m_audio.setMusic( MusicE::ROUND );
    if ( m_launch.m_scorecard )
    {
        m_screen = ScreenE::SCORECARD;
    }
}

void Game::advanceAfterHole()
{
    if ( m_round.over() )
    {
        m_screen = ScreenE::SCORECARD;
        m_screenTime = 0.0f;
        m_audio.setMusic( m_settings.m_music ? MusicE::RESULTS : MusicE::NONE );
        if ( !m_demo ) m_audio.play( SoundE::FANFARE_ROUND );
        if ( !m_demo )
        {
            const RoundS cards = teamRound().active() ? teamCards( teamRound(), m_round ) : m_round;
            const int    w = std::max( 0, roundWinner( cards ) );
            voiceRoundEnd( cards.total( w ) - cards.parSoFar( w ), static_cast<int>( m_round.m_holes.size() ) );
        }
        ghostRoundDone();   // the best round's ball is kept
        if ( teamRound().active() ) teamRoundOver();
        const int acorns = terraceEarned( m_settings );
        eventRoundOver( m_round, m_settings, !m_demo && m_launch.m_screenshot.empty() );
        if ( keeping() ) acornsRound();   // what the round brought for the terrace
        else acornToast( terraceEarned( m_settings ) - acorns );   // ... a day's round, the first time or bettered
        if ( eventSkipScorecard() )
        {
            returnToMenu();
            return;
        }
        if ( recording() )
            for ( int p = 0; p < m_round.m_players; ++p )
            {
                const unsigned flags = m_round.m_computer[p] ? 0u : recordRound( m_settings, m_round, p );
                if ( flags & REC_ROUND )
                    toastShow( L( "Neue Bestrunde", "New best round" ), L( "Schöner als je zuvor auf diesem Platz.", "Lovelier than ever on this course." ),
                               { 140, 214, 120, 255 } );
                if ( flags & REC_MEDAL )
                    toastShow( TextFormat( L( "%smedaille!", "%s medal!" ), medalName( medalOf( m_settings, m_round.m_course ) ) ),
                               L( "Sie hängt am Pokalregal im Clubhaus.", "It hangs by the clubhouse's trophy shelf." ), { 246, 186, 72, 255 }, true );
            }
    }
    else
        loadHole();
}

void Game::endTurn()
{
    m_plays[m_player] = m_play;
    switch ( eventShotDone( m_play, m_outcome, holeSeed(), difficultyFor( m_settings.m_difficulty ).m_wind ) )   // a drill's ball
    {
    case DrillStepE::NEXT_BALL:
        m_plays[m_player] = m_play;
        beginShot();
        m_camera.snap();
        return;
    case DrillStepE::NEXT_HOLE: finishHole(); return;
    case DrillStepE::DONE:
        eventRoundOver( m_round, m_settings, !m_demo && m_launch.m_screenshot.empty() );
        returnToMenu();
        return;
    default: break;
    }
    if ( teamRound().active() )
    {
        teamEndTurn();
        return;
    }
    std::vector<TurnS> turns( static_cast<size_t>( m_round.m_players ) );
    for ( int p = 0; p < m_round.m_players; ++p ) turns[p] = { m_plays[p].finished(), m_plays[p].strokes(), m_plays[p].distanceToPin() };
    const int next = nextToPlay( turns, m_round.m_honour );
    if ( next < 0 )
    {
        finishHole();
        return;
    }
    const bool changed = next != m_player;
    selectPlayer( next );
    beginShot();
    if ( changed ) m_camera.snap();
}

bool Game::canTakeBack() const
{
    if ( m_screen == ScreenE::PAUSE && m_paused == ScreenE::CHOICE ) return false;   // the choice has its own (GameTeam.cpp)
    return !m_demo && ( !m_round.m_computer[m_player] || teamRound().shared() ) && m_round.m_mulligans[m_player] > 0 && m_play.canTakeBack() && ( m_screen == ScreenE::AIM || m_screen == ScreenE::PAUSE || m_screen == ScreenE::RESULT );
}

void Game::doTakeBack()
{
    if ( !canTakeBack() ) return;
    if ( teamRound().active() )
    {
        teamTakeBack();
        return;
    }
    --m_round.m_mulligans[m_player];
    m_play.takeBack();
    ghostTakeBack( m_player );
    favouriteTakeBack( m_player );
    m_best.takeBack( m_player );
    m_plays[m_player] = m_play;
    m_note.clear();
    m_audio.play( SoundE::MENU_SELECT );
    achievementUnlock( "second_chance" );
    say( L( "Noch einmal!", "Once more!" ), L( "Der Schlag wurde zurückgenommen.", "The shot was taken back." ), Friendly );
    beginShot();
    m_camera.snap();
}

void Game::rumble( float strength, float seconds ) const
{
    if ( !m_settings.m_vibration || !m_in.m_gamepad || m_launch.background() ) return;
    for ( int i = 0; i < 4; ++i )
        if ( IsGamepadAvailable( i ) )
        {
            rumblePlay( strength, strength * 0.6f, seconds );   // (Rumble.h: raylib has none on the desktop)
            break;
        }
}

MenuEnvS Game::menuEnv()
{
    MenuEnvS e;
    e.m_settings = &m_settings;
    e.m_ui = &m_ui;
    e.m_in = &m_in;
    e.m_round = &m_round;
    e.m_minimap = &m_minimap;
    static std::vector<Texture2D> photos;   // the clubhouse's polaroids for its page
    photos.clear();
    for ( int i = 0; i < m_clubhouse.photoCount(); ++i ) photos.push_back( m_clubhouse.photo( i ) );
    e.m_photos = photos.data();
    e.m_photoCount = static_cast<int>( photos.size() );
    e.m_inRound = m_screen != ScreenE::TITLE;
    e.m_touch = m_touch.enabled();
    e.m_canTakeBack = canTakeBack();
    e.m_mulligansLeft = m_round.m_mulligans[m_player];
    e.m_time = m_time;
    return e;
}

void Game::openMenuOver( PageE page )
{
    m_paused = m_screen;
    m_screen = ScreenE::PAUSE;
    m_menuUi.open( page );
}

void Game::applyFrameRate()
{
    // The setting, else the profile's (phones: 30 or 60 by their GPU; the desktop and the Deck: vsync alone). Test
    // runs and --bench are never capped.
    const int cap = m_settings.m_fpsCap > 0 ? m_settings.m_fpsCap : renderProfile().m_fps;
    SetTargetFPS( !m_launch.m_film.empty() ? 60 : m_launch.m_bench || m_launch.background() || m_launch.m_demoSpeed > 1 ? 0 : cap );
}

bool Game::clubhouseShown() const
{
    return m_screen == ScreenE::TITLE && m_clubhouse.placed() && m_menuUi.previewGolfer() == nullptr && m_lineup.empty();
}

void Game::refreshBackdrop()
{
    m_round = gameMode( m_settings.m_mode ).m_setup( m_settings.m_course );
    m_loadedHole = -1;
    m_screen = ScreenE::TITLE;
    loadHole();
    m_screen = ScreenE::TITLE;
}

void Game::returnToMenu()
{
    m_demo = false;
    m_tutorialRun = false;
    m_player = 0;
    ghostRoundEnd();
    teamRoundEnd();
    m_team = TeamStageS{};
    m_round = gameMode( m_settings.m_mode ).m_setup( m_settings.m_course );
    m_loadedHole = -1;
    m_screen = ScreenE::TITLE;   // the clubhouse's view (loadHole())
    loadHole();
    m_screen = ScreenE::TITLE;   // loadHole() set up a shot
    m_clubhouse.refreshPhotos();   // a photo taken in the round goes up on the notice board
    m_menuUi.openStack( eventAfterPages() );   // after an event: its hub and the prize-giving
    m_audio.setMusic( m_settings.m_music ? MusicE::TITLE : MusicE::NONE );
}

void Game::handleMenu( const MenuOutS &o )
{
    if ( o.m_moved ) m_audio.play( SoundE::MENU_MOVE );
    if ( o.m_chosen ) m_audio.play( SoundE::MENU_SELECT );
    for ( int sfx : o.m_sounds )   // the sticker book's peel, stick and page turns
        if ( sfx >= 0 && sfx < static_cast<int>( SoundE::COUNT ) ) m_audio.play( static_cast<SoundE>( sfx ) );
    if ( ballPickTake() ) m_audio.play( SoundE::BALL_PICK );   // a ball's look or trail chosen in the setup
    if ( o.m_changed & CH_GRAPHICS ) m_renderer.setQuality( m_settings.m_graphics ), applyFrameRate();
    if ( o.m_changed & CH_VOLUME )
    {
        m_audio.setVolume( m_settings.m_volume );
        m_audio.setVoice( m_settings.m_voices, m_settings.m_voiceVolume );
        m_audio.setMixer( m_settings.m_music ? m_settings.m_musicVolume : 0.0f, m_settings.m_effectsVolume, m_settings.m_ambienceVolume );
        if ( m_screen == ScreenE::TITLE ) m_audio.setMusic( m_settings.m_music ? MusicE::TITLE : MusicE::NONE );
    }
    if ( o.m_changed & CH_COLORBLIND ) setVision( static_cast<VisionE>( m_settings.m_colorBlind ) );
    if ( o.m_changed & CH_RESTORED ) applyRestored();
    if ( ( o.m_changed & CH_FULLSCREEN ) && !m_launch.background() )
        if ( m_settings.m_fullscreen != IsWindowState( FLAG_BORDERLESS_WINDOWED_MODE ) ) ToggleBorderlessWindowed();
    if ( ( o.m_changed & CH_COURSE ) && m_screen == ScreenE::TITLE ) refreshBackdrop();
    switch ( o.m_event )
    {
    case MenuEventE::START_ROUND:
        m_tutorialRun = false;
        startRound();
        break;
    case MenuEventE::START_TUTORIAL:
        m_tutorialRun = true;
        startRound();
        break;
    case MenuEventE::RESUME:
        m_menuUi.close();
        m_screen = m_paused;
        break;
    case MenuEventE::TAKE_BACK:
        m_menuUi.close();
        m_screen = m_paused;
        doTakeBack();
        break;
    case MenuEventE::PHOTO_MODE:   // the pause menu's row (touch has no F12)
        m_menuUi.close();
        m_screen = m_paused;
        m_show.askPhoto();
        break;
    case MenuEventE::RESTART_HOLE:
        m_menuUi.close();
        m_best.holeAgain( m_loadedHole );
        m_screen = ScreenE::INTRO;
        m_loadedHole = -1;
        loadHole();
        if ( m_screen == ScreenE::INTRO )
        {
            beginShot();
            m_camera.snap();
        }
        break;
    case MenuEventE::QUIT_TO_MENU:
        eventAbandon();
        returnToMenu();
        break;
    case MenuEventE::QUIT_GAME: m_quit = true; break;
    case MenuEventE::START_COSY: m_cosy.startPending( *this ); break;   // minigolf, the walk (Cosy.h)
    default: break;
    }
}

void Game::frame( float realDt, bool render )
{
    const float dt = m_launch.background() ? 1.0f / 60.0f : realDt;
    m_time += dt;
    m_screenTime += dt;
    m_bannerAge += dt;
    static const bool holedOnly = std::getenv( "EVERGREEN_BENCH_DONE" ) != nullptr;   // only what follows the last putt: New Year's finale
    if ( m_launch.m_bench && ( !holedOnly || m_screen == ScreenE::HOLE_DONE ) ) m_frameTimes.push_back( realDt );
    // Hidden test runs take no part; EVERGREEN_WATCH=20 lets them, as if every frame took a twentieth of a second.
    static const char *const watchTest = std::getenv( "EVERGREEN_WATCH" );
    if ( ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING || m_screen == ScreenE::FLIGHT ) && ( watchTest || ( !m_launch.background() && render && IsWindowFocused() ) ) )
    {
        const int screen = onAndroid() ? 60 : GetMonitorRefreshRate( GetCurrentMonitor() ), cap = m_settings.m_fpsCap > 0 ? m_settings.m_fpsCap : renderProfile().m_fps;
        m_watch.frame( watchTest ? 1.0f / std::max( 1.0f, static_cast<float>( std::atof( watchTest ) ) ) : GetFrameTime(), static_cast<float>( std::min( { 60, screen > 0 ? screen : 60, cap > 0 ? cap : 60 } ) ) );
    }
    m_input.setBindings( m_settings.m_bind );
    strokeFrame( dt );
    m_in = m_input.read( dt );
    {   // The touch layer (Touch.h) adds the fingers to the input; the computer's demo needs no controls.
        TouchViewS tv;
        const bool menu = m_screen == ScreenE::TITLE || m_screen == ScreenE::SCORECARD || m_screen == ScreenE::PAUSE;
        // The title, the scorecards, the how-to cards and the notice board go on at a tap anywhere (no circle covers their text); the list pages
        // have only the Back circle, the rest the d-pad.
        const TouchModeE menuMode = m_screen == ScreenE::SCORECARD || m_menuUi.tapAnywhere() ? TouchModeE::TAP
                                    : m_menuUi.rowsTappable()                             ? TouchModeE::MENU_ROWS
                                                                                          : TouchModeE::MENU;
        tv.m_mirror = m_settings.m_touchMirror;
        const bool rival = !m_cosy.active() && ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) && computerTurn();
        tv.m_mode = m_demo || m_show.photo() ? TouchModeE::OFF : menu ? menuMode : rival ? TouchModeE::WATCH : m_screen == ScreenE::AIM ? TouchModeE::AIM
                    : m_screen == ScreenE::SWING ? TouchModeE::SWING : TouchModeE::TAP;
        tv.m_concede = rival && m_screen == ScreenE::AIM && eventCanConcede( m_round, m_player, m_play );
        tv.m_hud = Ui::scale();
        tv.m_map = m_touch.enabled() ? mapColumnWidth( m_ui, m_minimap, slimHud( m_settings ) ) : 0.0f;
        tv.m_putt = m_setup.m_type == ShotTypeE::PUTT;
        tv.m_clubs = !( m_cosy.active() && m_cosy.mode() == CosyModeE::MINIGOLF );   // minigolf has only the putter
        tv.m_powerOn = m_setup.m_powerShot;
        tv.m_powerAvail = m_powerShots > 0;
        tv.m_impact = m_setup.m_impact;
        tv.m_stroke = m_swing.m_draws;
        tv.m_favOn = m_setup.m_favourite != FavouriteE::NONE;
        tv.m_fav = m_swing.m_can || tv.m_favOn;
        tv.m_slim = slimHud( m_settings );
        tv.m_favHave = golfer().m_favourite != FavouriteE::NONE ? m_swing.m_charge[std::clamp( m_player, 0, 3 )].m_now : 0;
        tv.m_powerCount = m_powerShots;
        tv.m_type = static_cast<int>( m_setup.m_type );
        tv.m_typeName = shotTypeName( m_setup.m_type );
        tv.m_look = m_look && m_screen == ScreenE::AIM;
        tv.m_golferRight = leftHanded();
        if ( tv.m_slim && m_touch.enabled() && tv.m_clubs )   // minigolf has no map
        {
            // The map as it was drawn last; before the first time, as it will be.
            const Rectangle r = hud::mapDrawn();
            const float     wide = tv.m_map - ( hud::Edge + 4.0f ) * tv.m_hud;
            const SafeAreaS sa = safeArea();
            if ( r.width > 0.0f )
                tv.m_mapBox = { r.x + sa.m_left, r.y + sa.m_top, r.width, r.height };
            else if ( wide > 0.0f )
                tv.m_mapBox = { static_cast<float>( GetScreenWidth() ) - sa.m_right - hud::Edge * tv.m_hud - wide, sa.m_top + hud::Edge * tv.m_hud, wide, hud::MapHeight * tv.m_hud };
        }
        m_touch.update( m_in, dt, tv );
    }
    if ( m_in.m_fullscreen ) ToggleBorderlessWindowed();
    toastsUpdate( dt );
    if ( m_cosy.active() )
    {
        // A cosy mode (Cosy.h) takes the whole frame: minigolf in the garden, the walk.
        m_cosy.frame( *this, dt, render );
        if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
        return;
    }
    if ( m_best.active() )
    {
        m_best.frame( *this, dt, render );   // the round's best shots take the whole frame, too (HighlightShow.h)
        if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
        if ( m_launch.m_soak ) soakCheck();
        return;
    }
    steamUpdate();
    steamPresence( m_screen == ScreenE::TITLE || m_round.m_holes.empty() ? nullptr : course( m_round.m_course ).m_id.c_str(),
                   m_round.m_holes.empty() ? 0 : m_round.m_holes[std::min( m_round.m_current, static_cast<int>( m_round.m_holes.size() ) - 1 )] + 1 );
    // The photo mode (F12 / Select while aiming or after a shot): the round stands still, the camera roams.
    if ( m_holeLoaded && ( m_show.photo() || ( ( m_screen == ScreenE::AIM || m_screen == ScreenE::RESULT || m_screen == ScreenE::HOLE_DONE ) && m_show.photoKey() ) ) )
    {
        Camera3D c = m_camera.camera();
        if ( !m_show.photo() && std::getenv( "EVERGREEN_PHOTO_FRONT" ) )
        {
            // Screenshots of the pose: the photo camera opens in front of the golfer, a little to the side.
            const Vector3 back = Vector3Normalize( { c.position.x - m_golferAt.x, 0.0f, c.position.z - m_golferAt.z } );
            const Vector3 d = { back.x * 0.6f - back.z * 0.8f, 0.0f, back.z * 0.6f + back.x * 0.8f };
            c.position = m_golferAt + d * 4.4f + Vector3{ 0.0f, 1.35f, 0.0f };
            c.target = m_golferAt + Vector3{ 0.0f, 0.75f, 0.0f };
        }
        if ( m_show.photoUpdate( dt, c.position, c.target, m_terrain ) )
        {
            updateCamera( dt );
            m_show.update( 0.0f, false, false, m_camera.camera() );
            const bool shutter = m_show.takeShutter();
            if ( shutter ) m_audio.play( SoundE::PHOTO_SHUTTER );
            m_show.setPhotoSubject( m_golferAt + Vector3{ 0.0f, 0.8f, 0.0f } );
            // The pose (PhotoFrames.h): the golfer turns to the camera and cheers with its own celebration; the animals
            // look at the camera, the dachshund sits by (critterPhotoLook()); nothing else moves.
            const float   pose = m_show.photoPose();
            const Vector3 cp = m_camera.camera().position;
            if ( pose >= 0.0f )
            {
                SwingPoseS p = m_pose;
                p.m_phase = 0.0f;
                p.m_react = 1.0f;
                p.m_reaction = ReactionE::HOP;
                p.m_reactClock = std::fmod( pose, 3.2f );
                teamPhoto( p );   // the partner too
                m_golfer.update( p, golfer(), dt );
            }
            else if ( m_posed ) m_golfer.update( m_pose, golfer(), 0.0f );
            m_posed = pose >= 0.0f;
            critterPhotoLook( true, cp, dt, pose >= 0.0f, m_golferAt, pose >= 0.0f ? std::atan2( cp.x - m_golferAt.x, cp.z - m_golferAt.z ) : m_golferYaw );
            {
                DecorContextS ctx;
                ctx.m_terrain = &m_terrain;
                ctx.m_ball = &m_play.ball();
                ctx.m_golfer = m_golferAt;
                ctx.m_camera = cp;
                ctx.m_cameraTarget = m_camera.camera().target;
                ctx.m_time = m_time;
                ctx.m_settings = &m_settings;
                ctx.m_audio = &m_audio;
                ctx.m_graphics = m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics;
                ctx.m_evening = moodFor( course( m_round.m_course ) ) == MoodE::EVENING;
                ctx.m_theme = course( m_round.m_course ).m_look.m_theme;
                companionFrame( ctx );   // the companion knows where it is (it sits by the posing golfer)
                teamCompanion( ctx );
                for ( auto &d : m_decor ) d->update( 0.0f, ctx );
            }
            critterPhotoLook( false, cp, 0.0f, false, m_golferAt, m_golferYaw );
            photoTasksFrame( m_terrain, m_camera.camera(), m_golferAt, pose >= 0.0f, shutter );
            draw();
            m_show.afterFrame();
            if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
            return;
        }
    }

    switch ( m_screen )
    {
    case ScreenE::TITLE:
        handleMenu( m_menuUi.update( menuEnv() ) );
        if ( m_screen == ScreenE::TITLE )
        {
            m_clubhouse.show( m_menuUi.terraceShow( m_settings ) );
            m_clubhouse.update( dt, m_settings, &m_audio );
        }
        break;
    case ScreenE::INTRO:
        if ( m_screenTime > CameraRig::flyoverTime( m_terrain ) || m_in.pressed( ActionE::SWING ) || m_in.pressed( ActionE::SKIP ) )
        {
            // The flyover ends behind the golfer: no jump unless it was skipped.
            const bool skipped = m_screenTime < CameraRig::flyoverTime( m_terrain ) * 0.95f;
            beginShot();
            if ( skipped ) m_camera.snap();
        }
        break;
    case ScreenE::AIM: updateAim( dt ); break;
    case ScreenE::SWING: updateSwing( dt ); break;
    case ScreenE::FLIGHT: updateFlight( dt ); break;
    case ScreenE::RESULT:
        if ( m_show.replaying() )
        {
            // The instant replay: the result waits; a click cuts it short.
            if ( m_in.pressed( ActionE::SWING ) || m_in.pressed( ActionE::SKIP ) ) m_show.stopReplay();
            break;
        }
        if ( m_in.pressed( ActionE::LOOK ) && m_show.canReplay() && !m_demo )
        {
            m_show.startReplay();
            m_resultTimer = std::max( m_resultTimer, 1.0f );
            break;
        }
        if ( m_in.pressed( ActionE::TAKE_BACK ) && canTakeBack() )
        {
            doTakeBack();
            break;
        }
        m_resultTimer -= dt * ( m_in.down( ActionE::SKIP ) || m_in.pressed( ActionE::SWING ) ? 4.0f : 1.0f );
        m_play.update( dt, nullptr );
        m_follow += dt;
        m_pose.m_phase = m_outcome == OutcomeE::NONE ? m_pose.m_phase : std::min( 3.0f, 2.0f + m_follow / 0.9f );
        if ( m_resultTimer <= 0.0f ) endTurn();
        break;
    case ScreenE::HOLE_DONE:
    {
        const bool skip = m_screenTime > 0.5f && ( m_in.pressed( ActionE::SWING ) || m_in.pressed( ActionE::SKIP ) );
        const bool  finale = feastFinaleTime() >= 0.0f;
        const float wait = finale ? ( m_demo ? 9.0f : FinaleWait ) : m_demo ? 1.2f : m_round.over() ? 1.8f : 6.0f;
        if ( m_screenTime > wait || ( skip && ( !m_demo || m_screenTime > 1.2f ) ) ) advanceAfterHole();
        break;
    }
    case ScreenE::SCORECARD:
        if ( m_best.offer( *this ) ) break;   // the button "Die schönsten Schläge" (HighlightShow.h)
        if ( ( m_demo && m_screenTime > 8.0f && !m_launch.m_scorecard ) )
        {
            if ( eventFinished() ) returnToMenu();   // a demo of an event ends on its prize-giving
            else startRound();
        }
        else if ( !m_demo && m_screenTime > 0.6f && ( m_in.pressed( ActionE::SWING ) || m_in.pressed( ActionE::BACK ) ) && m_launch.m_page.empty() )
            returnToMenu();
        break;
    case ScreenE::PAUSE: handleMenu( m_menuUi.update( menuEnv() ) ); break;
    case ScreenE::CHOICE: updateChoice( dt ); break;
    }

    // The golfer and the critters move on.
    if ( m_holeLoaded )
    {
        if ( ( m_screen == ScreenE::RESULT && m_screenTime > 0.4f ) || m_screen == ScreenE::HOLE_DONE || m_launch.m_react >= 0 )
            m_pose.m_react = approach( m_pose.m_react, m_launch.m_react >= 0 ? 1.0f : m_react, 5.0f, dt );
        else
            m_pose.m_react = approach( m_pose.m_react, 0.0f, 6.0f, dt );
        m_pose.m_habitNow = false;
        if ( m_screen == ScreenE::TITLE && m_menuUi.previewGolfer() )
        {
            // The characters page and the editor: at address; the editor's buttons show the habit, the celebration,
            // the "oh well".
            float                   t = 0.0f;
            const Menu::PreviewActE act = m_menuUi.previewAction( &t );
            m_pose.m_phase = 0.0f;
            m_pose.m_putt = false;
            m_pose.m_react = act == Menu::PreviewActE::CELEBRATE ? 1.0f : act == Menu::PreviewActE::OH_WELL ? -1.0f : 0.0f;
            m_pose.m_reaction = act == Menu::PreviewActE::CELEBRATE ? ReactionE::HOP : act == Menu::PreviewActE::OH_WELL ? ReactionE::SHRUG : ReactionE::NONE;
            m_pose.m_habitNow = act == Menu::PreviewActE::HABIT;
        }
        // In play the golfers wear the season's dress over their outfits; on the menus (the characters page, the
        // editor) the outfit as chosen.
        m_golfer.setSeasonDress( m_screen == ScreenE::TITLE && m_lineup.empty() ? -1 : static_cast<int>( activeSeason() ) );
        gazeAtBall( m_screen == ScreenE::FLIGHT && m_play.ball().m_phase != BallPhaseE::HOLED, m_play.ballPos() );
        if ( faceSheetOn() ) faceSheetPose( m_time, m_round.m_character[0], m_pose );   // to look at the faces (FaceSheet.h)
        const SwingPoseS &pose = teamFigures( dt );   // a team's partner stands by; the high five
        m_golfer.update( pose, golfer(), dt );
        DecorContextS ctx;
        ctx.m_terrain = &m_terrain;
        ctx.m_ball = &m_play.ball();
        ctx.m_golfer = m_golferAt;
        ctx.m_camera = m_camera.camera().position;
        ctx.m_cameraTarget = m_camera.camera().target;
        ctx.m_time = m_time;
        ctx.m_settings = &m_settings;
        ctx.m_audio = &m_audio;
        ctx.m_graphics = m_launch.m_graphics >= 0 ? m_launch.m_graphics : m_settings.m_graphics;
        ctx.m_evening = moodFor( course( m_round.m_course ) ) == MoodE::EVENING;   // the tee time too (an evening round)
        ctx.m_theme = course( m_round.m_course ).m_look.m_theme;
        companionFrame( ctx );   // the caddie companion (GameCompanion.cpp)
        teamCompanion( ctx );    // ... and the partner's
        {
            // What the little joys need to know (MiniEvents.h): they never start during the swing or the flight.
            JoyPlayS jp;
            jp.m_inRound = m_screen == ScreenE::AIM || m_screen == ScreenE::SWING || m_screen == ScreenE::FLIGHT || m_screen == ScreenE::RESULT ||
                           m_screen == ScreenE::HOLE_DONE;
            jp.m_aiming = m_screen == ScreenE::AIM && !m_show.photo();
            jp.m_busy = m_screen == ScreenE::SWING || m_screen == ScreenE::FLIGHT || ( m_screen == ScreenE::RESULT && m_show.replaying() );
            jp.m_computer = computerTurn();
            jp.m_putt = m_setup.m_type == ShotTypeE::PUTT;
            jp.m_onTee = m_play.onTee() && m_play.lie() == SurfaceE::TEE;
            jp.m_aimTime = m_screen == ScreenE::AIM ? m_screenTime : 0.0f;
            jp.m_player = m_player;
            jp.m_ball = m_play.ballPos();
            jp.m_teeLift = m_pose.m_tee ? Golfer::TeeLift : 0.0f;
            jp.m_golfer = m_golferAt;
            jp.m_golferYaw = m_golferYaw;
            joysSetPlay( jp );
        }
        feastFinaleUpdate( dt );
        if ( const float t = feastFinaleTime(); t >= 0.0f )
        {
            weatherRaiseDusk( smooth01( t / 2.6f ), 0.9f * smooth01( ( t - 0.6f ) / 3.4f ) );   // the night falls for the fireworks
            if ( m_screen == ScreenE::SCORECARD && feastFinaleSeen() && keeping() ) stickerMoment( "feast_fireworks" );   // its toast stays out of the sky
        }
        feastBasket().m_open = m_demo || !computerTurn() || teamPilot( m_round, m_player );   // the Easter eggs are not for a computer rival, but for a partner
        feastBasket().m_real = keeping();
        feastBasket().m_foot = false;
        if ( !clubhouseShown() ) for ( auto &d : m_decor ) d->update( dt, ctx );   // the terrace: the hole's animals keep still (and unseen)
        if ( m_screen != ScreenE::FLIGHT && m_screen != ScreenE::PAUSE && !m_show.replaying() ) ghostUpdate( dt );
        updateCamera( dt );
        m_show.update( dt, m_screen == ScreenE::AIM || m_screen == ScreenE::SWING, m_screen == ScreenE::RESULT || m_screen == ScreenE::HOLE_DONE,
                       m_camera.camera() );
    }
    if ( m_previewDirty && ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) ) updatePreview();
    if ( render ) draw();
    if ( m_launch.m_quitAfter > 0.0f && m_time >= m_launch.m_quitAfter ) m_quit = true;
    if ( m_launch.m_soak ) soakCheck();
}

void Game::updateAim( float dt )
{
    m_play.update( dt, nullptr );   // the wind's clock
    if ( m_launch.m_posePhase >= 0.0f )
    {
        // Held in one phase of the swing, to look at it.
        if ( m_launch.m_putt && m_setup.m_club != putterIndex() )
        {
            m_setup.m_club = putterIndex();
            clubChanged();
        }
        m_pose.m_top = 1.0f;
        m_pose.m_phase = m_launch.m_posePhase;
        if ( m_launch.m_react >= 0 ) m_pose.m_reaction = static_cast<ReactionE>( m_launch.m_react );
        placeGolfer();
        return;
    }
    if ( computerTurn() )
    {
        if ( !m_demo && m_in.pressed( ActionE::PAUSE ) )
        {
            openMenuOver( PageE::PAUSE );
            return;
        }
        if ( !m_demo && m_in.pressed( ActionE::SHOT_TYPE ) && eventCanConcede( m_round, m_player, m_play ) )
        {
            // The player gives the rival's putt.
            m_play.giveGimmie();
            shotEnded( OutcomeE::HOLED );
            say( L( "Geschenkt!", "Conceded!" ), TextFormat( L( "Du schenkst %s den Putt.", "You give %s the putt." ), golfer().m_name.c_str() ), Friendly );
            return;
        }
        if ( m_in.pressed( ActionE::TAKE_BACK ) && canTakeBack() )
        {
            doTakeBack();   // a team's one ball: the player's own last shot, the partner is about to play on
            return;
        }
        // A finger needs a moment longer to find the button that concedes the putt.
        const float wait = m_in.down( ActionE::SKIP ) ? 0.25f : !m_demo && m_touch.enabled() && eventCanConcede( m_round, m_player, m_play ) ? 2.6f : 1.1f;
        if ( m_screenTime > wait && !joysHoldSwing() )
        {
            m_meter.click();
            m_audio.play( SoundE::METER, 0.0f );
            m_screen = ScreenE::SWING;
        }
        placeGolfer();
        return;
    }
    if ( m_in.pressed( ActionE::PAUSE ) )
    {
        openMenuOver( PageE::PAUSE );
        return;
    }
    if ( m_in.pressed( ActionE::TAKE_BACK ) && canTakeBack() )
    {
        doTakeBack();
        return;
    }
    {
        bool busy = std::fabs( m_in.m_aim ) + std::fabs( m_in.m_impact.x ) + std::fabs( m_in.m_impact.y ) > 0.0f;
        for ( const bool p : m_in.m_pressed ) busy = busy || p;
        m_idle = busy ? 0.0f : m_idle + dt;
    }
    const bool   putt = m_setup.m_type == ShotTypeE::PUTT;
    const float  rate = putt ? 0.22f : 0.45f;
    if ( m_in.pressed( ActionE::AIM_PIN ) ) aimAtPin();
    if ( m_launch.m_meterPower >= 0.0f && m_screenTime > 0.8f )
    {
        // --meter P: straight into the swing, the marker held at P (screenshots of the scale).
        m_screen = ScreenE::SWING;
        return;
    }
    if ( std::fabs( m_in.m_aim ) > 0.0f )
    {
        m_setup.m_aim -= m_in.m_aim * rate * dt;
        m_previewDirty = true;
    }
    const SurfaceE lie = m_play.lie();
    const bool     tee = m_play.onTee();
    auto           stepClub = [&]( int dir )
    {
        int c = m_setup.m_club;
        for ( int k = 0; k < clubCount(); ++k )
        {
            c = std::clamp( c + dir, 0, putterIndex() );
            if ( clubAllowed( c, lie, tee ) ) break;
        }
        if ( clubAllowed( c, lie, tee ) && c != m_setup.m_club )
        {
            m_setup.m_club = c;
            clubChanged();
            m_audio.play( SoundE::MENU_MOVE );
        }
    };
    if ( m_in.pressed( ActionE::CLUB_UP ) ) stepClub( -1 );
    if ( m_in.pressed( ActionE::CLUB_DOWN ) ) stepClub( 1 );
    if ( m_in.pressed( ActionE::SHOT_TYPE ) && !putt )
    {
        static const ShotTypeE order[4] = { ShotTypeE::NORMAL, ShotTypeE::PUNCH, ShotTypeE::LOB, ShotTypeE::CHIP };
        int i = 0;
        while ( i < 4 && order[i] != m_setup.m_type ) ++i;
        m_setup.m_type = order[( i + 1 ) % 4];
        clubChanged();
        m_audio.play( SoundE::MENU_MOVE );
    }
    favouriteKeys();
    if ( std::fabs( m_in.m_impact.x ) + std::fabs( m_in.m_impact.y ) > 0.0f && !putt )
    {
        Vector2 i = m_setup.m_impact + m_in.m_impact * ( 1.6f * dt );
        if ( Vector2Length( i ) > 1.0f ) i = Vector2Normalize( i );
        m_setup.m_impact = i;
        m_previewDirty = true;
    }
    if ( m_in.pressed( ActionE::LOOK ) ) m_look = !m_look;
    placeGolfer();
    if ( strokeAim( dt ) ) return;
    if ( m_in.pressed( ActionE::SWING ) && joysHoldSwing() )
        joysHurry();   // the squirrel has the ball: it brings it back first (MiniEvents.h)
    else if ( m_in.pressed( ActionE::SWING ) )
    {
        m_meter.click();
        m_audio.play( SoundE::METER, 0.0f );
        m_screen = ScreenE::SWING;
    }
}

void Game::updateSwing( float dt )
{
    m_play.update( dt, nullptr );
    if ( strokeSwing( dt ) ) return;
    if ( m_launch.m_meterPower >= 0.0f )
        m_meter.hold( m_launch.m_meterPower, m_launch.m_meterFalling );   // --meter P
    else
        m_meter.update( dt * ( !m_demo && computerTurn() && m_in.down( ActionE::SKIP ) ? 2.0f : 1.0f ) );
    if ( m_meter.state() == SwingMeter::StateE::RISING ) m_previewDirty = true;   // the landing ring travels with the marker
    if ( computerTurn() )
    {
        if ( m_meter.state() == SwingMeter::StateE::RISING && m_meter.marker() >= m_aiSwing.m_power - 1e-3f ) m_meter.click();
        else if ( m_meter.state() == SwingMeter::StateE::FALLING && m_meter.marker() <= m_aiSwing.m_error * m_meter.window() ) m_meter.click();
    }
    else if ( m_in.pressed( ActionE::SWING ) )
    {
        m_meter.click();
        m_audio.play( m_meter.state() == SwingMeter::StateE::DONE ? SoundE::METER_CONFIRM : SoundE::METER, 0.55f );
        m_previewDirty = true;
    }
    // The golfer: the backswing follows the climbing marker, holds at the top, and the downswing comes in the last
    // moments before the marker reaches the impact line.
    const bool putt = m_setup.m_type == ShotTypeE::PUTT;
    if ( m_meter.state() == SwingMeter::StateE::RISING )
    {
        m_pose.m_top = 1.0f;
        m_pose.m_phase = m_meter.marker();
    }
    else if ( m_meter.state() == SwingMeter::StateE::FALLING )
    {
        m_pose.m_top = std::max( m_meter.power(), putt ? 0.15f : 0.3f );
        const float left = std::max( m_meter.marker(), 0.0f ) * difficultyFor( m_settings.m_difficulty ).m_meterTime / SwingMeter::FallSpeedUp;
        const float down = putt ? 0.55f : 0.50f;   // the golfer's downswing eases out of the top (Golfer.cpp)
        m_pose.m_phase = 1.0f + clampf( 1.0f - left / down, 0.0f, 1.0f );
    }
    if ( m_meter.state() == SwingMeter::StateE::DONE ) strike();
}

void Game::updateFlight( float dt )
{
    if ( m_swing.m_hold.frame( dt ) ) return;   // the moment of contact: the flight begins a few frames later, unchanged (Impact.h)
    m_follow += dt;
    m_pose.m_phase = std::min( 3.0f, 2.0f + m_follow / ( m_setup.m_type == ShotTypeE::PUTT ? 0.7f : 0.9f ) );
    const float speed = ( m_in.down( ActionE::SKIP ) ? 4.0f : 1.0f ) * m_show.timeScale();
    // A touch of spin while it flies (the arcade spin), until it lands.
    const BallS &b = m_play.ball();
    if ( !computerTurn() && b.m_phase == BallPhaseE::FLIGHT && !b.m_landed && m_spinBudget > 0.0f && spinSettled() )
    {
        const float sx = m_in.m_impact.x != 0.0f ? m_in.m_impact.x : m_in.m_aim;
        const float sy = m_in.m_impact.y;
        if ( std::fabs( sx ) + std::fabs( sy ) > 0.0f )
        {
            m_play.nudgeSpin( -sy * 70.0f * dt, -sx * 70.0f * dt );
            m_spinBudget -= dt;
        }
    }
    std::vector<BallEventS> events;
    OutcomeE o = m_play.update( dt * speed, &events );
    {
        // A target game's thing stops the ball at its foot (Training.h; nothing else on the course is touched).
        Vector2 stop;
        if ( o == OutcomeE::NONE && targetBlocks( m_play.ballPos(), stop ) )
        {
            m_audio.play( SoundE::TRUNK, 0.6f );
            m_play.placeBall( stop );
            o = OutcomeE::REST;
        }
    }
    for ( const BallEventS &e : events )
    {
        switch ( e.m_kind )
        {
        case BallEventE::LAND:
        case BallEventE::BOUNCE:
        {
            m_audio.playLanding( e.m_surface, e.m_strength );
            if ( e.m_kind == BallEventE::LAND )
            {
                DecorEventS d{ DecorEventE::BALL_LANDED, e.m_pos, e.m_strength };
                for ( auto &l : m_decor ) l->onEvent( d );
            }
            break;
        }
        case BallEventE::TRUNK: m_audio.play( SoundE::TRUNK, e.m_strength ); break;
        case BallEventE::OBSTACLE:
        {
            // A snowman, a present, a post: its sound, and the layers let it rock.
            int body = 0;
            obstacleDistance( m_terrain.obstacles(), e.m_pos.x, e.m_pos.z, &body );
            const ObstacleKindE kind = m_terrain.obstacles().empty() ? ObstacleKindE::PARCEL : m_terrain.obstacles()[static_cast<size_t>( body )].m_kind;
            m_audio.play( kind == ObstacleKindE::SNOW ? SoundE::SNOW_BUMP : kind == ObstacleKindE::WOOD ? SoundE::TRUNK : SoundE::PARCEL_BUMP,
                          clampf( ( kind == ObstacleKindE::CROWD ? 0.8f : 2.0f ) * e.m_strength, 0.15f, kind == ObstacleKindE::CROWD ? 0.4f : 1.0f ) );
            DecorEventS d{ DecorEventE::BUMP, e.m_pos, e.m_strength };
            for ( auto &l : m_decor ) l->onEvent( d );
            break;
        }
        case BallEventE::LEAVES: m_audio.play( SoundE::LEAVES, e.m_strength ); break;
        case BallEventE::FLAGSTICK: m_audio.play( SoundE::FLAGSTICK ); break;
        case BallEventE::LIP_OUT: m_audio.play( SoundE::LIP_OUT ), m_audio.play( SoundE::OOH ), voiceLipOut(); break;
        case BallEventE::HOLED: m_audio.play( SoundE::CUP ); break;
        case BallEventE::SPLASH:
        {
            m_audio.play( SoundE::SPLASH, e.m_strength );
            DecorEventS d{ DecorEventE::SPLASH, e.m_pos, 1.0f };
            for ( auto &l : m_decor ) l->onEvent( d );
            break;
        }
        case BallEventE::REST:
        {
            m_audio.playShotReaction( m_play.distanceToPin(), m_play.lie() == SurfaceE::PUTTING_GREEN || m_play.lie() == SurfaceE::FRINGE, m_setup.m_type == ShotTypeE::PUTT );
            DecorEventS d{ DecorEventE::BALL_REST, e.m_pos };
            for ( auto &l : m_decor ) l->onEvent( d );
            break;
        }
        default: break;
        }
    }
    {
        const WeatherHudS wh = weatherHud();
        m_audio.setWeather( wh.m_rain, wh.m_weather == static_cast<int>( WeatherE::DRIZZLE ), clampf( static_cast<float>( wh.m_gustPercent ) / 100.0f, 0.0f, 1.0f ),
                            wh.m_rainbow ? 1.0f : 0.0f );
    }
    m_audio.setRoll( m_play.ball().m_phase == BallPhaseE::ROLL ? Vector3Length( m_play.ball().m_vel ) / 12.0f : 0.0f, m_play.lie() );
    m_trail.push_back( m_play.ballPos() );
    if ( m_trail.size() > 120 ) m_trail.erase( m_trail.begin() );
    if ( !m_landingCam && b.m_phase == BallPhaseE::FLIGHT && b.m_vel.y < 0.0f &&
         Vector3Distance( m_play.shotOrigin(), m_landing ) > 70.0f && Vector3Distance( b.m_pos, m_landing ) < 60.0f )
        m_landingCam = true;
    ghostFlight( m_player, dt * speed, m_play.ballPos(), events, o );
    masterFlight( m_terrain, course( m_round.m_course ).m_id, m_play.ballPos(), o, ( keeping() || ( eventDaily() && !m_demo && m_launch.m_screenshot.empty() ) ) && !m_round.m_computer[m_player] );
    m_show.flight( m_play, events );
    if ( o != OutcomeE::NONE )
    {
        m_best.shotDone( *this, o );
        shotEnded( o );
    }
}

void Game::updateCamera( float dt )
{
    CamInputS in;
    in.m_ball = m_play.ballPos();
    in.m_ballVel = m_play.ball().m_vel;
    in.m_aimDir = { std::sin( m_setup.m_aim ), 0.0f, std::cos( m_setup.m_aim ) };
    updatePreviewFocus();
    in.m_focus = !m_preview.empty() ? m_aimFocus : m_terrain.pin();
    if ( m_setup.m_type == ShotTypeE::PUTT ) in.m_focus = m_terrain.pin();
    if ( m_look && !m_preview.empty() ) in.m_focus = m_preview.back();
    in.m_landing = m_landing;
    in.m_golfer = m_golferAt;
    in.m_golferYaw = m_golferYaw;
    in.m_closeAngle = m_launch.m_closeAngle;
    in.m_closeDist = m_launch.m_closeDist;
    in.m_closeHeight = m_launch.m_closeHeight;
    in.m_flyover = m_screenTime / CameraRig::flyoverTime( m_terrain );
    in.m_pin = m_terrain.pin();
    in.m_origin = m_play.shotOrigin();
    in.m_time = m_time;
    in.m_hand = leftHanded() ? -1.0f : 1.0f;
    in.m_footLine = hudFootLine( m_settings );   // the golfer stands over the HUD's panels
    if ( m_touch.enabled() && slimHud( m_settings ) )   // ... and beside the touch buttons
        in.m_corner = Touch::golferCorner( screenDpi(), static_cast<float>( GetScreenWidth() ), m_settings.m_touchMirror != leftHanded(), m_setup.m_type == ShotTypeE::PUTT );
    else if ( m_touch.enabled() )
        in.m_corner = Touch::golferCornerDetailed( screenDpi(), static_cast<float>( GetScreenWidth() ), m_settings.m_touchMirror != leftHanded(), m_setup.m_type == ShotTypeE::PUTT,
                                                    m_settings.m_touchMirror );
    CamModeE mode = CamModeE::AIM;
    const bool putt = m_setup.m_type == ShotTypeE::PUTT;
    switch ( m_screen )
    {
    case ScreenE::TITLE:
    case ScreenE::SCORECARD: mode = CamModeE::TITLE; break;
    case ScreenE::INTRO: mode = CamModeE::FLYOVER; break;
    case ScreenE::AIM:
    case ScreenE::SWING: mode = putt ? CamModeE::PUTT : CamModeE::AIM; break;
    case ScreenE::FLIGHT:
    case ScreenE::RESULT: mode = m_show.shotCamera( in, putt ); break;
    case ScreenE::HOLE_DONE:
        mode = CamModeE::GREENSIDE;
        in.m_landing = m_terrain.pin();
        break;
    case ScreenE::PAUSE: mode = putt ? CamModeE::PUTT : CamModeE::AIM; break;
    case ScreenE::CHOICE: mode = CamModeE::AIM; break;
    }
    if ( m_launch.m_closeup && m_screen != ScreenE::TITLE && m_screen != ScreenE::INTRO && m_screen != ScreenE::SCORECARD )
        mode = CamModeE::CLOSEUP;
    if ( !m_launch.m_critterCloseup.empty() && m_screen != ScreenE::TITLE && m_screen != ScreenE::INTRO && m_screen != ScreenE::SCORECARD )
        for ( auto &d : m_decor )
            if ( d->cameraShot( in.m_freePos, in.m_freeTarget ) ) mode = CamModeE::FREE;
    teamCamera( in, mode );   // the choice of the best ball, the high five
    if ( m_screen == ScreenE::RESULT && m_show.replaying() )
    {
        m_show.replayCamera( in );
        mode = CamModeE::FREE;
    }
    if ( m_show.photo() )
    {
        m_show.photoCamera( in );
        mode = CamModeE::FREE;
    }
    if ( feastFinaleTime() >= 0.0f && ( m_screen == ScreenE::HOLE_DONE || m_screen == ScreenE::SCORECARD ) && !m_show.photo() )
    {
        // New Year's fireworks: a still view over the flag, drifting a little.
        const FinaleStageS &st = feastFinaleStage();
        const float         t = feastFinaleTime();
        in.m_freePos = st.m_pos + Vector3{ 0.0f, 0.25f * smooth01( t / 16.0f ), 0.0f };
        in.m_freeTarget = st.m_target + Vector3{ 0.0f, 2.2f * smooth01( t / 7.0f ) - 1.6f, 0.0f };
        in.m_freeFov = 50.0f;
        in.m_freeRate = 0.0f;
        mode = CamModeE::FREE;
    }
    if ( clubhouseShown() )
    {
        // The title and the menus: standing on the clubhouse's terrace (Clubhouse.h).
        m_clubhouse.camera( &in.m_freePos, &in.m_freeTarget, &in.m_freeFov );
        in.m_freeRate = 0.0f;
        mode = CamModeE::FREE;
    }
    if ( faceSheetOn() ) faceSheetCamera( m_time, m_golferAt, m_golferYaw, m_golfer.headPoint(), in ), mode = CamModeE::FREE;
    m_camera.update( mode, in, m_terrain, dt );
}

void Game::draw()
{
    Ui::setTextScale( 1.0f );   // the photo's frame and the board's notes are part of the picture: always the normal size
    BeginDrawing();
    ClearBackground( BLACK );
    benchMark( BenchMarkE::START );
    if ( m_holeLoaded && !m_best.worldHidden() ) drawScene();
    if ( m_holeLoaded && clubhouseShown() && m_menuUi.homeShowing() ) m_clubhouse.drawBoard( m_ui, m_camera.camera() );   // the notes and polaroids
    if ( m_holeLoaded && m_show.photo() )   // the photo mode's filter and frame: in the picture (PhotoFrames.h)
    {
        const CourseSpecS &pc = course( m_round.m_course );
        drawPhotoLook( m_ui, m_show.photoFilter(), m_show.photoFrame(), pc.m_id, courseName( pc ), m_time );
    }

    // The HUD and the menus lay themselves out inside the safe area (Ui::viewW/viewH) and are drawn shifted into it.
    const SafeAreaS safe = safeArea();
    Ui::setInset( { safe.m_left, safe.m_top, safe.m_right, safe.m_bottom } );
    Ui::setTouch( m_touch.enabled() );
    const bool menuPage = m_screen == ScreenE::TITLE || m_screen == ScreenE::SCORECARD || m_screen == ScreenE::PAUSE;
    const float textSize = Ui::textSizeFactor( m_settings.m_textSize );
    Ui::setTextScale( !menuPage             ? hudTextScale( m_settings, m_touch.enabled(), m_menuUi.touchTextCap() )
                      : m_touch.enabled() ? std::min( textSize, m_menuUi.touchTextCap() )
                                          : textSize );
    rlDrawRenderBatchActive();
    rlPushMatrix();
    rlTranslatef( safe.m_left, safe.m_top, 0.0f );

    HudContextS h;
    h.m_ui = &m_ui;
    h.m_settings = &m_settings;
    h.m_golfer = &golfer();
    h.m_hole = m_cosyShot ? nullptr : &m_terrain.hole();   // the walk: no hole panel, no stroke count
    h.m_terrain = &m_terrain;
    h.m_setup = &m_setup;
    h.m_meter = &m_meter;
    h.m_round = &m_round;
    h.m_minimap = &m_minimap;
    h.m_holeNumber = m_loadedHole + 1;
    h.m_holeCount = static_cast<int>( m_round.m_holes.size() );
    h.m_strokes = m_play.strokes();
    h.m_distance = drillHasTarget() ? Vector2Distance( { m_play.ballPos().x, m_play.ballPos().z }, { drillAimPoint( {} ).x, drillAimPoint( {} ).z } )
                                    : m_play.distanceToPin();
    h.m_carry = nominalCarry( m_setup, golfer(), m_play.lie() );
    h.m_pinPower = m_pinPower;
    h.m_lie = m_play.lie();
    h.m_wind = m_play.wind().shown( m_play.windTime() ) * m_play.windScale();
    h.m_aim = m_setup.m_aim;
    const Camera3D &cam = m_camera.camera();
    h.m_cameraYaw = std::atan2( cam.target.x - cam.position.x, cam.target.z - cam.position.z );
    h.m_ball = m_play.ballPos();
    h.m_pin = drillAimPoint( m_terrain.pin() );
    {
        // Where the pin shows: in front of the camera and inside the picture, or which way to turn for it.
        const Vector3 fwd = Vector3Normalize( cam.target - cam.position );
        const Vector3 right = Vector3Normalize( Vector3CrossProduct( fwd, { 0, 1, 0 } ) );
        const Vector3 upv = Vector3CrossProduct( right, fwd );
        const Vector3 v = h.m_pin - cam.position;
        h.m_pinCamDist = Vector3Length( v );
        const bool    ahead = Vector3DotProduct( v, fwd ) > 0.5f;
        Vector2       dir = { Vector3DotProduct( v, right ), -Vector3DotProduct( v, upv ) };
        if ( !ahead && std::fabs( dir.x ) < 1.0f ) dir = { 1.0f, 0.0f };
        h.m_pinDir = Vector2Normalize( dir );
        if ( ahead )
        {
            const Vector2 p = GetWorldToScreen( h.m_pin, cam );
            h.m_pinScreen = { p.x - safe.m_left, p.y - safe.m_top };
            h.m_pinInView = h.m_pinScreen.x > 0.0f && h.m_pinScreen.x < Ui::viewW() && h.m_pinScreen.y > 0.0f && h.m_pinScreen.y < Ui::viewH();
        }
    }
    h.m_slim = slimHud( m_settings );
    h.m_camera = cam;
    h.m_ballLift = m_pose.m_tee ? Golfer::TeeLift : 0.0f;
    if ( const std::vector<Color> c = ballLookColours( ballLookOf( m_settings, m_player ) ); !c.empty() ) h.m_ballColor = c.front();
    h.m_between = m_screen == ScreenE::HOLE_DONE;
    h.m_lookAhead = m_look;
    h.m_aimTime = m_screen == ScreenE::AIM ? m_screenTime : 99.0f;
    h.m_idle = m_idle;
    if ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING )
    {
        // Where the golfer stands in the picture: from under the shoes to over the hat, the ball and the club head with it.
        const Vector3 middle = Vector3Lerp( m_golferAt, m_play.ballPos(), 0.4f );
        const Vector2 low = GetWorldToScreen( middle, cam ), high = GetWorldToScreen( middle + Vector3{ 0.0f, 1.6f, 0.0f }, cam );
        const float   tall = std::max( low.y - high.y, 1.0f );
        h.m_figure = { low.x - safe.m_left - tall * 0.36f, high.y - safe.m_top, tall * 0.72f, tall * 1.06f };
    }
    h.m_powerShots = m_powerShots;
    h.m_swing = &m_swing;
    h.m_aiming = m_screen == ScreenE::AIM;
    h.m_swinging = m_screen == ScreenE::SWING;
    h.m_flying = m_screen == ScreenE::FLIGHT || m_screen == ScreenE::RESULT;
    h.m_demo = m_demo;
    h.m_gamepad = m_in.m_gamepad;
    h.m_touch = m_touch.enabled();
    h.m_leftHanded = leftHanded();
    h.m_mirror = m_touch.enabled() && m_settings.m_touchMirror;
    if ( h.m_touch && h.m_slim ) h.m_thumbs = Touch::thumbs( screenDpi(), h.m_mirror );
    h.m_touchControls = m_touch.enabled() && !m_touch.controls().empty() ? &m_touch.controls() : nullptr;
    h.m_puttAimOn = m_puttAim.m_valid && m_setup.m_type == ShotTypeE::PUTT;
    h.m_puttAim = m_puttAim.m_aim;
    h.m_puttAimPoint = m_puttAim.m_point;
    h.m_banner = m_banner;
    h.m_subBanner = m_subBanner;
    h.m_bannerAge = m_bannerAge;
    h.m_bannerColor = m_bannerColor;
    h.m_player = m_player;
    h.m_playerCount = m_round.m_players;
    h.m_note = m_note;
    h.m_mulligansLeft = m_round.m_mulligans[m_player];
    h.m_canTakeBack = canTakeBack();
    {
        int k = 0;
        for ( int p = 0; p < m_round.m_players && k < 3; ++p )
        {
            if ( p == m_player ) continue;
            h.m_others[k++] = { m_plays[p].ballPos(), lookOf( p ).m_shirt, m_plays[p].finished() || teamBallHidden( p ) };
        }
    }
    h.m_show = &m_show;
    h.m_intro = m_screen == ScreenE::INTRO ? m_screenTime / CameraRig::flyoverTime( m_terrain ) : -1.0f;
    h.m_result = m_screen == ScreenE::RESULT;
    h.m_canReplay = m_screen == ScreenE::RESULT && m_show.canReplay() && !m_demo;
    h.m_photo = m_show.photo();
    h.m_paused = m_screen == ScreenE::PAUSE;
    if ( h.m_paused && h.m_touch ) h.m_left = std::max( h.m_left, Touch::menuGutter( screenDpi() ) / Ui::scale() );   // the Back circle is in that corner
    h.m_underHole = ghostShown() || eventDaily() ? 48.0f : 0.0f;
    // The match's and the tournament's line hang there as well (on a phone beside the panel).
    if ( !h.m_touch && ( eventKind() == EventKindE::MATCH || eventKind() == EventKindE::TOURNAMENT ) ) h.m_underHole = h.m_playerCount > 1 ? 72.0f : 48.0f;
    teamHudFrame( h );
    if ( !h.m_touch && feastBasketShown() ) h.m_underHole += FeastLineHeight;   // the Easter basket's line, below that
    const bool play = m_screen != ScreenE::TITLE && m_screen != ScreenE::SCORECARD;
    if ( m_best.active() ) m_best.drawOver( *this );
    if ( play && !m_launch.m_closeup && ( !m_best.active() || h.m_photo ) ) drawHud( h );
    if ( m_screen == ScreenE::CHOICE && !h.m_photo ) teamDrawChoice();
    Rectangle  card{};   // the scorecard's place, if one shows
    const bool full = !m_launch.m_page.empty() && std::getenv( "EVERGREEN_BEST" );   // a sample card with all it can hold
    if ( m_screen == ScreenE::HOLE_DONE && ( !m_demo || eventKind() != EventKindE::NONE ) && !m_round.over() &&
         !eventDrawBetween( m_ui, m_round, m_screenTime ) )   // a tournament's leaderboard, a match's state
    {
        CardViewS v;
        v.m_title = TextFormat( L( "Nach Loch %d", "After hole %d" ), m_round.holesDone() );
        teamCardView( m_round, v );
        v.m_hint = m_touch.enabled() ? L( "Tippen: weiter", "Tap: continue" ) : L( "Leertaste: weiter", "Space: continue" );
        card = drawScorecard( m_ui, v.m_teams ? teamCards( teamRound(), m_round ) : m_round, v );
    }
    if ( m_screen == ScreenE::SCORECARD )
    {
        CardViewS v;
        v.m_title = L( "Scorekarte", "Scorecard" );
        v.m_final = true;
        if ( m_best.offered() || full ) v.m_button = m_best.buttonText( *this ), v.m_buttonAt = m_best.button();
        v.m_hint = !m_launch.m_page.empty() && !full ? "" : m_touch.enabled() ? L( "Tippen: zurück zum Menü", "Tap: back to the menu" ) : L( "Leertaste: zurück zum Menü", "Space: back to the menu" );
        teamCardView( m_round, v );
        if ( const EventResultS &e = eventResult(); eventFinished() && e.m_kind == EventKindE::MATCH && !e.m_lines.empty() )
            v.m_match = e.m_lines.front(), v.m_matchUp = e.m_match.m_up;
        card = drawScorecard( m_ui, v.m_teams ? teamCards( teamRound(), m_round ) : m_round, v );
    }
    if ( m_screen == ScreenE::TITLE || m_screen == ScreenE::PAUSE ) m_menuUi.draw( menuEnv() );
    if ( m_best.active() ) card = { 0.0f, 14.0f * Ui::scale(), Ui::viewW(), Ui::viewH() };   // the best shots: up in the corner, not before the golfer
    const bool inHud = h.m_slim && play && !m_launch.m_closeup && !m_best.active() && !h.m_photo;   // the slim display has its own place for them
    if ( !inHud || h.m_between ) toastsDraw( m_ui, m_screen == ScreenE::TITLE, card.width > 0.0f ? &card : nullptr );
    if ( m_demo && play && !m_launch.m_closeup && !m_film.active() )
    {
        const float s = Ui::scale(), size = h.m_slim ? 18.0f * s : 22.0f * s;   // the slim display: in the margin under the bar
        m_ui.text( "Demo", Ui::viewW() - 20 * s, Ui::viewH() - ( h.m_slim ? 19.5f : 40.0f ) * s, size, { 255, 255, 255, 160 }, AlignE::RIGHT );
    }
    rlDrawRenderBatchActive();
    rlPopMatrix();
    if ( !m_show.photo() ) m_touch.draw( m_ui );   // never in a photo
    if ( m_settings.m_showFps ) DrawFPS( 10, 10 );
    benchMark( BenchMarkE::HUD );
    EndDrawing();
    benchFrameEnd();
    benchStartup( m_screen == ScreenE::TITLE ? "title" : "first frame" );
    takeScreenshot();
}

Camera3D Game::characterCamera() const
{
    // The golfer in front of the tee, turning gently, seen from a little way off.
    const float   a = 0.55f + 0.35f * std::sin( m_time * 0.6f );
    const Vector3 at = m_terrain.tee();
    Camera3D      cam = {};
    cam.position = { at.x + std::sin( a ) * 4.1f, at.y + 1.35f, at.z + std::cos( a ) * 4.1f };
    cam.target = { at.x, at.y + 0.95f, at.z };
    if ( m_menuUi.previewAside() )
    {
        // The editor: the camera still and the golfer left of the middle (the list is on the right).
        const float   b = 0.55f;
        const Vector3 side = { std::cos( b ), 0.0f, -std::sin( b ) };
        cam.position = { at.x + std::sin( b ) * 5.3f, at.y + 1.2f, at.z + std::cos( b ) * 5.3f };
        cam.target = Vector3{ at.x, at.y + 0.68f, at.z } + side * 1.25f;
        cam.position = cam.position + side * 1.25f;
    }
    cam.up = { 0, 1, 0 };
    cam.fovy = 38.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    if ( const float shift = m_menuUi.previewShift(); shift != 0.0f )
    {
        // Beside a list and a panel (StoryPage.cpp): the camera steps aside until the golfer stands where there is room.
        const float   d = 5.0f, b = 0.55f;
        const Vector3 side = { std::cos( b ), 0.0f, -std::sin( b ) };
        const Vector3 by = side * ( -shift * d * std::tan( 0.5f * cam.fovy * Pi / 180.0f ) * GetScreenWidth() / std::max( 1.0f, static_cast<float>( GetScreenHeight() ) ) );
        cam.position = Vector3{ at.x + std::sin( b ) * d, at.y + 1.25f, at.z + std::cos( b ) * d } + by;
        cam.target = Vector3{ at.x, at.y + 0.86f, at.z } + by;
    }
    return cam;
}

void Game::drawOtherBalls( const Camera3D &cam )
{
    for ( int p = 0; p < m_round.m_players; ++p )
    {
        if ( p == m_player || teamBallHidden( p ) || m_plays[p].finished() || m_plays[p].ball().m_phase == BallPhaseE::HOLED ) continue;
        const Color   c = lookOf( p ).m_shirt;
        const Vector3 b = m_plays[p].ballPos();
        const float   s = clampf( Vector3Distance( cam.position, b ) / 9.0f, 1.0f, 7.0f );
        ballDraw( m_renderer, ballLookOf( m_settings, p ), { b.x, b.y + ( s - 1.0f ) * BallRadius, b.z }, s, MatrixIdentity() );   // each player's own look
        if ( m_screen != ScreenE::CHOICE )   // there each ball has a name on it
            m_renderer.drawSoftDot( { b.x, b.y + 0.35f * s, b.z }, 0.05f + Vector3Distance( cam.position, b ) * 0.006f, withAlpha( playerMarkColor( p, c ), 230 ) );
    }
}

void Game::drawScene()
{
    const bool      lineup = m_screen == ScreenE::TITLE && !m_lineup.empty();
    const bool      charPage = ( m_screen == ScreenE::TITLE && m_menuUi.previewGolfer() != nullptr ) || lineup;
    const bool      club = clubhouseShown();
    Camera3D        cam = charPage ? characterCamera() : nudged( m_camera.camera() );
    if ( lineup )
    {
        const Vector3 at = m_terrain.tee();
        const char   *far = std::getenv( "EVERGREEN_LINEUP_DIST" );   // judging the figures from afar
        const float   d = far ? std::max( 2.0f, static_cast<float>( std::atof( far ) ) ) : 6.2f;
        cam.position = { at.x + std::sin( 0.55f ) * d, at.y + 1.5f + 0.06f * ( d - 6.2f ), at.z + std::cos( 0.55f ) * d };
        cam.target = { at.x, at.y + 0.85f, at.z };
    }
    testCamera( cam, m_terrain );   // EVERGREEN_CAM: a view for judging the picture (LightTest.h)
    const Vector3   wind = m_play.wind().shown( m_play.windTime() );
    const float     ws = Vector3Length( wind );
    const Vector3   sway = { ws > 0.01f ? wind.x / ws : 0.0f, ws > 0.01f ? wind.z / ws : 0.0f, clampf( ws / 8.0f, 0.0f, 1.0f ) };
    const bool      showGolfer = charPage || m_screen == ScreenE::AIM || m_screen == ScreenE::SWING || m_screen == ScreenE::FLIGHT ||
                            m_screen == ScreenE::RESULT || m_screen == ScreenE::HOLE_DONE || m_screen == ScreenE::PAUSE;
    if ( charPage )
    {
        m_golferAt = m_terrain.tee();
        // The editor turns the golfer all the way round (slowly), the characters page sways it.
        m_golferYaw = m_menuUi.previewAside() ? 0.55f + m_time * 0.45f : 0.55f + 0.35f * std::sin( m_time * 0.6f );
    }
    float yaw = m_golferYaw;
    if ( m_show.photoPose() >= 0.0f ) yaw = std::atan2( cam.position.x - m_golferAt.x, cam.position.z - m_golferAt.z );   // posing for the photo
    const Vector3   f = { std::sin( yaw ), 0.0f, std::cos( yaw ) };
    Matrix          gm = MatrixIdentity();
    {
        // Model x towards the target: x = z cross y for the facing z.
        const Vector3 x = { f.z, 0.0f, -f.x };
        gm.m0 = x.x, gm.m1 = x.y, gm.m2 = x.z;
        gm.m4 = 0, gm.m5 = 1, gm.m6 = 0;
        gm.m8 = f.x, gm.m9 = f.y, gm.m10 = f.z;
        gm.m12 = m_golferAt.x, gm.m13 = m_golferAt.y, gm.m14 = m_golferAt.z;
        if ( leftHanded() && !charPage ) gm = MatrixMultiply( MatrixScale( -1.0f, 1.0f, 1.0f ), gm );   // mirrored: a left-hander
    }
    // The golfer (or the lineup: each posed and drawn in turn, side by side across the view).
    auto drawGolfers = [&]()
    {
        if ( !lineup )
        {
            if ( showGolfer ) m_golfer.draw( m_renderer, gm, golfer() ), teamDraw();
            return;
        }
        const Vector3 side = { std::cos( 0.55f ), 0.0f, -std::sin( 0.55f ) };
        const int     n = static_cast<int>( m_lineup.size() );
        for ( int i = 0; i < n; ++i )
        {
            const CharacterS &c = character( m_lineup[i] );
            const Vector3     p = m_terrain.tee() + side * ( ( i - ( n - 1 ) * 0.5f ) * 1.35f );
            const float       yaw = 0.55f - 0.3f * ( i - ( n - 1 ) * 0.5f ) + ( std::getenv( "EVERGREEN_LINEUP_BACK" ) ? Pi : 0.0f );   // as the game's camera sees them
            const Vector3     fz = { std::sin( yaw ), 0.0f, std::cos( yaw ) }, fx = { fz.z, 0.0f, -fz.x };
            Matrix            m = MatrixIdentity();
            m.m0 = fx.x, m.m1 = fx.y, m.m2 = fx.z, m.m4 = 0, m.m5 = 1, m.m6 = 0, m.m8 = fz.x, m.m9 = fz.y, m.m10 = fz.z;
            m.m12 = p.x, m.m13 = m_terrain.heightAt( p.x, p.z ), m.m14 = p.z;
            m_golfer.poseOther( m_pose, c );
            m_golfer.draw( m_renderer, m, c );
        }
    };
    // The shadow map round what the camera looks at.
    const Vector3 focus = Vector3Lerp( cam.position, cam.target, 0.5f );
    const float   radius = clampf( Vector3Distance( cam.position, cam.target ) * 0.8f + 30.0f, 40.0f, 140.0f );
    m_renderer.shadowPass( { focus.x, m_terrain.heightAt( focus.x, focus.z ), focus.z }, radius, m_light, m_time,
                           [&]()
                           {
                               m_scenery.draw( m_renderer, cam );
                               drawGolfers();
                               if ( club ) m_clubhouse.draw( m_renderer, m_golfer );
                               else
                                   for ( auto &d : m_decor ) d->draw( m_renderer );
                           } );
    benchMark( BenchMarkE::SHADOW );
    if ( !charPage ) m_scenery.reflect( m_renderer, cam, m_light, m_time, sway );
    benchMark( BenchMarkE::REFLECT );
    {
        // Water within reach of the shot but out of sight (WaterHint.h): the ring turns blue, the HUD marks it.
        const bool aiming = ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) && m_preview.size() > 1 && m_setup.m_type != ShotTypeE::PUTT &&
                            m_settings.m_assists.m_preview != PreviewE::OFF && !charPage;
        const Vector3 land = aiming ? m_preview[std::min( m_previewLand, m_preview.size() - 1 )] : Vector3{};
        waterHintUpdate( m_terrain, cam, aiming, m_play.ballPos(), land, aiming ? m_preview.back() : land );
    }
    grassRelease();   // where the grass is pressed down (Grass.h): the ball's nest, the golfer, the others' balls
    if ( m_screen != ScreenE::TITLE && m_screen != ScreenE::INTRO && !charPage )
    {
        const bool replaying = m_show.replaying() && m_screen == ScreenE::RESULT;
        grassRound( m_terrain, cam.position, replaying ? m_show.replayBall() : m_play.ballPos(),
                    showGolfer ? &m_golferAt : nullptr, m_setup.m_type == ShotTypeE::PUTT && !replaying );
        for ( int p = 0; p < m_round.m_players; ++p )
            if ( p != m_player && !m_plays[p].finished() ) grassNest( m_terrain, cam.position, m_plays[p].ballPos() );
    }
    m_renderer.begin( cam, m_light, m_time, sway );
    m_scenery.draw( m_renderer, cam );
    // On the clubhouse's terrace the hole's own furniture and animals stay away (they would stand in its knoll).
    if ( club ) m_clubhouse.draw( m_renderer, m_golfer );
    else
        for ( auto &d : m_decor ) d->draw( m_renderer );
    drawGolfers();
    // The ball, drawn larger with distance so it can be followed, and its soft shadow.
    const bool replay = m_show.replaying() && m_screen == ScreenE::RESULT;
    if ( ( m_play.ball().m_phase != BallPhaseE::HOLED || replay ) && m_screen != ScreenE::TITLE && m_screen != ScreenE::SCORECARD && !charPage )
    {
        const Vector3 b = replay ? m_show.replayBall() : m_play.ballPos();
        const float   s = clampf( Vector3Distance( cam.position, b ) / 9.0f, 1.0f, 7.0f );
        const float   teed = m_pose.m_tee && ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) ? Golfer::TeeLift : 0.0f;   // on its tee peg
        const Matrix  spin = ballRoll( b );   // a pattern rolls with the ball
        if ( replay || !joysBallHidden() )    // the squirrel may have it a moment (MiniEvents.h; the ball itself stays where it is)
        {
            const int     look = ballLookOf( m_settings, m_player );
            const Vector3 at = { b.x, b.y + ( s - 1.0f ) * BallRadius + teed, b.z };
            ballDraw( m_renderer, look, at, s, spin );
            nightBallGlow( m_renderer, at, s, look == static_cast<int>( BallLookE::GLOW ) );
            const float g = m_terrain.heightAt( b.x, b.z );
            const float hgt = b.y - g;
            Color       halo = { 34, 38, 52, 255 };
            static const bool haloAlways = std::getenv( "EVERGREEN_BALL_HALO" ) != nullptr;   // to look at it: the dark halo everywhere
            if ( haloAlways ) halo = { 34, 38, 52, 255 };
            if ( hgt < 0.5f && ( haloAlways || ballHalo( look, m_terrain.surfaceAt( b.x, b.z ), activeSeason(), m_scenery.look().m_theme, halo ) ) )
                ballDrawRim( m_renderer, at, s, halo );   // a ring round the ball where the ground is too like it
            else if ( hgt < 0.5f && ballEdge( look, m_terrain.surfaceAt( b.x, b.z ), halo ) )
            {
                // On mown grass in the sun a fine edge, 1.2 pixels (at 800 lines) however far away: it grows as the ball comes
                // down, and goes in the trees' shade (there the grass is darker than the ball anyway).
                static float s_sun = 1.0f, s_time = 0.0f;
                const bool   lit = CameraRig::sees( m_terrain, b + Vector3Normalize( m_light.m_sunDir ) * 45.0f, b + Vector3{ 0.0f, 0.1f, 0.0f } );
                const float  sun = lit ? 1.0f - clampf( weatherNow().m_dusk, 0.0f, 1.0f ) : 0.0f;
                const bool   anew = m_time < s_time || m_time > s_time + 0.5f;
                s_sun += ( sun - s_sun ) * ( anew ? 1.0f : 1.0f - std::exp( -8.0f * ( m_time - s_time ) ) );
                s_time = m_time;
                const float depth = std::max( Vector3DotProduct( at - cam.position, Vector3Normalize( cam.target - cam.position ) ), 0.5f );
                const float pixels = BallRadius * s * 800.0f / ( 2.0f * std::tan( cam.fovy * 0.5f * DegToRad ) * depth );
                const float wide = std::min( 1.2f / ( EdgeWidest * std::max( pixels, 0.5f ) ), 1.0f );
                ballDrawEdge( m_renderer, cam, at, s, halo, s_sun * wide * clampf( ( 0.5f - hgt ) / 0.25f, 0.0f, 1.0f ) );
            }
            const float r = BallRadius * s * ( 1.2f + hgt * 0.04f );
            m_renderer.draw( m_discMesh, LitModeE::DECAL, MatrixMultiply( MatrixScale( r, 1, r ), MatrixTranslate( b.x, g + 0.012f, b.z ) ),
                             { 0, 0, 0, static_cast<unsigned char>( 150 * clampf( 1.0f - hgt / 40.0f, 0.1f, 1.0f ) ) } );
        }
    }
    if ( m_round.m_players > 1 && m_screen != ScreenE::TITLE && !m_best.active() ) drawOtherBalls( cam );
    if ( showGolfer && !charPage && !replay && !m_show.photo() ) ghostDraw( m_renderer, cam, m_terrain, m_play.ballPos(), m_setup.m_type == ShotTypeE::PUTT, m_time );
    if ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) drawPreview();
    if ( m_screen == ScreenE::AIM && m_settings.m_assists.m_guideLine && !m_show.photo() && !m_launch.m_closeup && !computerTurn() ) drawGuideLine();
    if ( m_screen == ScreenE::AIM && m_puttAim.m_valid && m_setup.m_type == ShotTypeE::PUTT && !m_show.photo() && !m_launch.m_closeup && !computerTurn() )
        drawPuttAim();
    if ( ( m_screen == ScreenE::AIM || m_screen == ScreenE::SWING ) && m_setup.m_type == ShotTypeE::PUTT && m_settings.m_assists.m_slopeGrid )
        drawSlopeGrid();
    // A short, fading trail behind the ball (not near the camera, where it would be a band across the screen).
    const bool flying = m_screen == ScreenE::FLIGHT || m_best.active();
    if ( m_trail.size() > 1 && flying && m_setup.m_type != ShotTypeE::PUTT )
    {
        const int    kind = ballTrailOf( m_settings, m_player );   // the player's trail (BallLook.h; the golden one is the album's reward)
        FlightTrailS look;
        look.m_twined = kind == static_cast<int>( BallTrailE::RIBBON );
        look.m_from = m_play.shotOrigin();
        look.m_perfect = m_swing.m_pure && !m_best.active();
        const bool ribbon = ballTrailRibbon( kind, look.m_color, look.m_width, look.m_grow );
        if ( ribbon && colourAid() ) look.m_color = withAlpha( paletteColor( PaletteE::TRAIL ), std::max( static_cast<int>( look.m_color.a ), 215 ) ), look.m_width *= 1.3f;
        if ( ribbon ) flightTrail( m_renderer, m_trail, m_swing.m_frame, look );
    }
    if ( m_trail.size() > 1 && flying && m_setup.m_type != ShotTypeE::PUTT )
    {
        const size_t first = m_trail.size() > 70 ? m_trail.size() - 70 : 0;   // the glowing streak in the dark (Night.h)
        nightBallTrail( m_renderer, m_trail.data() + first, static_cast<int>( m_trail.size() - first ),
                        ballLookOf( m_settings, m_player ) == static_cast<int>( BallLookE::GLOW ) );
    }
    if ( !club && !charPage ) nightPinGlow( m_renderer, m_terrain );
    m_show.draw3D( m_renderer, m_terrain );
    m_scenery.drawWater( m_renderer );
    if ( m_screen == ScreenE::INTRO ) masterWaysDraw( m_renderer, m_terrain, m_screenTime / CameraRig::flyoverTime( m_terrain ), m_time );   // after the water: they fly over it
    m_show.lens( m_renderer, cam );
    m_renderer.end();
}

void Game::drawPreview()
{
    if ( m_preview.size() < 2 ) return;
    const Camera3D &cam = m_camera.camera();
    const bool      putt = m_setup.m_type == ShotTypeE::PUTT;
    const PreviewE  mode = m_settings.m_assists.m_preview;
    auto            dot = [&]( Vector3 p, float r, Color c )
    {
        const float s = clampf( Vector3Distance( cam.position, p ) / 25.0f, 0.4f, 6.0f );
        m_renderer.drawSoftDot( p, r * s * 1.8f, c );
    };
    if ( putt )
    {
        // The putt line: the first stretch of the roll, a soft ribbon on the grass.
        std::vector<Vector3> line;
        float                walked = 0.0f;
        const float shown = m_setup.m_favourite == FavouriteE::CALM_PUTT ? 60.0f : 2.5f;   // the calm putt sees the whole line
        for ( size_t i = 0; i < m_preview.size() && walked < shown; ++i )
        {
            if ( i > 0 ) walked += Vector3Distance( m_preview[i - 1], m_preview[i] );
            line.push_back( m_preview[i] + Vector3{ 0, 0.02f, 0 } );
        }
        if ( colourAid() ) m_renderer.drawRibbon( line.data(), static_cast<int>( line.size() ), 0.09f, { 20, 20, 20, 150 } );   // a dark edge
        m_renderer.drawRibbon( line.data(), static_cast<int>( line.size() ), 0.05f, withAlpha( paletteColor( PaletteE::PUTT_LINE ), 200 ) );
        return;
    }
    if ( mode == PreviewE::FULL )
    {
        // The flight as a row of soft beads, the roll after landing as a warm ribbon.
        std::vector<Vector3> beads;
        float                walked = 0.0f;
        for ( size_t i = 1; i < m_previewLand && i < m_preview.size(); ++i )
        {
            walked += Vector3Distance( m_preview[i - 1], m_preview[i] );
            if ( walked > 4.0f )
            {
                walked = 0.0f;
                beads.push_back( m_preview[i] );
            }
        }
        // Each bead about the same size on the screen.
        for ( const Vector3 &b : beads )
            m_renderer.drawSoftDot( b, 0.05f + Vector3Distance( cam.position, b ) * 0.0045f, withAlpha( paletteColor( PaletteE::PREVIEW_BEAD ), 200 ) );
        std::vector<Vector3> roll;
        for ( size_t i = m_previewLand; i < m_preview.size(); ++i ) roll.push_back( m_preview[i] + Vector3{ 0, 0.05f, 0 } );
        m_renderer.drawRibbon( roll.data(), static_cast<int>( roll.size() ), 0.08f, withAlpha( paletteColor( PaletteE::PREVIEW_ROLL ), 220 ), 0.004f );
        dot( m_preview.back() + Vector3{ 0, 0.05f, 0 }, 0.08f, paletteOr( PaletteE::PREVIEW_ROLL, { 255, 220, 130, 255 } ) );
    }
    if ( mode != PreviewE::OFF )
    {
        const Vector3 l = m_preview[std::min( m_previewLand, m_preview.size() - 1 )];
        const float   r = 2.0f + Vector3Distance( m_play.ballPos(), l ) * 0.02f;
        const float   w = clampf( 0.25f + Vector3Distance( cam.position, l ) * 0.004f, 0.25f, 1.6f );
        auto          height = [&]( float x, float z ) { return m_terrain.heightAt( x, z ); };
        const bool    water = waterHint().m_show;   // hidden water in reach: a blue-ish ring (WaterHint.h)
        m_renderer.drawGroundRing( l, r, w * 2.2f, withAlpha( paletteColor( water ? PaletteE::WATER_GLOW : PaletteE::RING_GLOW ), water ? 80 : 70 ), height );
        m_renderer.drawGroundRing( l, r, w, withAlpha( paletteColor( water ? PaletteE::WATER_RING : PaletteE::RING ), water ? 240 : 235 ), height );
        if ( water && colourAid() ) m_renderer.drawGroundRing( l, r * 0.55f, w, withAlpha( paletteColor( PaletteE::WATER_RING ), 240 ), height );   // water: two rings
        dot( l + Vector3{ 0, 0.05f, 0 }, 0.08f, water ? paletteOr( PaletteE::WATER_RING, { 200, 230, 255, 255 } ) : paletteOr( PaletteE::RING, { 255, 240, 200, 255 } ) );
    }
}

void Game::drawGuideLine()
{
    // Dashes of soft warm white lying on the ground from the ball to the pin, following the terrain.
    const Vector3 a = m_play.ballPos(), b = m_terrain.pin();
    const float   total = std::sqrt( ( b.x - a.x ) * ( b.x - a.x ) + ( b.z - a.z ) * ( b.z - a.z ) );
    if ( total < 3.0f ) return;
    const Vector2 d = { ( b.x - a.x ) / total, ( b.z - a.z ) / total };
    const float   dash = 2.4f, gap = 2.2f, step = 0.6f;
    for ( float s = 1.5f; s < total - 1.0f; s += dash + gap )
    {
        std::vector<Vector3> pts;
        const float          e = std::min( s + dash, total - 1.0f );
        for ( float t = s; t <= e + 0.01f; t += step )
        {
            const float x = a.x + d.x * t, z = a.z + d.y * t;
            pts.push_back( { x, m_terrain.heightAt( x, z ) + 0.07f, z } );
        }
        if ( pts.size() >= 2 && colourAid() ) m_renderer.drawRibbon( pts.data(), static_cast<int>( pts.size() ), 0.12f, { 20, 20, 20, 140 }, 0.0042f );
        if ( pts.size() >= 2 ) m_renderer.drawRibbon( pts.data(), static_cast<int>( pts.size() ), 0.07f, withAlpha( paletteColor( PaletteE::GUIDE_LINE ), 205 ), 0.0042f );
    }
}

void Game::drawPuttAim()
{
    // The aim point: a soft teal ring lying on the green and a short tick with a little pennant standing in it (the pin
    // is white and red), and a thin line on the grass from the ball to it.
    const Vector3 a = m_play.ballPos(), p = m_puttAim.m_point;
    auto          height = [&]( float x, float z ) { return m_terrain.heightAt( x, z ); };
    const Color   teal = paletteOr( PaletteE::AIM_POINT, { 70, 196, 188, 255 } );
    const float   len = std::sqrt( ( p.x - a.x ) * ( p.x - a.x ) + ( p.z - a.z ) * ( p.z - a.z ) );
    if ( len > 0.6f )
    {
        std::vector<Vector3> line;
        for ( float t = 0.25f; t <= len - 0.2f; t += 0.15f )
        {
            const float x = a.x + ( p.x - a.x ) * t / len, z = a.z + ( p.z - a.z ) * t / len;
            line.push_back( { x, height( x, z ) + 0.012f, z } );
        }
        if ( line.size() >= 2 ) m_renderer.drawRibbon( line.data(), static_cast<int>( line.size() ), 0.016f, paletteOr( PaletteE::AIM_POINT, { 210, 250, 244, 170 } ), 0.0012f, 0.3f );
    }
    m_renderer.drawGroundRing( p, 0.26f, 0.2f, paletteOr( PaletteE::AIM_POINT, { 60, 190, 180, 105 } ), height );
    m_renderer.drawGroundRing( p, 0.26f, 0.05f, paletteOr( PaletteE::AIM_POINT, { 110, 236, 224, 245 } ), height );
    m_renderer.drawGroundRing( p, 0.26f, 0.014f, { 250, 255, 252, 255 }, height );
    const float   t = static_cast<float>( GetTime() );
    const Vector3 foot = { p.x, p.y + 0.005f, p.z }, top = { p.x, p.y + 0.55f, p.z };
    const Vector3 pole[2] = { foot, top };
    m_renderer.drawRibbon( pole, 2, 0.018f, { 250, 250, 246, 240 }, 0.0015f );
    // The pennant flutters a little and points to the hole: the way the slope will take the ball.
    const Vector3 pin = m_terrain.pin();
    Vector3       n = { pin.x - p.x, 0.0f, pin.z - p.z };
    n = Vector3Length( n ) > 0.02f ? Vector3Normalize( n ) : Vector3{ 1.0f, 0.0f, 0.0f };
    const float   wave = 0.012f * std::sin( t * 3.0f );
    const Vector3 tri[3] = { top, { top.x, top.y - 0.14f, top.z }, top + n * 0.19f + Vector3{ 0.0f, -0.07f + wave, 0.0f } };
    const Color   cols[3] = { teal, teal, teal };
    m_renderer.drawGroundTriangles( tri, cols, 3 );
}

void Game::buildSlopeMap()
{
    // The green round ball and hole in colours: warm where it lies higher than the hole, blue where lower, clear at
    // the hole's own height. Built once a putt; the ground does not move.
    const Vector3 ball = m_play.ballPos(), pin = m_terrain.pin();
    m_slopeFor = ball;
    m_slopePoints.clear();
    m_slopeColors.clear();
    const Vector3 mid = Vector3Lerp( ball, pin, 0.5f );
    const float   reach = std::min( 17.0f, Vector3Distance( ball, pin ) * 0.5f + 6.0f ), cell = 0.5f;
    const int     n = static_cast<int>( std::ceil( 2.0f * reach / cell ) ) + 1;
    const float   x0 = std::floor( ( mid.x - reach ) / cell ) * cell, z0 = std::floor( ( mid.z - reach ) / cell ) * cell;
    std::vector<float> dh( n * n );
    std::vector<char>  on( n * n );
    float              most = 0.0f;
    for ( int j = 0; j < n; ++j )
        for ( int i = 0; i < n; ++i )
        {
            const float x = x0 + i * cell, z = z0 + j * cell;
            dh[j * n + i] = m_terrain.heightAt( x, z ) - pin.y;
            on[j * n + i] = m_terrain.surfaceAt( x, z ) == SurfaceE::PUTTING_GREEN;
            if ( on[j * n + i] ) most = std::max( most, std::fabs( dh[j * n + i] ) );
        }
    // Full colour at the green's largest height here, but never for less than 12 cm: a flat green stays clear.
    const float scale = 1.0f / std::max( most, 0.12f );
    auto        put = [&]( int i, int j )
    {
        const float x = x0 + i * cell, z = z0 + j * cell, h = dh[j * n + i] * scale;
        const float reachFade = clampf( ( reach - Vector2Distance( { x, z }, { mid.x, mid.z } ) ) / 2.5f, 0.0f, 1.0f );
        const float k = std::sqrt( std::min( std::fabs( h ), 1.0f ) ) * reachFade;
        Color       c = withAlpha( paletteColor( h > 0.0f ? PaletteE::SLOPE_HIGH : PaletteE::SLOPE_LOW ), 0 );
        c.a = static_cast<unsigned char>( 140.0f * k );
        m_slopePoints.push_back( { x, dh[j * n + i] + pin.y + 0.012f, z } );
        m_slopeColors.push_back( c );
    };
    for ( int j = 0; j + 1 < n; ++j )
        for ( int i = 0; i + 1 < n; ++i )
        {
            if ( !on[j * n + i] || !on[j * n + i + 1] || !on[( j + 1 ) * n + i] || !on[( j + 1 ) * n + i + 1] ) continue;
            put( i, j ), put( i, j + 1 ), put( i + 1, j + 1 );
            put( i, j ), put( i + 1, j + 1 ), put( i + 1, j );
        }
}

void Game::drawSlopeGrid()
{
    const Vector3 a = m_play.ballPos(), b = m_terrain.pin();
    if ( m_slopePoints.empty() || Vector3Distance( m_slopeFor, a ) > 0.01f ) buildSlopeMap();
    m_renderer.drawGroundTriangles( m_slopePoints.data(), m_slopeColors.data(), static_cast<int>( m_slopePoints.size() ) );
    // Arrows lying on the green that wander downhill: the steeper, the larger and the faster.
    const Vector3 mid = Vector3Lerp( a, b, 0.5f );
    const float   reach = std::min( 15.0f, Vector3Distance( a, b ) * 0.5f + 5.0f );
    const float   step = 1.35f;
    const float   x0 = std::floor( ( mid.x - reach ) / step ) * step, z0 = std::floor( ( mid.z - reach ) / step ) * step;
    std::vector<Vector3> pts;
    std::vector<Color>   cols;
    const Vector3 eye = m_renderer.cameraPosition();
    auto arrow = [&]( Vector2 p, Vector2 d, float size, float grow, float lift, Color c )
    {
        // A shaft and a head. The camera looks along the ground, which flattens what lies in its direction: there the
        // arrow is drawn longer (or, across, wider), so it reads as an arrow; its direction stays true.
        const Vector2 r = { -d.y, d.x }, view = Vector2Normalize( { p.x - eye.x, p.y - eye.z } );
        const float   high = std::max( eye.y - m_terrain.heightAt( p.x, p.y ), 0.3f );
        const float   flat = clampf( Vector2Distance( p, { eye.x, eye.z } ) / high * 0.45f, 1.0f, 3.2f );
        const float   len = size * lerpf( 1.0f, flat, std::fabs( Vector2DotProduct( d, view ) ) );
        const float   wide = size * lerpf( 1.0f, flat, std::fabs( Vector2DotProduct( r, view ) ) );
        auto          at = [&]( float along, float side )
        {
            const Vector2 q = p + d * ( along * len + ( along > 0.0f ? grow : -grow ) ) + r * ( side * wide + ( side > 0.0f ? grow : side < 0.0f ? -grow : 0.0f ) );
            pts.push_back( { q.x, m_terrain.heightAt( q.x, q.y ) + lift, q.y } );
            cols.push_back( c );
        };
        at( -1.0f, -0.13f ), at( 0.25f, -0.17f ), at( 0.25f, 0.17f );
        at( -1.0f, -0.13f ), at( 0.25f, 0.17f ), at( -1.0f, 0.13f );
        at( 0.2f, -0.52f ), at( 1.0f, 0.0f ), at( 0.2f, 0.52f );
    };
    int row = 0;
    for ( float z = z0; z <= mid.z + reach; z += step, ++row )
        for ( float x = x0 + ( row & 1 ) * step * 0.5f; x <= mid.x + reach; x += step )
        {
            if ( m_terrain.surfaceAt( x, z ) != SurfaceE::PUTTING_GREEN ) continue;
            const Vector3 n = m_terrain.normalAt( x, z );
            const float   slope = std::sqrt( n.x * n.x + n.z * n.z ) / n.y;
            if ( slope < 0.004f ) continue;   // flat: no arrow
            const Vector2 d = Vector2Normalize( { n.x, n.z } );
            const float   steep = clampf( slope / 0.05f, 0.0f, 1.0f );
            const float   t = std::fmod( m_time * ( 0.3f + 1.1f * steep ) + std::fmod( std::fabs( x * 0.37f + z * 0.71f ), 1.0f ), 1.0f );
            const Vector2 p = Vector2{ x, z } + d * ( ( t - 0.5f ) * step * 0.7f );
            if ( m_terrain.surfaceAt( p.x, p.y ) != SurfaceE::PUTTING_GREEN ) continue;
            const float   alpha = std::sin( t * Pi ) * ( 0.55f + 0.45f * steep );
            const float   size = 0.14f + 0.17f * steep;
            arrow( p, d, size, 0.025f, 0.020f, { 16, 34, 40, static_cast<unsigned char>( 130.0f * alpha ) } );
            arrow( p, d, size, 0.0f, 0.028f, { 255, 255, 255, static_cast<unsigned char>( 245.0f * alpha ) } );
        }
    m_renderer.drawGroundTriangles( pts.data(), cols.data(), static_cast<int>( pts.size() ) );
    if ( colourAid() ) drawSlopeMarks( mid, reach );
}

void Game::drawSlopeMarks( Vector3 mid, float reach )
{
    // Colour alone must not say higher or lower than the hole: a plus on the higher ground, a minus on the lower, on a
    // grid of their own (the arrows keep saying downhill).
    const float          step = 1.35f, pinY = m_terrain.pin().y;
    std::vector<Vector3> pts;
    std::vector<Color>   cols;
    const Vector3        eye = m_renderer.cameraPosition();
    auto                 bar = [&]( Vector2 p, Vector2 along, float len, float wide, Color c )
    {
        const Vector2 side = { -along.y, along.x };
        auto          at = [&]( float a, float b )
        {
            const Vector2 q = p + along * ( a * len ) + side * ( b * wide );
            pts.push_back( { q.x, m_terrain.heightAt( q.x, q.y ) + 0.03f, q.y } );
            cols.push_back( c );
        };
        at( -1, -1 ), at( 1, -1 ), at( 1, 1 );
        at( -1, -1 ), at( 1, 1 ), at( -1, 1 );
    };
    const float x0 = std::floor( ( mid.x - reach ) / step ) * step + step * 0.25f, z0 = std::floor( ( mid.z - reach ) / step ) * step + step * 0.5f;
    for ( float z = z0; z <= mid.z + reach; z += step )
        for ( float x = x0; x <= mid.x + reach; x += step )
        {
            if ( m_terrain.surfaceAt( x, z ) != SurfaceE::PUTTING_GREEN ) continue;
            const float dh = m_terrain.heightAt( x, z ) - pinY;
            if ( std::fabs( dh ) < 0.04f || Vector2Distance( { x, z }, { eye.x, eye.z } ) < 4.0f ) continue;   // none huge at the feet of the camera
            // Across and along the view, so the plus reads as a plus from the flat camera.
            const Vector2 v = Vector2Normalize( { x - eye.x, z - eye.z } ), r = { -v.y, v.x };
            const Color   dark = { 20, 24, 30, 150 }, white = { 255, 255, 255, 235 };
            for ( int pass = 0; pass < 2; ++pass )
            {
                const float grow = pass == 0 ? 0.018f : 0.0f;
                bar( { x, z }, r, 0.09f + grow, 0.023f + grow, pass == 0 ? dark : white );
                if ( dh > 0.0f ) bar( { x, z }, v, 0.18f + grow, 0.023f + grow, pass == 0 ? dark : white );
            }
        }
    m_renderer.drawGroundTriangles( pts.data(), cols.data(), static_cast<int>( pts.size() ) );
}

void Game::takeScreenshot()
{
    const float every = m_launch.m_shotEvery;
    auto        save = [&]( const std::string &name )
    {
        const int      w = GetRenderWidth(), h = GetRenderHeight();
        unsigned char *pixels = rlReadScreenPixels( w, h );
        Image          shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        ExportImage( shot, name.c_str() );
        UnloadImage( shot );
    };
    if ( !m_scriptShot.empty() )   // --script "shot NAME"
    {
        save( m_scriptShot );
        m_scriptShot.clear();
    }
    if ( m_film.active() ) m_film.frame( m_audio );
    if ( m_launch.m_screenshot.empty() || m_launch.m_shotAt < 0.0f ) return;
    if ( every > 0.0f )
    {
        if ( m_time >= m_launch.m_shotAt + every * static_cast<float>( m_shotCount ) )
        {
            std::string  name = m_launch.m_screenshot;
            const size_t dot = name.rfind( '.' );
            char         num[16];
            std::snprintf( num, sizeof( num ), "_%03d", m_shotCount );
            name.insert( dot == std::string::npos ? name.size() : dot, num );
            save( name );
            ++m_shotCount;
        }
        return;
    }
    if ( !m_shotTaken && m_time >= m_launch.m_shotAt )
    {
        save( m_launch.m_screenshot );
        m_shotTaken = true;
    }
}

}   // namespace evergreen
