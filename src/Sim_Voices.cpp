/**
 * @file Sim_Voices.cpp
 * @brief The voices suite: the voice queue's rules (offline, a made-up clock), and every line the game's hooks can ask
 *        for has its files in German and English (assets/voice/voices.txt and the OGG files it lists). A missing
 *        variant is listed; a check fails only when a whole category is missing in a language.
 * @author Rene Weller
 */
#include "Assets.h"
#include "Config.h"
#include "Sim.h"
#include "Voice.h"

#include <raylib.h>

#include <algorithm>
#include <map>
#include <string>

namespace evergreen
{

namespace
{

void voicesSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    std::string report;
    const int   broken = voiceSelfTest( report );
    // (one line at a time: the log's lines have a limited length)
    for ( size_t at = 0; at < report.size(); )
    {
        const size_t end = std::min( report.find( '\n', at ), report.size() );
        log.info( "%s", report.substr( at, end - at ).c_str() );
        at = end + 1;
    }
    log.check( broken == 0, "the voice queue keeps its rules (%d broken)", broken );

    const std::string listPath = assetsDir() + "/voice/voices.txt";
    std::string       list;
    if ( assetExists( listPath.c_str() ) )
    {
        char *text = LoadFileText( listPath.c_str() );
        if ( text )
        {
            list = text;
            UnloadFileText( text );
        }
    }
    VoiceCatalogue cat;
    const int      n = cat.parse( list );
    log.check( n > 0, "the list of lines is there (%s: %d categories)", listPath.c_str(), n );
    const auto keys = voiceKeysUsed();
    for ( int lang = 0; lang < 2; ++lang )
    {
        const char *ln = lang == 1 ? "en" : "de";
        int         whole = 0, files = 0, missingFiles = 0;
        std::string missingCats;
        std::map<std::string, int> perWho;
        for ( const auto &k : keys )
        {
            const int v = cat.variants( lang, k.first, k.second );
            int       found = 0;
            for ( int i = 1; i <= v; ++i )
            {
                VoiceLineS line{ k.first, k.second, i, lang, VoicePrioE::COMMENT };
                if ( assetExists( ( assetsDir() + "/" + voiceFile( line ) ).c_str() ) )
                    ++found;
                else
                {
                    ++missingFiles;
                    log.info( "  missing file: %s", voiceFile( line ).c_str() );
                }
            }
            files += found;
            perWho[k.first] += found;
            if ( found == 0 )
            {
                ++whole;
                missingCats += " " + k.first + "/" + k.second;
                if ( missingCats.size() > 160 )
                {
                    log.info( "%s: no file for%s", ln, missingCats.c_str() );
                    missingCats.clear();
                }
            }
        }
        std::string who;
        for ( const auto &w : perWho ) who += " " + w.first + " " + std::to_string( w.second );
        log.info( "%s: %d files for %d categories (%s ), %d variant files missing", ln, files, static_cast<int>( keys.size() ), who.c_str(), missingFiles );
        if ( !missingCats.empty() ) log.info( "%s: no file for%s", ln, missingCats.c_str() );
        log.check( whole == 0, "%s: every category the game asks for has a line (%d missing)", ln, whole );
    }
}

const SimSuiteRegistrarS g_voices( "voices", &voicesSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
