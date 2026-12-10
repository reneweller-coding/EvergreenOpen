/**
 * @file Lang.cpp
 * @brief The language of the texts.
 * @author Rene Weller
 */
#include "Lang.h"

namespace evergreen
{

namespace
{

LangE g_language = LangE::DE;   ///< the language in use

}   // namespace

LangE language()
{
    return g_language;
}

void setLanguage( LangE lang )
{
    g_language = lang;
}

}   // namespace evergreen
