/**
 * @file Sim_Settings.cpp
 * @brief The settings suite: the file's round trip, the scratch folder override, the assists' presets, the texts.
 * @author Rene Weller
 */
#include "Config.h"
#include "Lang.h"
#include "Sim.h"

#include <cstdlib>
#include <filesystem>
#include <sstream>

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

const SimSuiteRegistrarS g_settings( "settings", &settingsSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
