/**
 * @file CritterAlbum.h
 * @brief The "Tiere entdeckt" album: each kind of animal seen close to the camera is recorded in the settings
 *        (the counter "critter:<id>") and announced by a small toast; the list can be read for a menu page.
 * @author Rene Weller
 */
#pragma once

#include "Ui.h"

#include <string>

namespace evergreen
{

/** @brief One page of the album. */
struct CritterAlbumEntryS
{
    std::string m_id;          ///< short id
    std::string m_nameDe;      ///< name (German)
    std::string m_nameEn;      ///< name (English)
    std::string m_descDe;      ///< description (German)
    std::string m_descEn;      ///< description (English)
    bool        m_discovered;  ///< seen close up
};

/** @return how many kinds the album has */
int critterAlbumCount();

/**
 * @brief An album entry.
 * @param[in] i  0 .. critterAlbumCount() - 1 (clamped)
 * @return the entry (discovered as of the settings the critters last saw)
 */
CritterAlbumEntryS critterAlbumEntry( int i );

/** @return how many kinds are discovered */
int critterAlbumFound();

/**
 * @brief Draws the album as a simple list (a menu page can call it).
 * @param[in] ui    the text drawing
 * @param[in] x     left
 * @param[in] y     top
 * @param[in] w     width
 * @param[in] size  text height (pixels)
 */
void drawCritterAlbum( const Ui &ui, float x, float y, float w, float size );

}   // namespace evergreen
