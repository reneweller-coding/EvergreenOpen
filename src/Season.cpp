/**
 * @file Season.cpp
 * @brief The seasons: names, each landscape's own season, the one being shown.
 * @author Rene Weller
 */
#include "Season.h"

#include "Lang.h"

#include <algorithm>

namespace evergreen
{

namespace
{

SeasonE g_season = SeasonE::SUMMER;   ///< the season being shown

}   // namespace

int seasonCount()
{
    return static_cast<int>( SeasonE::COUNT );
}

const char *seasonName( int s )
{
    switch ( s )
    {
    case 0: return L( "Frühling", "Spring" );
    case 1: return L( "Sommer", "Summer" );
    case 2: return L( "Herbst", "Autumn" );
    case 3: return L( "Winter", "Winter" );
    default: return L( "Wie der Platz", "As the course" );
    }
}

SeasonE nativeSeason( ThemeE theme )
{
    if ( theme == ThemeE::ORCHARD ) return SeasonE::SPRING;
    if ( theme == ThemeE::AUTUMN ) return SeasonE::AUTUMN;
    if ( theme == ThemeE::VINEYARD ) return SeasonE::AUTUMN;   // the vintage: golden vines and grapes; the heath blooms in (late) summer
    return SeasonE::SUMMER;
}

SeasonE resolveSeason( int wish, ThemeE theme )
{
    if ( wish < 0 || wish >= seasonCount() ) return nativeSeason( theme );
    return static_cast<SeasonE>( wish );
}

SeasonE activeSeason()
{
    return g_season;
}

void setActiveSeason( SeasonE s )
{
    g_season = s;
}

}   // namespace evergreen
