/**
 * @file Sim_Settings.cpp
 * @brief The settings suite: the file's round trip, the scratch folder override, the assists' presets, the texts.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Career.h"
#include "CharacterEditor.h"
#include "Characters.h"
#include "Config.h"
#include "CritterAlbum.h"
#include "GraphicsAuto.h"
#include "Lang.h"
#include "Menu.h"
#include "Sim.h"
#include "SystemLanguage.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace evergreen
{

namespace
{

void settingsSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    SettingsS s;
    s.m_language = 1;
    s.m_difficulty = 2;
    s.m_character = 1;
    s.m_volume = 0.35f;
    s.m_assists = assistsFor( 2 );
    s.m_assists.m_twoClick = true;
    s.m_best["course:lindenhain:3"] = 11;
    bindKey( s.m_bind, ActionE::LOOK, KEY_L );
    bindPad( s.m_bind, ActionE::LOOK, GAMEPAD_BUTTON_LEFT_TRIGGER_2 );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( back.m_language == 1 && back.m_difficulty == 2 && back.m_character == 1 && back.m_volume > 0.34f &&
                   back.m_volume < 0.36f,
               "settings survive a round trip" );
    {   // The graphics level (GraphicsAuto.h): an old file keeps its choice, a new one says who chose.
        SettingsS         old, fresh, own;
        std::stringstream was( "language=0\ngraphics=2\n" ), a, b;
        readSettings( was, old );
        log.check( !old.m_graphicsAuto && old.m_graphics == 2 && fresh.m_graphicsAuto, "a graphics level from before 0.9 stays as it was" );
        fresh.m_graphics = 1;
        writeSettings( a, fresh );
        readSettings( a, own );
        log.check( own.m_graphicsAuto && own.m_graphics == 1, "the automatic level survives a round trip" );
        const struct
        {
            const char *m_gpu;
            int         m_level;
            bool        m_shared;
        } gpus[] = { { "NVIDIA GeForce RTX 5090/PCIe/SSE2", 2, false },       { "NVIDIA GeForce GTX 1060 6GB/PCIe/SSE2", 2, false },
                     { "NVIDIA GeForce MX150/PCIe/SSE2", 1, false },          { "Intel(R) UHD Graphics 770", 0, true },
                     { "Mesa Intel(R) UHD Graphics 620 (KBL GT2)", 0, true }, { "Intel(R) Iris(R) Xe Graphics", 1, true },
                     { "Intel(R) Arc(TM) A770 Graphics", 2, false },          { "AMD Radeon(TM) Graphics", 1, true },
                     { "AMD Radeon 780M Graphics (radeonsi, phoenix)", 1, true }, { "AMD Radeon RX 6700 XT", 2, false },
                     { "Radeon RX Vega", 2, false },                          { "llvmpipe (LLVM 15.0.7, 256 bits)", 0, true },
                     { "", 2, false } };
        for ( const auto &g : gpus )
            log.check( graphicsGuess( g.m_gpu ) == g.m_level && integratedGpu( g.m_gpu ) == g.m_shared, "\"%s\" begins at level %d", g.m_gpu, g.m_level );
        log.check( sceneScale( 2, 2160, 1.0f ) == 1.0f && sceneScale( 1, 800, 1.0f ) == 1.0f && std::fabs( sceneScale( 0, 1080, 1.0f ) - 0.6f ) < 0.001f &&
                       std::fabs( sceneScale( 2, 1080, 0.67f ) - 0.67f ) < 0.001f && sceneScale( 0, 8000, 1.0f ) == 0.25f,
                   "low and medium draw the scene with fewer lines, high and the display do not" );
        auto seen = []( float fps, float wanted, float seconds )
        {
            GraphicsWatch w;
            for ( int k = 0; k < static_cast<int>( fps * seconds ); ++k ) w.frame( 1.0f / fps, wanted );
            return w.verdict();
        };
        log.check( seen( 60, 60, 60 ) == 0 && seen( 50, 60, 60 ) == 0 && seen( 144, 60, 60 ) == 0 && seen( 30, 30, 60 ) == 0, "a smooth game keeps its level" );
        log.check( seen( 38, 60, 60 ) == 1 && seen( 20, 60, 60 ) == 2 && seen( 20, 30, 60 ) == 1 && seen( 20, 60, 4 ) == 0, "a slow one goes down, not after a moment" );
        GraphicsWatch once;
        for ( int k = 0; k < 60 * 60; ++k ) once.frame( k > 600 && k < 900 ? 0.05f : 1.0f / 60.0f, 60.0f );
        log.check( once.verdict() == 0, "a few slow seconds in a smooth hole do not count" );
    }
    {   // The language of the first start.
        for ( const char *t : { "de", "de-DE", "de-AT", "de_CH.UTF-8", "DE" } ) log.check( languageGuess( t ) == 0, "a system in \"%s\" starts in German", t );
        for ( const char *t : { "en-US", "en_US.UTF-8", "fr", "nl-NL", "den", "C", "C.UTF-8", "POSIX", "" } )
            log.check( languageGuess( t ) == 1, "a system in \"%s\" starts in English", t );
        log.info( "this system: \"%s\"", systemLanguage().c_str() );
    }
    {   // The page about the game: every work in it has a licence's text.
        bool whole = licences().size() >= 15;
        for ( const LicenceS &l : licences() ) whole = whole && !l.m_name.empty() && !l.m_licence.empty() && !l.m_de.empty() && !l.m_en.empty() && l.m_text.size() >= 3;
        log.check( whole, "%d works with their licences", static_cast<int>( licences().size() ) );
    }
    log.check( back.m_bind.m_key[static_cast<int>( ActionE::LOOK )] == KEY_L && back.m_bind.m_pad[static_cast<int>( ActionE::LOOK )] == GAMEPAD_BUTTON_LEFT_TRIGGER_2,
               "key and pad bindings survive a round trip" );
    {   // A conflict swaps; reserved keys are refused; the defaults hold no duplicates.
        BindingsS b = defaultBindings();
        const int swingKey = b.m_key[static_cast<int>( ActionE::SWING )];
        log.check( bindKey( b, ActionE::LOOK, KEY_SPACE ) && b.m_key[static_cast<int>( ActionE::SWING )] == KEY_C &&
                       b.m_key[static_cast<int>( ActionE::LOOK )] == swingKey,
                   "binding a taken key swaps the two actions" );
        log.check( !bindKey( b, ActionE::LOOK, KEY_ESCAPE ) && !bindKey( b, ActionE::LOOK, KEY_ENTER ), "Esc and Enter cannot be bound" );
        bool dup = false;
        const BindingsS d = defaultBindings();
        for ( int i = 0; i < static_cast<int>( ActionE::COUNT ); ++i )
            for ( int j = i + 1; j < static_cast<int>( ActionE::COUNT ); ++j ) dup |= d.m_key[i] == d.m_key[j] || d.m_pad[i] == d.m_pad[j];
        log.check( !dup, "the default bindings are unique" );
        log.check( keyName( KEY_SPACE ) != "" && padName( GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) == "A", "keys and buttons have names" );
    }
    log.check( back.m_assists.m_twoClick && back.m_assists.m_preview == PreviewE::LANDING && !back.m_assists.m_puttLine,
               "assists survive a round trip" );
    log.check( back.m_best["course:lindenhain:3"] == 11, "best scores survive a round trip" );
    {   // An older file without the newer assists' keys: they follow its difficulty, not the struct's defaults.
        std::stringstream old( "difficulty=2\nassist_auto_club=1\nassist_preview=1\n" );
        SettingsS         o;
        readSettings( old, o );
        const AssistsS &a = o.m_assists;
        log.check( !a.m_guideLine && !a.m_aimOffset && !a.m_puttAim && a.m_pinBeacon == assistsFor( 2 ).m_pinBeacon &&
                       a.m_edgeArrow == assistsFor( 2 ).m_edgeArrow,
                   "an older file on hard takes the missing assists from the hard preset" );
        std::stringstream easyFile( "assist_guide_line=0\ndifficulty=0\n" );
        SettingsS         e;
        readSettings( easyFile, e );
        log.check( !e.m_assists.m_guideLine && e.m_assists.m_aimOffset && e.m_assists.m_puttAim,
                   "a key in the file wins over the preset, wherever the difficulty stands" );
        log.check( back.m_assists.m_puttAim == s.m_assists.m_puttAim, "the putt aim point survives a round trip" );
    }

    const AssistsS easy = assistsFor( 0 ), hard = assistsFor( 2 );
    log.check( easy.m_preview == PreviewE::FULL && easy.m_windAim && hard.m_preview == PreviewE::LANDING && !hard.m_powerMark,
               "the difficulties preset the assists" );
    log.check( difficultyFor( 0 ).m_window > difficultyFor( 1 ).m_window && difficultyFor( 1 ).m_window > difficultyFor( 2 ).m_window,
               "easier difficulties have wider windows" );

    // The folder: an override keeps the player's own settings untouched.
    const std::string dir = dataDir();
    log.info( "settings folder: %s", dir.c_str() );
    log.check( dir.find( "Evergreen" ) != std::string::npos || dir.find( "evergreen" ) != std::string::npos ||
                   std::getenv( "EVERGREEN_SETTINGS_DIR" ) != nullptr,
               "the settings folder is the game's own or the override" );
    const std::string scratch = ( std::filesystem::temp_directory_path() / "evergreen-sim-settings" ).string();
    setSettingsDir( scratch );
    log.check( dataDir() == scratch, "--settings-dir points the folder elsewhere" );
    log.check( saveSettings( s ), "settings written to the scratch folder" );
    SettingsS loaded;
    log.check( loadSettings( loaded ) && loaded.m_character == 1, "and read back from it" );
    std::error_code ec;
    std::filesystem::remove_all( scratch, ec );
    setSettingsDir( "" );

    setLanguage( LangE::EN );
    const std::string en = L( "Abschlag", "Tee" );
    setLanguage( LangE::DE );
    const std::string de = L( "Abschlag", "Tee" );
    log.check( en == "Tee" && de == "Abschlag", "texts switch between German and English" );
}

/** @brief The custom golfers: the settings' round trip, the stats' budget, the registry's slots. */
void customChecks( SimLog &log )
{
    SettingsS s;
    achievementsBind( &s );
    const CustomS a = randomCustom( 7 ), b = randomCustom( 8 );
    s.m_custom[0] = customToText( a );
    s.m_custom[1] = customToText( b );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    CustomS a2, b2;
    bool    same = customFromText( back.m_custom[0], a2 ) && customFromText( back.m_custom[1], b2 ) && a2.m_name == a.m_name && b2.m_name == b.m_name;
    for ( int i = 0; i < FieldCount; ++i ) same = same && a2.m_v[i] == a.m_v[i] && b2.m_v[i] == b.m_v[i];
    log.check( same, "a custom golfer survives the settings' round trip (%zu characters: %s)", s.m_custom[0].size(), s.m_custom[0].c_str() );
    log.check( customToText( randomCustom( 7 ) ) == s.m_custom[0], "a random golfer is the same for the same seed" );

    // The stats: the budget is spent by a random golfer and never overspent; no custom golfer beats the best built-in.
    float bestSum = 0.0f, bestStat[4] = { 0, 0, 0, 0 };
    for ( int i = 0; i < builtinCharacterCount(); ++i )
    {
        const CharacterS &c = character( i );
        bestSum = std::max( bestSum, c.m_power + c.m_accuracy + c.m_spin + c.m_putting );
        const float st[4] = { c.m_power, c.m_accuracy, c.m_spin, c.m_putting };
        for ( int k = 0; k < 4; ++k ) bestStat[k] = std::max( bestStat[k], st[k] );
    }
    int  stronger = 0, unspent = 0;
    for ( unsigned seed = 1; seed <= 300; ++seed )
    {
        CustomS c = randomCustom( seed );
        unspent += pointsLeft( c ) != 0 ? 1 : 0;
        // the strongest corner of the space: every point into the first stats it fits
        if ( seed % 3 == 0 )
            for ( FieldE f : { FieldE::POWER, FieldE::ACCURACY, FieldE::SPIN, FieldE::PUTTING } )
                while ( stepField( c, f, 1 ) ) {}
        const CharacterS g = buildCustom( c, "check" );
        const float      st[4] = { g.m_power, g.m_accuracy, g.m_spin, g.m_putting };
        bool             over = g.m_power + g.m_accuracy + g.m_spin + g.m_putting > bestSum + 1e-4f || pointsLeft( c ) < 0;
        for ( int k = 0; k < 4; ++k ) over = over || st[k] > bestStat[k] + 1e-4f;
        stronger += over ? 1 : 0;
    }
    log.check( stronger == 0 && unspent == 0, "custom golfers spend their %d points and are never stronger than the best built-in (sum %.2f; %d over, %d unspent)",
               StatBudget, bestSum, stronger, unspent );
    {
        CustomS c = a;
        for ( FieldE f : { FieldE::POWER, FieldE::ACCURACY, FieldE::SPIN, FieldE::PUTTING } ) c.m_v[static_cast<int>( f )] = StatMaxPoints;
        CustomS read;
        customFromText( customToText( c ), read );
        log.check( pointsLeft( read ) >= 0,
                   "an overspent golfer from a hand-edited file is brought back within the budget (%d left)", pointsLeft( read ) );
    }
    log.check( cleanName( "  Öla|f;=x  " ) == "Ölafx" && cleanName( "" ) == "Kim" && cleanName( "Abcdefghijklmnopq" ).size() == NameMax,
               "names keep only friendly letters (\"%s\")", cleanName( "  Öla|f;=x  " ).c_str() );

    // The registry: the custom golfers follow the built-in ones; removing one moves the later ones up.
    const int builtin = builtinCharacterCount();
    s.m_custom[2] = customToText( randomCustom( 9 ) );
    s.m_playerChar[0] = builtin + 2;
    s.m_playerChar[1] = builtin + 1;
    s.m_playerChar[2] = 3;
    customLoadAll( s );
    log.check( characterCount() == builtin + 3 && character( builtin ).m_id == "custom0" && character( builtin ).m_name == a.m_name &&
                   character( builtin + 1 ).m_custom && characterUnlocked( s, builtin + 2 ),
               "custom golfers are appended to the registry (%d characters), open to everyone", characterCount() );
    customRemove( s, 1 );
    log.check( characterCount() == builtin + 2 && s.m_playerChar[0] == builtin + 1 && s.m_playerChar[1] == 0 && s.m_playerChar[2] == 3 && s.m_custom[2].empty(),
               "removing a custom golfer moves the later ones up and their players with them" );
    s = SettingsS{};
    customLoadAll( s );
    log.check( characterCount() == builtin, "without custom golfers the registry holds the built-in ones" );
    achievementsBind( nullptr );
}

