/**
 * @file Config.cpp
 * @brief Settings, records, command line.
 * @author Rene Weller
 */
#include "Config.h"

#include "Platform.h"

#include <raylib.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace evergreen
{

namespace
{

std::string g_settingsDir;   ///< see setSettingsDir()

/**
 * @brief An environment variable.
 * @param[in] name  its name
 * @return its value or ""
 */
std::string envOr( const char *name )
{
    const char *v = std::getenv( name );
    return v ? v : "";
}

/** @return the settings folder */
std::filesystem::path settingsFolder()
{
    if ( !g_settingsDir.empty() ) return std::filesystem::path( std::u8string( g_settingsDir.begin(), g_settingsDir.end() ) );
    const std::string env = envOr( "EVERGREEN_SETTINGS_DIR" );
    if ( !env.empty() ) return std::filesystem::path( std::u8string( env.begin(), env.end() ) );
#if defined( __ANDROID__ )
    return std::filesystem::path( androidDataDir() );   // the app's internal storage
#elif defined( _WIN32 )
    std::filesystem::path dir = envOr( "APPDATA" );
    if ( dir.empty() ) dir = ".";
    return dir / "Evergreen";
#else
    std::filesystem::path dir = envOr( "XDG_CONFIG_HOME" );
    if ( dir.empty() ) dir = std::filesystem::path( envOr( "HOME" ) ) / ".config";
    return dir / "evergreen";
#endif
}

}   // namespace

AssistsS assistsFor( int difficulty )
{
    AssistsS a;
    switch ( difficulty )
    {
    case 0:   // easy: everything helps, a mulligan per round, the full preview with the wind in it
        a.m_windAim = true;
        a.m_mulligans = 3;
        break;
    case 2:   // hard: the club and the type are suggested, nothing else
        a.m_preview = PreviewE::LANDING;
        a.m_puttLine = false;
        a.m_slopeGrid = false;
        a.m_powerMark = false;
        a.m_autoAim = false;
        a.m_guideLine = false;
        a.m_aimOffset = false;
        a.m_puttAim = false;
        break;
    default:   // medium
        a.m_puttLine = false;
        a.m_mulligans = 1;
        break;
    }
    return a;
}

DifficultyS difficultyFor( int difficulty )
{
    DifficultyS d;
    if ( difficulty <= 0 )
        d = { 1.45f, 1.25f, 0.6f, 0.7f, 0.45f };
    else if ( difficulty >= 2 )
        d = { 0.7f, 0.85f, 1.25f, 1.2f, 0.8f };
    return d;
}

LaunchS parseCommandLine( int argc, char **argv )
{
    LaunchS o;
    auto    wrong = [&]( const std::string &what ) { if ( o.m_wrong.empty() ) o.m_wrong = what; };
    for ( int i = 1; i < argc; ++i )
    {
        const std::string a = argv[i];
        auto              next = [&]()
        {
            // "--settings-dir --mute" has lost its folder: that must not become a run in the player's own.
            if ( i + 1 < argc && std::strncmp( argv[i + 1], "--", 2 ) != 0 ) return std::string( argv[++i] );
            wrong( a + " wants a value" );
            return std::string();
        };
        auto              nextF = [&]() { return static_cast<float>( std::atof( next().c_str() ) ); };
        auto              nextI = [&]() { return std::atoi( next().c_str() ); };
        if ( a == "--help" || a == "-h" || a == "-?" || a == "/?" )
            o.m_help = true;
        else if ( a == "--version" )
            o.m_version = true;
        else if ( a == "--sim" )
            o.m_sim = true;
        else if ( a == "--check" )
            o.m_check = true;
        else if ( a == "--suite" )
            o.m_suite = next();
        else if ( a == "--seed" )
            o.m_seed = static_cast<unsigned>( std::max( 1, nextI() ) );
        else if ( a == "--skeleton" )
            o.m_skeleton = true;
        else if ( a == "--demo" )
            o.m_demo = true;
        else if ( a == "--play" )
            o.m_play = true;
        else if ( a == "--course" )
            o.m_course = nextI();
        else if ( a == "--hole" )
            o.m_hole = nextI();
        else if ( a == "--holes" )
            o.m_holes = next();
        else if ( a == "--start" )
            o.m_start = next();
        else if ( a == "--no-intro" )
            o.m_noIntro = true;
        else if ( a == "--closeup" )
            o.m_closeup = true;
        else if ( a == "--critter-closeup" )
            o.m_critterCloseup = next();
        else if ( a == "--angle" )
            o.m_closeAngle = nextF();
        else if ( a == "--dist" )
            o.m_closeDist = nextF();
        else if ( a == "--height" )
            o.m_closeHeight = nextF();
        else if ( a == "--character" )
        {
            const std::string v = next();
            if ( !v.empty() && ( v[0] < '0' || v[0] > '9' ) ) o.m_characterId = v;
            else o.m_character = std::atoi( v.c_str() );
        }
        else if ( a == "--difficulty" )
            o.m_difficulty = nextI();
        else if ( a == "--windowed" )
            o.m_display = 0;
        else if ( a == "--fullscreen" )
            o.m_display = 1;
        else if ( a == "--quit-after" )
            o.m_quitAfter = nextF();
        else if ( a == "--shot-at" )
            o.m_shotAt = nextF();
        else if ( a == "--shot-every" )
            o.m_shotEvery = nextF();
        else if ( a == "--screenshot" )
            o.m_screenshot = next();
        else if ( a == "--film" )
            o.m_film = next();
        else if ( a == "--script" )
            o.m_script = next();
        else if ( a == "--mute" )
            o.m_mute = true;
        else if ( a == "--audio-test" )
            o.m_audioTest = next();
        else if ( a == "--out" )
            o.m_out = next();
        else if ( a == "--debug" )
            o.m_debug = true;
        else if ( a == "--demo-speed" )
            o.m_demoSpeed = std::max( 1, nextI() );
        else if ( a == "--soak" )
            o.m_soak = o.m_demo = true;
        else if ( a == "--bench" )
            o.m_bench = true;
        else if ( a == "--graphics" )
            o.m_graphics = nextI();
        else if ( a == "--lang" )
            o.m_language = next() == "en" ? 1 : 0;
        else if ( a == "--settings-dir" )
        {
            o.m_settingsDir = next();
            if ( o.m_settingsDir.empty() ) wrong( a + " wants a folder" );
        }
        else if ( a == "--title" )
            o.m_title = "1";
        else if ( a == "--pose" )
            o.m_posePhase = nextF();
        else if ( a == "--touch" )
            o.m_touch = true;
        else if ( a == "--safe-inset" )
        {
            std::string t = next();
            std::replace( t.begin(), t.end(), ',', ' ' );
            std::istringstream is( t );
            is >> o.m_inset[0] >> o.m_inset[1] >> o.m_inset[2] >> o.m_inset[3];
        }
        else if ( a == "--ui-scale" )
            o.m_uiScale = nextF();
        else if ( a == "--shader-check" )
            o.m_shaderCheck = true;
        else if ( a == "--glsl" )
            o.m_glsl = next();
        else if ( a == "--putt" )
            o.m_putt = true;
        else if ( a == "--chip" )
            o.m_chip = true;
        else if ( a == "--react" )
            o.m_react = nextI();
        else if ( a == "--outfit" )
            o.m_outfit = nextI();
        else if ( a == "--page" )
            o.m_page = next();
        else if ( a == "--players" )
            o.m_players = std::clamp( nextI(), 1, 4 );
        else if ( a == "--show" )
            o.m_show = next();
        else if ( a == "--cam" )
            o.m_cam = next();
        else if ( a == "--weather" )
            o.m_weather = nextI();
        else if ( a == "--season" )
            o.m_season = nextI();
        else if ( a == "--daily-date" )
            o.m_dailyDate = next();
        else if ( a == "--xmas" )
            o.m_xmas = nextI();
        else if ( a == "--feast" )
            o.m_feast = next();
        else if ( a == "--aim-offset" )
            o.m_aimOffset = nextF();
        else if ( a == "--meter" )
            o.m_meterPower = nextF();
        else if ( a == "--meter-set" )
            o.m_meterFalling = true;
        else if ( a == "--scorecard" )
            o.m_scorecard = true;
        else if ( a == "--size" )
        {
            std::istringstream s( next() );
            char               x = 0;
            s >> o.m_width >> x >> o.m_height;
        }
        else
            wrong( "unknown option \"" + a + "\"" );
    }
    return o;
}

void setSettingsDir( const std::string &dir )
{
    g_settingsDir = dir;
}

std::string dataDir()
{
    const std::u8string u = settingsFolder().u8string();
    return std::string( u.begin(), u.end() );
}

bool settingsDirOverridden()
{
    return !g_settingsDir.empty() || !envOr( "EVERGREEN_SETTINGS_DIR" ).empty();
}

bool loadSettings( SettingsS &s )
{
    std::ifstream in( settingsFolder() / "settings.ini" );
    if ( !in ) return false;
    readSettings( in, s );
    return true;
}

void readSettings( std::istream &in, SettingsS &s )
{
    // The assists added after the first files were written: a file without their key takes them from its difficulty's
    // preset, not from the struct (an older file on hard must not switch on the guide line).
    bool        seen[5] = {};
    const char *later[5] = { "assist_pin_beacon", "assist_edge_arrow", "assist_guide_line", "assist_aim_offset", "assist_putt_aim" };
    int         keys = 0;   // how many actions' keys the file knows
    std::string line;
    while ( std::getline( in, line ) )
    {
        if ( !line.empty() && line.back() == '\r' ) line.pop_back();
        const size_t eq = line.find( '=' );
        if ( eq == std::string::npos ) continue;
        const std::string key = line.substr( 0, eq ), value = line.substr( eq + 1 );
        const float       v = static_cast<float>( std::atof( value.c_str() ) );
        const int         n = static_cast<int>( v );
        if ( key == "language" ) s.m_language = std::clamp( n, 0, 1 );
        if ( key == "difficulty" ) s.m_difficulty = std::clamp( n, 0, 2 );
        if ( key == "character" ) s.m_character = std::max( 0, n );
        if ( key == "course" ) s.m_course = std::max( 0, n );
        if ( key == "mode" ) s.m_mode = std::max( 0, n );
        if ( key == "volume" ) s.m_volume = std::clamp( v, 0.0f, 1.0f );
        if ( key == "music" ) s.m_music = v != 0.0f;
        if ( key == "musicvolume" ) s.m_musicVolume = std::clamp( v, 0.0f, 1.0f );
        if ( key == "effectsvolume" ) s.m_effectsVolume = std::clamp( v, 0.0f, 1.0f );
        if ( key == "ambiencevolume" ) s.m_ambienceVolume = std::clamp( v, 0.0f, 1.0f );
        if ( key == "voices" ) s.m_voices = v != 0.0f;
        if ( key == "voicevolume" ) s.m_voiceVolume = std::clamp( v, 0.0f, 1.0f );
        if ( key == "musicsynth" ) s.m_musicSynth = v != 0.0f;
        if ( key == "fullscreen" ) s.m_fullscreen = v != 0.0f;
        if ( key == "window_width" ) s.m_windowWidth = std::clamp( n, 640, 7680 );
        if ( key == "window_height" ) s.m_windowHeight = std::clamp( n, 400, 4320 );
        if ( key == "graphics" ) s.m_graphics = std::clamp( n, 0, 2 ), s.m_graphicsAuto = false;   // a file from before 0.9 has no "graphics_auto": it stays as it was
        if ( key == "graphics_auto" ) s.m_graphicsAuto = n != 0;
        if ( key == "show_fps" ) s.m_showFps = v != 0.0f;
        if ( key == "fps_cap" ) s.m_fpsCap = n == 30 || n == 60 ? n : 0;
        if ( key == "flyover" ) s.m_flyover = v != 0.0f;
        if ( key == "color_blind" ) s.m_colorBlind = std::clamp( n, 0, 2 );
        if ( key == "text_size" ) s.m_textSize = std::clamp( n, 0, 2 );
        if ( key == "hud_style" ) s.m_hudStyle = std::clamp( n, 0, 1 );
        if ( key == "touch_mirror" ) s.m_touchMirror = v != 0.0f;
        if ( key.size() == 5 && key.compare( 0, 4, "left" ) == 0 && key[4] >= '0' && key[4] <= '3' ) s.m_leftHanded[key[4] - '0'] = v != 0.0f;
        if ( key == "vibration" ) s.m_vibration = v != 0.0f;
        if ( key == "swing_mode" ) s.m_swingMode = std::clamp( n, 0, 2 );
        if ( key == "swing_impact" ) s.m_swingImpact = std::clamp( n, 0, 2 );
        if ( key.compare( 0, 4, "key_" ) == 0 || key.compare( 0, 4, "pad_" ) == 0 )
        {
            const int a = std::atoi( key.c_str() + 4 );
            if ( a >= 0 && a < static_cast<int>( ActionE::COUNT ) )
            {
                if ( key[0] == 'k' ) keys = std::max( keys, a + 1 );
                if ( key[0] == 'k' ) s.m_bind.m_key[a] = std::clamp( n, 0, 400 );
                else s.m_bind.m_pad[a] = std::clamp( n, 0, 17 );
            }
        }
        if ( key == "players" ) s.m_players = std::clamp( n, 1, 4 );
        if ( key == "team_mode" ) s.m_teamMode = std::clamp( n, 0, 2 );
        if ( key == "team_split" ) s.m_teamSplit = v != 0.0f;
        if ( key == "team_partner" ) s.m_teamPartner = std::max( 0, n );
        if ( key == "tee_mood" ) s.m_teeMood = std::clamp( n, -1, 4 );
        if ( key == "weather" ) s.m_weather = std::clamp( n, -1, 6 );
        if ( key == "season" ) s.m_season = std::clamp( n, -1, 3 );
        if ( key == "xmas" ) s.m_xmas = std::clamp( n, 0, 2 );
        if ( key == "feast_auto" ) s.m_feastAuto = std::clamp( n, 0, 1 );
        if ( key == "feast_pick" ) s.m_feastPick = std::clamp( n, 0, 15 );
        if ( key == "feast_birth_day" ) s.m_birthDay = std::clamp( n, 0, 31 );
        if ( key == "feast_birth_month" ) s.m_birthMonth = std::clamp( n, 0, 12 );
        if ( key == "practice" ) s.m_practice = v != 0.0f;
        if ( key == "tutorial_seen" ) s.m_tutorialSeen = v != 0.0f;
        if ( key.compare( 0, 11, "player_char" ) == 0 && key.size() == 12 && key[11] >= '0' && key[11] <= '3' )
            s.m_playerChar[key[11] - '0'] = std::max( 0, n );
        if ( key == "assist_gimmies_on" ) s.m_assists.m_gimmies = v != 0.0f;
        if ( key == "assist_stroke_limit" ) s.m_assists.m_strokeLimit = v != 0.0f;
        if ( key.compare( 0, 4, "ach:" ) == 0 ) s.m_achieved.insert( key.substr( 4 ) );
        if ( key.compare( 0, 5, "disc:" ) == 0 ) s.m_discovered.insert( key.substr( 5 ) );
        if ( key.compare( 0, 7, "outfit:" ) == 0 ) s.m_outfits[key.substr( 7 )] = std::max( 0, n );
        if ( key.compare( 0, 10, "companion:" ) == 0 ) s.m_companions[key.substr( 10 )] = std::clamp( n, 0, 63 );
        if ( key.size() == 7 && key.compare( 0, 6, "custom" ) == 0 && key[6] >= '0' && key[6] <= '3' ) s.m_custom[key[6] - '0'] = value;
        if ( key == "golden_trail" ) s.m_goldenTrail = v != 0.0f;
        if ( key.size() == 5 && key.compare( 0, 4, "ball" ) == 0 && key[4] >= '0' && key[4] <= '3' ) s.m_ball[key[4] - '0'] = std::clamp( n, 0, 63 );
        if ( key.size() == 6 && key.compare( 0, 5, "trail" ) == 0 && key[5] >= '0' && key[5] <= '3' ) s.m_trail[key[5] - '0'] = std::clamp( n, 0, 63 );
        if ( key == "surprises" ) s.m_surprises = v != 0.0f;
        if ( key == "crowd_show" ) s.m_crowd = std::clamp( static_cast<int>( v ), 0, 2 );
        if ( key == "ghost" ) s.m_ghost = v != 0.0f;
        if ( key == "share_name" ) s.m_shareName = value.substr( 0, 64 );
        if ( key == "share_id" ) s.m_shareId = std::clamp( n, 0, 0xFFFFFF );
        if ( key == "best_shots" ) s.m_bestShots = v != 0.0f;
        AssistsS &as = s.m_assists;
        if ( key == "assist_auto_club" ) as.m_autoClub = v != 0.0f;
        if ( key == "assist_auto_type" ) as.m_autoShotType = v != 0.0f;
        if ( key == "assist_preview" ) as.m_preview = static_cast<PreviewE>( std::clamp( n, 0, 2 ) );
        if ( key == "assist_wind_aim" ) as.m_windAim = v != 0.0f;
        if ( key == "assist_putt_line" ) as.m_puttLine = v != 0.0f;
        if ( key == "assist_slope_grid" ) as.m_slopeGrid = v != 0.0f;
        if ( key == "assist_power_mark" ) as.m_powerMark = v != 0.0f;
        if ( key == "assist_auto_aim" ) as.m_autoAim = v != 0.0f;
        if ( key == "assist_mulligans" ) as.m_mulligans = std::clamp( n, 0, 9 );
        if ( key == "assist_pin_beacon" ) as.m_pinBeacon = v != 0.0f;
        if ( key == "assist_edge_arrow" ) as.m_edgeArrow = v != 0.0f;
        if ( key == "assist_guide_line" ) as.m_guideLine = v != 0.0f;
        if ( key == "assist_aim_offset" ) as.m_aimOffset = v != 0.0f;
        if ( key == "assist_putt_aim" ) as.m_puttAim = v != 0.0f;
        if ( key == "assist_two_click" ) as.m_twoClick = v != 0.0f;
        if ( key.compare( 0, 5, "best:" ) == 0 ) s.m_best[key.substr( 5 )] = n;
        if ( key.compare( 0, 5, "stat:" ) == 0 ) s.m_stats[key.substr( 5 )] = v;
        for ( int i = 0; i < 5; ++i ) seen[i] |= key == later[i];
    }
    const AssistsS preset = assistsFor( s.m_difficulty );
    AssistsS      &as = s.m_assists;
    if ( !seen[0] ) as.m_pinBeacon = preset.m_pinBeacon;
    if ( !seen[1] ) as.m_edgeArrow = preset.m_edgeArrow;
    if ( !seen[2] ) as.m_guideLine = preset.m_guideLine;
    if ( !seen[3] ) as.m_aimOffset = preset.m_aimOffset;
    if ( !seen[4] ) as.m_puttAim = preset.m_puttAim;
    // An action newer than the file has no key when the player gave its key to something else.
    for ( int a = keys; keys > 0 && a < static_cast<int>( ActionE::COUNT ); ++a )
        for ( int b = 0; b < keys; ++b )
            if ( s.m_bind.m_key[b] == s.m_bind.m_key[a] ) s.m_bind.m_key[a] = 0;
}

bool saveSettings( const SettingsS &s )
{
    const std::filesystem::path dir = settingsFolder();
    std::error_code             ec;
    std::filesystem::create_directories( dir, ec );
    // Beside it first, then renamed over it: a crash or a full disk in between leaves the old file whole.
    const std::filesystem::path tmp = dir / "settings.ini.tmp";
    {
        std::ofstream out( tmp );
        if ( !out ) return false;
        writeSettings( out, s );
        out.close();
        if ( out.fail() ) return false;
    }
    std::filesystem::rename( tmp, dir / "settings.ini", ec );
    return !ec;
}

void writeSettings( std::ostream &out, const SettingsS &s )
{
    out << "language=" << s.m_language << "\n";
    out << "difficulty=" << s.m_difficulty << "\n";
    out << "character=" << s.m_character << "\n";
    out << "course=" << s.m_course << "\n";
    out << "mode=" << s.m_mode << "\n";
    out << "volume=" << s.m_volume << "\n";
    out << "music=" << ( s.m_music ? 1 : 0 ) << "\n";
    out << "musicvolume=" << s.m_musicVolume << "\n";
    out << "effectsvolume=" << s.m_effectsVolume << "\n";
    out << "ambiencevolume=" << s.m_ambienceVolume << "\n";
    out << "voices=" << ( s.m_voices ? 1 : 0 ) << "\n";
    out << "voicevolume=" << s.m_voiceVolume << "\n";
    out << "musicsynth=" << ( s.m_musicSynth ? 1 : 0 ) << "\n";
    out << "fullscreen=" << ( s.m_fullscreen ? 1 : 0 ) << "\n";
    out << "window_width=" << s.m_windowWidth << "\n";
    out << "window_height=" << s.m_windowHeight << "\n";
    out << "graphics=" << s.m_graphics << "\n";
    out << "graphics_auto=" << ( s.m_graphicsAuto ? 1 : 0 ) << "\n";
    out << "show_fps=" << ( s.m_showFps ? 1 : 0 ) << "\n";
    out << "fps_cap=" << s.m_fpsCap << "\n";
    out << "flyover=" << ( s.m_flyover ? 1 : 0 ) << "\n";
    out << "color_blind=" << s.m_colorBlind << "\n";
    out << "text_size=" << s.m_textSize << "\n";
    out << "hud_style=" << s.m_hudStyle << "\n";
    out << "touch_mirror=" << ( s.m_touchMirror ? 1 : 0 ) << "\n";
    for ( int i = 0; i < 4; ++i ) out << "left" << i << "=" << ( s.m_leftHanded[i] ? 1 : 0 ) << "\n";
    out << "vibration=" << ( s.m_vibration ? 1 : 0 ) << "\n";
    out << "swing_mode=" << s.m_swingMode << "\n";
    out << "swing_impact=" << s.m_swingImpact << "\n";
    for ( int i = 0; i < static_cast<int>( ActionE::COUNT ); ++i )
        out << "key_" << i << "=" << s.m_bind.m_key[i] << "\n" << "pad_" << i << "=" << s.m_bind.m_pad[i] << "\n";
    out << "players=" << s.m_players << "\n";
    for ( int i = 0; i < 4; ++i ) out << "player_char" << i << "=" << s.m_playerChar[i] << "\n";
    out << "team_mode=" << s.m_teamMode << "\n";
    out << "team_split=" << ( s.m_teamSplit ? 1 : 0 ) << "\n";
    out << "team_partner=" << s.m_teamPartner << "\n";
    out << "tee_mood=" << s.m_teeMood << "\n";
    out << "weather=" << s.m_weather << "\n";
    out << "season=" << s.m_season << "\n";
    out << "xmas=" << s.m_xmas << "\n";
    out << "feast_auto=" << s.m_feastAuto << "\n";
    out << "feast_pick=" << s.m_feastPick << "\n";
    out << "feast_birth_day=" << s.m_birthDay << "\n";
    out << "feast_birth_month=" << s.m_birthMonth << "\n";
    out << "practice=" << ( s.m_practice ? 1 : 0 ) << "\n";
    out << "tutorial_seen=" << ( s.m_tutorialSeen ? 1 : 0 ) << "\n";
    out << "assist_gimmies_on=" << ( s.m_assists.m_gimmies ? 1 : 0 ) << "\n";
    out << "assist_stroke_limit=" << ( s.m_assists.m_strokeLimit ? 1 : 0 ) << "\n";
    for ( const std::string &id : s.m_achieved ) out << "ach:" << id << "=1\n";
    for ( const std::string &id : s.m_discovered ) out << "disc:" << id << "=1\n";
    for ( const auto &[id, o] : s.m_outfits ) out << "outfit:" << id << "=" << o << "\n";
    for ( const auto &[id, c] : s.m_companions ) out << "companion:" << id << "=" << c << "\n";
    for ( int i = 0; i < 4; ++i )
        if ( !s.m_custom[i].empty() ) out << "custom" << i << "=" << s.m_custom[i] << "\n";
    out << "golden_trail=" << ( s.m_goldenTrail ? 1 : 0 ) << "\n";
    for ( int i = 0; i < 4; ++i ) out << "ball" << i << "=" << s.m_ball[i] << "\n" << "trail" << i << "=" << s.m_trail[i] << "\n";
    out << "surprises=" << ( s.m_surprises ? 1 : 0 ) << "\n";
    out << "crowd_show=" << s.m_crowd << "\n";
    out << "ghost=" << ( s.m_ghost ? 1 : 0 ) << "\n";
    if ( !s.m_shareName.empty() ) out << "share_name=" << s.m_shareName << "\n";
    if ( s.m_shareId > 0 ) out << "share_id=" << s.m_shareId << "\n";
    out << "best_shots=" << ( s.m_bestShots ? 1 : 0 ) << "\n";
    const AssistsS &as = s.m_assists;
    out << "assist_auto_club=" << ( as.m_autoClub ? 1 : 0 ) << "\n";
    out << "assist_auto_type=" << ( as.m_autoShotType ? 1 : 0 ) << "\n";
    out << "assist_preview=" << static_cast<int>( as.m_preview ) << "\n";
    out << "assist_wind_aim=" << ( as.m_windAim ? 1 : 0 ) << "\n";
    out << "assist_putt_line=" << ( as.m_puttLine ? 1 : 0 ) << "\n";
    out << "assist_slope_grid=" << ( as.m_slopeGrid ? 1 : 0 ) << "\n";
    out << "assist_power_mark=" << ( as.m_powerMark ? 1 : 0 ) << "\n";
    out << "assist_auto_aim=" << ( as.m_autoAim ? 1 : 0 ) << "\n";
    out << "assist_mulligans=" << as.m_mulligans << "\n";
    out << "assist_pin_beacon=" << ( as.m_pinBeacon ? 1 : 0 ) << "\n";
    out << "assist_edge_arrow=" << ( as.m_edgeArrow ? 1 : 0 ) << "\n";
    out << "assist_guide_line=" << ( as.m_guideLine ? 1 : 0 ) << "\n";
    out << "assist_aim_offset=" << ( as.m_aimOffset ? 1 : 0 ) << "\n";
    out << "assist_putt_aim=" << ( as.m_puttAim ? 1 : 0 ) << "\n";
    out << "assist_two_click=" << ( as.m_twoClick ? 1 : 0 ) << "\n";
    for ( const auto &[key, value] : s.m_best ) out << "best:" << key << "=" << value << "\n";
    for ( const auto &[key, value] : s.m_stats ) out << "stat:" << key << "=" << value << "\n";
}

bool runningOnSteamDeck()
{
#ifdef _WIN32
    return false;
#else
    if ( envOr( "SteamDeck" ) == "1" || !envOr( "GAMESCOPE_WAYLAND_DISPLAY" ).empty() ) return true;
    std::ifstream board( "/sys/devices/virtual/dmi/id/board_vendor" );
    std::string   vendor;
    std::getline( board, vendor );
    std::ifstream product( "/sys/devices/virtual/dmi/id/product_name" );
    std::string   name;
    std::getline( product, name );
    return vendor.find( "Valve" ) != std::string::npos && ( name == "Jupiter" || name == "Galileo" );
#endif
}

std::string assetsDir()
{
#if defined( __ANDROID__ )
    return "assets";   // inside the APK: assets/assets/... (tools/build_android.ps1), read through the asset manager
#endif
    const std::string beside = std::string( GetApplicationDirectory() ) + "assets";
    if ( DirectoryExists( beside.c_str() ) ) return beside;
#ifdef EVERGREEN_ROOT
    return std::string( EVERGREEN_ROOT ) + "/assets";
#else
    return "assets";
#endif
}

}   // namespace evergreen
