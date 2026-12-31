/**
 * @file Config.h
 * @brief Settings and records (kept between runs), the command line, where the assets and the settings are.
 *
 * The settings live in their own folder "Evergreen" (%APPDATA%\Evergreen on Windows, ~/.config/evergreen elsewhere).
 * Tests and screenshot runs point it elsewhere with --settings-dir PATH or the environment variable
 * EVERGREEN_SETTINGS_DIR, so the player's own settings are never touched.
 *
 * @author Rene Weller
 */
#pragma once

#include "Input.h"

#include <iosfwd>
#include <map>
#include <set>
#include <string>

namespace evergreen
{

/** @brief How the trajectory preview shows a shot. */
enum class PreviewE : int
{
    OFF = 0,       ///< nothing
    LANDING = 1,   ///< only the landing circle
    FULL = 2       ///< the arc, the landing point and the roll
};

/**
 * @brief The player's assists, each switchable on its own (PLAN section 2a). A difficulty presets them
 *        (assistsFor()); the options page may change each one afterwards. The shot code, the HUD and the autopilot read
 *        this one struct.
 */
struct AssistsS
{
    bool     m_autoClub = true;          ///< the best club for distance, lie and wind is chosen when a shot is set up
    bool     m_autoShotType = true;      ///< the shot type (chip, putt, punch ...) is chosen from the lie
    PreviewE m_preview = PreviewE::FULL; ///< trajectory preview
    bool     m_windAim = false;          ///< the preview and the auto aim include the wind's drift
    bool     m_puttLine = true;          ///< a preview line for the first metres of a putt
    bool     m_slopeGrid = true;         ///< the green's slope grid with wandering dots
    bool     m_powerMark = true;         ///< a mark on the meter where the recommended power is
    bool     m_autoAim = true;           ///< aims at the best line when a shot is set up (the autopilot's plan for the
                                         ///< player's character: line, club, shot)
    int      m_mulligans = 0;            ///< take-backs per round and player (the last shot is played again)
    bool     m_twoClick = false;         ///< the swing needs two clicks: power, then the accuracy is automatic
    bool     m_gimmies = false;          ///< putts inside half a metre are given
    bool     m_strokeLimit = true;       ///< a hole is picked up at three times par (kindly)
    bool     m_pinBeacon = true;         ///< a light column and flag over the hole, seen through trees and hills
    bool     m_edgeArrow = true;         ///< an arrow at the screen's edge pointing to the pin when it is out of view
    bool     m_guideLine = true;         ///< a dashed line on the ground from the ball to the pin while aiming
    bool     m_aimOffset = true;         ///< a read-out of how far the aim passes left or right of the pin
    bool     m_puttAim = true;           ///< a putt's aim point: where to aim on the green so the slope brings the ball
                                         ///< to the hole at the power mark
};

/** @brief What a difficulty changes besides the assists. */
struct DifficultyS
{
    float m_window = 1.0f;      ///< the accuracy window's width (factor)
    float m_meterTime = 1.0f;   ///< seconds the meter takes from 0 to full power
    float m_wind = 1.0f;        ///< the holes' wind (factor)
    float m_rough = 1.0f;       ///< how much the rough and the bunkers cost (factor on their penalties)
    float m_rivalSkill = 0.6f;  ///< computer rivals' skill 0..1 (for the rivals agent)
};

/**
 * @param[in] difficulty  0 easy, 1 medium, 2 hard
 * @return its preset assists
 */
AssistsS assistsFor( int difficulty );

/**
 * @param[in] difficulty  0 easy, 1 medium, 2 hard
 * @return what it changes
 */
DifficultyS difficultyFor( int difficulty );

/** @brief What is kept between runs. */
struct SettingsS
{
    int   m_language = 0;                ///< 0 Deutsch, 1 English
    int   m_difficulty = 1;              ///< 0 easy, 1 normal, 2 hard (window width, guides)
    int   m_character = 0;               ///< the golfer chosen last (index into the character registry)
    int   m_course = 0;                  ///< the course chosen last
    int   m_mode = 0;                    ///< the game mode chosen last
    float m_volume = 0.8f;               ///< master volume 0..1
    bool  m_music = true;                ///< menu music
    float m_musicVolume = 0.8f;          ///< the mixer: music 0..1 (times the master volume)
    float m_effectsVolume = 1.0f;        ///< the mixer: shots, bounces, reactions, UI 0..1
    float m_ambienceVolume = 1.0f;       ///< the mixer: birds, wind, water 0..1
    bool  m_voices = true;               ///< the announcer and the golfers speak
    float m_voiceVolume = 1.0f;          ///< the mixer: the spoken lines 0..1
    bool  m_musicSynth = false;          ///< always the synthesized music, not the generated pieces
    bool  m_fullscreen = false;          ///< display mode
    int   m_windowWidth = 1280;          ///< window size
    int   m_windowHeight = 800;          ///< window size
    int   m_graphics = 2;                ///< 0 low, 1 medium, 2 high
    bool  m_graphicsAuto = true;         ///< nobody chose it: guessed at the first start, lowered when it is too slow (GraphicsAuto.h)
    bool  m_showFps = false;             ///< frames per second in a corner
    int   m_fpsCap = 0;                  ///< the frame rate's cap: 0 the machine's own (phones 30 or 60 by their GPU), 30, 60
    bool  m_flyover = true;              ///< the hole's flyover at its start
    int   m_colorBlind = 0;              ///< VisionE (Palette.h): 0 off, 1 red-green, 2 blue-yellow (key color_blind)
    int   m_textSize = 0;                ///< 0 normal, 1 large, 2 very large (HUD and menus; this device's own)
    int   m_hudStyle = 0;                ///< the display while playing: 0 slim (HudSlim.cpp), 1 detailed, the panels of 0.7 (key hud_style)
    bool  m_leftHanded[4] = {};          ///< each player's golfer swings left-handed (keys left0..left3)
    bool  m_touchMirror = false;         ///< the touch controls and the swing meter on the other side (this device's own)
    bool  m_vibration = true;            ///< the gamepad rumbles
    int   m_swingMode = 0;               ///< SwingModeE (SwingStick.h): 0 clicks, 1 drawn, 2 drawn with the left stick (key swing_mode, this device's own)
    int   m_swingImpact = 0;             ///< ImpactLevelE (Impact.h): 0 full, 1 gentle, 2 off as in 0.7 (key swing_impact)
    BindingsS m_bind = defaultBindings();   ///< the keys and gamepad buttons of the actions
    int   m_players = 1;                 ///< hot-seat players 1..4
    int   m_playerChar[4] = { 0, 1, 2, 3 };   ///< each player's character (index into the registry)
    int   m_playerOutfit[4] = { -1, -1, -1, -1 };   ///< hot seat, players 2-4: -1 automatic (see playerOutfit()), else an outfit; not saved
    int   m_teamMode = 0;                ///< how a free round is played: TeamModeE (TeamPlay.h; key team_mode), 0 everybody for themselves
    bool  m_teamSplit = false;           ///< four players: two teams of two instead of one team (key team_split)
    int   m_teamPartner = 1;             ///< who partners somebody playing alone (index into the registry; key team_partner)
    int   m_teeMood = -1;                ///< tee time: -1 the course's own, else MoodE 0 morning .. 3 evening
    int   m_weather = -1;                ///< weather: -1 as the course likes (per round), else WeatherE (Weather.h)
    int   m_season = -1;                 ///< season: -1 the course's own look, else SeasonE 0 spring .. 3 winter (Season.h)
    int   m_xmas = 0;                    ///< Christmas time: 0 by the date (20 Dec - 6 Jan), 1 on, 2 off (Xmas.h)
    int   m_feastAuto = 0;               ///< the other feasts: 0 by the date, 1 off (Feasts.h; key feast_auto)
    int   m_feastPick = 0;               ///< a feast switched on by hand: 0 none, else FeastE + 1 (key feast_pick)
    int   m_birthDay = 0;                ///< the player's birthday, 1..31 (0: not told; key feast_birth_day)
    int   m_birthMonth = 0;              ///< ... its month, 1..12 (0: not told; key feast_birth_month)
    bool  m_practice = false;            ///< a practice round: no records, a hole may be restarted
    bool  m_tutorialSeen = false;        ///< the short how-to was shown once
    AssistsS m_assists = assistsFor( 1 );   ///< the assists (preset by the difficulty, then changed by the player)
    std::map<std::string, int>   m_best;    ///< best scores, by "course:<id>:<holes>" or "hole:<course>:<n>"
    std::map<std::string, float> m_stats;   ///< counters, by name
    std::set<std::string>        m_achieved;    ///< ids of the achievements unlocked (Achievements.h)
    std::set<std::string>        m_discovered;  ///< ids of the album entries found (Album.h)
    std::map<std::string, int>   m_outfits;     ///< the outfit each character wears, by its id ("outfit:<id>")
    std::map<std::string, int>   m_companions;  ///< the companion each character walks with, by its id ("companion:<id>",
                                                ///< CompanionE; Companion.h)
    std::string m_custom[4];                    ///< the custom golfers made in the editor (keys custom0..custom3, the
                                                ///< compact form of CharacterEditor.h; empty: the slot is free)
    bool        m_goldenTrail = false;          ///< the golden ball trail (album reward; golden_trail): switched on when earned, or in the album
    int         m_ball[4] = { 0, 0, 0, 0 };     ///< each player's ball look (BallLook.h BallLookE; keys ball0..ball3)
    int         m_trail[4] = { 1, 1, 1, 1 };    ///< each player's ball trail (BallTrailE, 1 the soft one; keys trail0..trail3)
    bool        m_ghost = true;                 ///< "Geist": the best round's ball flies along, translucent (GhostPlay.h; key ghost)
    std::string m_shareName;                    ///< the name that goes with the ghosts sent to friends (GhostShare.h; empty: the golfer's; key share_name)
    int         m_shareId = 0;                  ///< the player's number in those files, drawn once (key share_id)
    bool        m_bestShots = true;             ///< the card offers the round's best shots to look at again (Highlights.h; key best_shots)
    bool        m_surprises = true;             ///< "Kleine Überraschungen": the rare little animal moments while aiming (MiniEvents.h; key surprises)
    int         m_crowd = 0;                    ///< "Zuschauer": CrowdShowE (Crowd.h; key crowd_show), 0 in tournaments and matches, 1 always, 2 off