/** @brief The album's rewards: a course's animals, the unlock option, the outfits, the announcement. */
void rewardChecks( SimLog &log )
{
    SettingsS s;
    achievementsBind( &s );
    setUnlockAll( s, false );
    std::set<int> all;
    bool          kindsOk = true;
    for ( int t = 0; t < 8; ++t )
    {
        const std::vector<int> k = themeCritters( static_cast<ThemeE>( t ) );
        kindsOk = kindsOk && k.size() >= 5;
        for ( int x : k ) kindsOk = kindsOk && x >= 0 && x < critterAlbumCount(), all.insert( x );
    }
    log.check( kindsOk && static_cast<int>( all.size() ) <= critterAlbumCount(), "every landscape has its animals (%zu kinds over all eight)", all.size() );
    log.check( !albumRewardOpen( REWARD_EARHAT ) && !albumRewardOpen( REWARD_GOLDEN_TRAIL ), "with \"unlock by playing\" the rewards wait for the animals" );
    // A built-in golfer's reward outfit follows.
    int rewardOutfit = -1;
    for ( int o = 0; o < outfitCount( 0 ); ++o )
        if ( outfitReward( 0, o ) == REWARD_EARHAT ) rewardOutfit = o;
    log.check( rewardOutfit >= baseOutfitCount( 0 ) && !outfitAvailable( 0, rewardOutfit ) && outfitCount( 0 ) == baseOutfitCount( 0 ) + REWARD_GOLDEN_TRAIL + 2,
               "the built-in golfers have the rewards as outfits after their own (%d + %d), locked for now", baseOutfitCount( 0 ), outfitCount( 0 ) - baseOutfitCount( 0 ) );
    for ( int k : themeCritters( ThemeE::PARKLAND ) ) s.m_discovered.insert( "critter:" + critterAlbumEntry( k ).m_id );
    log.check( albumRewardEarned( REWARD_EARHAT ) && themeCrittersFound( ThemeE::PARKLAND ) == static_cast<int>( themeCritters( ThemeE::PARKLAND ).size() ) &&
                   outfitAvailable( 0, rewardOutfit ) && nextOutfit( 0, rewardOutfit - 1, 1 ) == rewardOutfit,
               "all of Lindenhain's animals earn the squirrel-ear hat: worn by the built-in golfers" );
    log.check( !albumRewardEarned( REWARD_SKIPPER ) && !albumRewardEarned( REWARD_GOLDEN_TRAIL ) && themeCrittersFound( ThemeE::LINKS ) > 0,
               "the other courses' rewards wait (Dünenkamm %d of %zu)", themeCrittersFound( ThemeE::LINKS ), themeCritters( ThemeE::LINKS ).size() );
    albumRewardsCheck();
    albumRewardsCheck();
    log.check( s.m_stats["reward:0"] > 0.5f && s.m_stats["reward:2"] < 0.5f && s.m_achieved.count( "album_reward" ) == 1, "an earned reward is announced once, with its achievement" );
    {
        CustomS c = randomCustom( 3 );
        c.m_v[static_cast<int>( FieldE::HEADWEAR )] = 0;
        int seen = 0;
        for ( int i = 0; i < fieldChoices( FieldE::HEADWEAR ); ++i )
        {
            stepField( c, FieldE::HEADWEAR, 1 );
            seen |= 1 << c.m_v[static_cast<int>( FieldE::HEADWEAR )];
        }
        log.check( ( seen & ( 1 << static_cast<int>( HeadwearE::EARHAT ) ) ) && !( seen & ( 1 << static_cast<int>( HeadwearE::SKIPPER ) ) ),
                   "the editor offers the earned reward and skips the locked ones" );
    }
    for ( int i = 0; i < critterAlbumCount(); ++i ) s.m_discovered.insert( "critter:" + critterAlbumEntry( i ).m_id );
    s.m_goldenTrail = false;
    albumRewardsCheck();
    log.check( albumRewardEarned( REWARD_GOLDEN_TRAIL ) && goldenTrailOn(), "every animal earns the golden ball trail, switched on when earned" );
    SettingsS fresh;
    achievementsBind( &fresh );
    log.check( unlockAll( fresh ) && albumRewardOpen( REWARD_BLOSSOM ) && !albumRewardEarned( REWARD_BLOSSOM ),
               "with everything unlocked (the default) the rewards are open but not earned (marked as album rewards)" );
    achievementsBind( nullptr );
}

