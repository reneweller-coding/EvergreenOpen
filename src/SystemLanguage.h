/**
 * @file SystemLanguage.h
 * @brief The language a new player's game starts in: German on a German system, else English. Only the first start asks; from
 *        then on the settings say it (Options, Display & language).
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/** @return the system's language as it names it ("de-AT", "en_US.UTF-8", "fr"), "" where it says nothing */
std::string systemLanguage();

/**
 * @brief The game's language for a system's.
 * @param[in] tag  systemLanguage()
 * @return as SettingsS::m_language: 0 German, 1 English
 */
int languageGuess( const std::string &tag );

}   // namespace evergreen
