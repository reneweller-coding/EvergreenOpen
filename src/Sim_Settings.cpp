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
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( back.m_language == 1 && back.m_difficulty == 2 && back.m_character == 1 && back.m_volume > 0.34f &&
                   back.m_volume < 0.36f,
               "settings survive a round trip" );
    log.check( back.m_assists.m_twoClick && back.m_assists.m_preview == PreviewE::LANDING && !back.m_assists.m_puttLine,
               "assists survive a round trip" );
    log.check( back.m_best["course:lindenhain:3"] == 11, "best scores survive a round trip" );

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