/** @brief The command line: a mistyped option never becomes a run with the player's own save (CommandLine.h). */
void commandLineChecks( SimLog &log )
{
    auto read = []( std::vector<std::string> words )
    {
        words.insert( words.begin(), "Evergreen" );
        std::vector<char *> argv;
        for ( std::string &w : words ) argv.push_back( w.data() );
        return parseCommandLine( static_cast<int>( argv.size() ), argv.data() );
    };
    const LaunchS none = read( {} );
    log.check( none.m_wrong.empty() && !none.m_help && !none.m_version, "without options (Steam, the Deck, a phone) the game just starts" );
    log.check( read( { "--help" } ).m_help && read( { "-h" } ).m_help && read( { "--version" } ).m_version, "--help, -h and --version are known" );
    bool wrong = true;
    for ( const std::vector<std::string> &w : { std::vector<std::string>{ "--hlep" }, { "save.txt" }, { "--settings-dir" }, { "--settings-dir", "--mute" }, { "--course" }, { "--mute", "--demo", "--nonsense" } } )
        wrong = wrong && !read( w ).m_wrong.empty();
    log.check( wrong, "an unknown option, a stray word, an option that has lost its value are wrong" );
    const LaunchS test = read( { "--settings-dir", "x", "--mute", "--demo", "--course", "3", "--angle", "-30", "--feast", "easter", "--size", "1280x800" } );
    log.check( test.m_wrong.empty() && test.m_settingsDir == "x" && test.m_course == 3 && test.m_closeAngle == -30.0f && test.m_feast == "easter", "a test's options are read, a negative number is a value" );
}

const SimSuiteRegistrarS g_settings( "settings", []( SimLog &log, unsigned seed )
                                     {
                                         settingsSuite( log, seed );
                                         customChecks( log );
                                         rewardChecks( log );
                                         commandLineChecks( log );
                                     } );   ///< registers the suite

}   // namespace

}   // namespace evergreen