    /**
     * @brief Counts for the statistics.
     * @param[in] what  the counter
     * @param[in] by    how much
     */
    void count( const std::string &what, float by = 1.0f ) { m_stats[what] += by; }
};

/** @brief What the command line asks for. */
struct LaunchS
{
    bool        m_help = false;         ///< --help, -h: the list of options, nothing else (CommandLine.h)
    bool        m_version = false;      ///< --version
    std::string m_wrong;                ///< the first thing wrong with the command line: an unknown option, a missing value ("": none)
    bool        m_sim = false;          ///< --sim: the checks without a window
    bool        m_check = false;        ///< --check: fail on bad numbers
    std::string m_suite;                ///< --suite NAME: one sim suite (physics, holes, settings ...); empty: all
    unsigned    m_seed = 1;             ///< --seed N: the round's wind and the computer's errors
    bool        m_skeleton = false;     ///< --skeleton: print the rig and the clips
    bool        m_demo = false;         ///< --demo: the computer plays a round
    bool        m_play = false;         ///< --play: straight into a round
    int         m_course = -1;          ///< --course N (0-based)
    int         m_hole = -1;            ///< --hole N (1-based): start at this hole
    std::string m_holes;                ///< --holes 3|9|9b|18: the round's length (3, front 9, back 9, 18 holes)
    std::string m_start;                ///< --start tee|approach|green: where the ball lies at the hole's start
    bool        m_noIntro = false;      ///< --no-intro: no flyover at the hole's start
    bool        m_closeup = false;      ///< --closeup: the camera close beside the golfer (to look at the swing)
    float       m_closeDist = 3.4f;     ///< --dist D: the closeup's distance (m)
    float       m_closeHeight = 0.95f;  ///< --height H: the height the closeup looks at (m)
    float       m_closeAngle = 180.0f;  ///< --angle A: from where the closeup looks (0 behind the golfer, 90 from the target side, 180 face-on, 270 down the line)
    std::string m_critterCloseup;       ///< --critter-closeup KIND: the camera 2 m from one animal (squirrel, sparrow ...)
    int         m_character = -1;       ///< --character N
    std::string m_characterId;          ///< --character custom0..custom3: a custom golfer (a random one for this run when the slot is free)
    int         m_difficulty = -1;      ///< --difficulty N (0 easy .. 2 hard)
    int         m_width = 0;            ///< --size WxH
    int         m_height = 0;           ///< --size WxH
    int         m_display = -1;         ///< --windowed (0) / --fullscreen (1)
    float       m_quitAfter = 0.0f;     ///< --quit-after S
    std::string m_script;               ///< --script FILE|"COMMANDS": a hidden run played by key presses (InputScript.h)
    float       m_shotAt = -1.0f;       ///< --shot-at S (with --screenshot)
    float       m_shotEvery = 0.0f;     ///< --shot-every S: from --shot-at on a picture every S seconds (name_NNN.png)
    std::string m_screenshot;           ///< --screenshot file.png
    std::string m_film;                 ///< --film SOUND: the pictures raw to the standard output, the sound into that file (Film.h)
    bool        m_mute = false;         ///< --mute
    std::string m_audioTest;            ///< --audio-test NAME|all: render sounds, ambiences, music to WAV files (see AudioTest.h)
    std::string m_out;                  ///< --out DIR: where --audio-test and --script write
    bool        m_debug = false;        ///< --debug: positions and numbers on the screen
    bool        m_bench = false;        ///< --bench: frame times printed at the end
    int         m_graphics = -1;        ///< --graphics N: 0 low, 1 medium, 2 high (this run only)
    int         m_language = -1;        ///< --lang de|en (this run only)
    std::string m_settingsDir;          ///< --settings-dir PATH: the settings folder (tests, screenshot runs)
    std::string m_title;                ///< --title: stay on the title screen (to look at it)
    bool        m_scorecard = false;    ///< --scorecard: the round's card after the demo's first hole (to look at it)
    float       m_posePhase = -1.0f;    ///< --pose P: the golfer held at swing phase P (0 address .. 3 finish), to look at it
    bool        m_touch = false;        ///< --touch: the touch layer on screen, the mouse acting as a finger (Windows test of Android)
    float       m_inset[4] = { 0, 0, 0, 0 };   ///< --safe-inset L,T,R,B: pretend a safe area (pixels) on the desktop
    float       m_uiScale = 0.0f;       ///< --ui-scale K: the HUD and menus K times larger (default: 1; Android: from the screen's density)
    bool        m_shaderCheck = false;  ///< --shader-check: compile every shader and report (see ShaderCheck.cpp)
    std::string m_glsl;                 ///< --glsl es|desktop: with --shader-check, the dialect to compile (default: this build's)
    bool        m_putt = false;         ///< --putt: with --pose, the putting stroke
    bool        m_chip = false;         ///< --chip: with --pose, a chip
    int         m_react = -1;           ///< --react N: with --pose, the golfer reacts (ReactionE, Golfer.h)
    int         m_outfit = -1;          ///< --outfit N: every character in its outfit N (0..2) this run
    std::string m_page;                 ///< --page NAME: shows one menu page with sample data (screenshots; see Menu.h)
    int         m_players = -1;         ///< --players N (1..4): hot-seat players, this run only
    std::string m_show;                 ///< --show slowmo,replay,banners,fx,photo: force presentation moments (Showcase.h)
    std::string m_cam;                  ///< --cam follow|landing|side|green: every long shot with that camera
    int         m_weather = -1;         ///< --weather N: the round's weather (WeatherE), this run only
    int         m_season = -1;          ///< --season N: the season (SeasonE 0..3), this run only
    std::string m_dailyDate;            ///< --daily-date JJJJ-MM-TT: the daily round of that day (Daily.h), this run only
    int         m_xmas = -1;            ///< --xmas 0|1: Christmas time off or on, this run only (Xmas.h)
    std::string m_feast;                ///< --feast NAME: newyear, easter, lantern, birthday or none, this run only (Feasts.h)
    float       m_aimOffset = 0.0f;     ///< --aim-offset DEG: every shot's aim turned this many degrees from the pin (tests, screenshots)
    float       m_meterPower = -1.0f;   ///< --meter P: the meter held rising at power P 0..1 (screenshots of the scale)
    bool        m_meterFalling = false; ///< --meter-set: with --meter, the power is set (the marker falls)

