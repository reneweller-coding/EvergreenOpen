/**
 * @file Lang.h
 * @brief The language of the texts: German or English. Every shown text is written as L( "deutsch", "english" ).
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/** @brief The languages. */
enum class LangE : int
{
    DE = 0,   ///< Deutsch
    EN = 1    ///< English
};

/** @return the language in use */
LangE language();

/**
 * @brief Sets the language.
 * @param[in] lang  the language
 */
void setLanguage( LangE lang );

/**
 * @brief A text in the language in use.
 * @param[in] de  German
 * @param[in] en  English
 * @return the one to show
 */
inline const char *L( const char *de, const char *en )
{
    return language() == LangE::EN ? en : de;
}

}   // namespace evergreen
