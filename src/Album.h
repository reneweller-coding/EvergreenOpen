/**
 * @file Album.h
 * @brief The album: a registry of "discoverable things" (animals, courses, small wonders). Each source registers a
 *        count and an entry function; the album page lists them all, found ones in colour, the others as a "?".
 *
 * The animal agent registers its critters like this (the types here are neutral, so the page compiles without it):
 *
 *     AlbumEntryS critterEntry( int i ) { const auto e = critterAlbumEntry( i ); return { e.id, "Tiere", "Animals", ... }; }
 *     const AlbumRegistrarS g_critters( "critters", &critterAlbumCount, &critterEntry );
 *
 * A thing is found with albumDiscover( id ): kept in SettingsS::m_discovered, announced by a toast.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

#include <string>

namespace evergreen
{

/** @brief One discoverable thing. */
struct AlbumEntryS
{
    std::string m_id;          ///< unique id (settings), e.g. "critter:squirrel"
    std::string m_groupDe;     ///< the group it is listed under (German)
    std::string m_groupEn;     ///< ... (English)
    std::string m_nameDe;      ///< name (German)
    std::string m_nameEn;      ///< ... (English)
    std::string m_blurbDe;     ///< a line about it, shown once found (German)
    std::string m_blurbEn;     ///< ... (English)
};

/** @brief Registers a source of album entries from a static object. */
struct AlbumRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] source  the source's name ("critters", "courses")
     * @param[in] count   how many entries it has
     * @param[in] entry   its i-th entry
     */
    AlbumRegistrarS( const char *source, int ( *count )(), AlbumEntryS ( *entry )( int ) );
};

/** @return how many entries there are in all sources */
int albumCount();

/**
 * @param[in] i  0 .. albumCount() - 1 (clamped)
 * @return the entry
 */
AlbumEntryS albumEntry( int i );

/**
 * @param[in] id  an entry's id
 * @return it was found (needs achievementsBind(): the settings)
 */
bool albumFound( const std::string &id );

/**
 * @brief Finds an entry: kept, announced.
 * @param[in] id  the entry's id
 * @return newly found
 */
bool albumDiscover( const std::string &id );

/**
 * @param[in] source  a source's name
 * @return the source has entries and all are found
 */
bool albumAllFound( const std::string &source );

/** @return how many entries are found */
int albumFoundCount();

}   // namespace evergreen