    /** @return a run that must stay in the background (hidden, unfocused window; fixed time steps) */
    int         m_demoSpeed = 1;        ///< --demo-speed N: N fixed 1/60 s steps per drawn frame (test runs; no vsync)
    bool        m_soak = false;         ///< --soak: with --demo, end with exit code 0 once the round or event is over; a stuck screen fails

    bool background() const { return !m_screenshot.empty() || !m_film.empty() || m_quitAfter > 0.0f || m_soak || !m_script.empty(); }
};

/**
 * @brief Reads the command line. An option it does not know, or one without its value, ends up in LaunchS::m_wrong.
 * @param[in] argc  count
 * @param[in] argv  arguments
 * @return the options
 */
LaunchS parseCommandLine( int argc, char **argv );

/**
 * @brief Points the settings folder elsewhere for this run (tests, screenshot runs).
 * @param[in] dir  the folder (empty: back to the environment variable or the default)
 */
void setSettingsDir( const std::string &dir );

/** @return the folder of the settings (UTF-8): --settings-dir, else EVERGREEN_SETTINGS_DIR, else the user's own */
std::string dataDir();

/** @return the settings folder was pointed elsewhere (a test or screenshot run) */
bool settingsDirOverridden();

/**
 * @brief Reads the settings.
 * @param[out] s  the settings (defaults where the file says nothing)
 * @return there was a file
 */
bool loadSettings( SettingsS &s );

/**
 * @brief Writes the settings.
 * @param[in] s  the settings
 * @return written
 */
bool saveSettings( const SettingsS &s );

/**
 * @brief Reads settings in the file's format (key=value lines).
 * @param[in]  in  the text
 * @param[out] s   the settings (defaults where the text says nothing)
 */
void readSettings( std::istream &in, SettingsS &s );

/**
 * @brief Writes settings in the file's format.
 * @param[out] out  the text
 * @param[in]  s    the settings
 */
void writeSettings( std::ostream &out, const SettingsS &s );

/** @return the game runs on a Steam Deck */
bool runningOnSteamDeck();

/** @return the assets folder (beside the program, else the source tree's) */
std::string assetsDir();

}   // namespace evergreen
