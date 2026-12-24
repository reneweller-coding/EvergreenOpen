/**
 * @file CritterAlbum.h
 * @brief The "Tiere entdeckt" album: each kind of animal seen close to the camera is recorded in the settings
 *        (the counter "critter:<id>") and announced by a small toast; the list can be read for a menu page.
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "Ui.h"

#include <string>
#include <vector>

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

/**
 * @brief The album's rewards: when every animal of a course's landscape is in the album, the course gives a piece to
 *        wear (for the built-in golfers as an extra outfit, and in the editor); all animals give the golden ball
 *        trail. The courses' rewards follow ThemeE's order (the golden trail last; its stats key stays "reward:6").
 */
enum AlbumRewardE : int
{
    REWARD_EARHAT = 0,     ///< Lindenhain: the squirrel-ear bobble hat
    REWARD_SOUWESTER,      ///< Silbersee: the duck-yellow rain hat
    REWARD_SKIPPER,        ///< Dünenkamm: the gull-white skipper's cap
    REWARD_ACORNS,         ///< Goldbuche: the acorn jumper
    REWARD_EDELWEISS,      ///< Almwiese: the edelweiss pin
    REWARD_BLOSSOM,        ///< Kirschgarten: the cherry-blossom hair clip
    REWARD_WOOLHAT,        ///< Heidekamp: the sheep-wool beanie with a heather sprig
    REWARD_STRAWHAT,       ///< Rebenhang: the straw hat with a grape-leaf band
    REWARD_GOLDEN_TRAIL,   ///< every animal: the golden ball trail
    // The sticker book's (Stickers.h): its moment pages and the whole book (stats "reward:<n>" with n = the value).
    REWARD_GOLD_FRAME,     ///< the page "Schöne Schläge" full: the gilded photo frame (and a little framed picture on the shelf)
    REWARD_BUNTING,        ///< the page "Besondere Runden" full: the bunting along the clubhouse's veranda
    REWARD_WEATHERVANE,    ///< the page "Schöne Tage" full: the cockerel weathervane on the clubhouse's roof
    REWARD_STICKER_FRAME,  ///< every page full: the sticker photo frame
    REWARD_SNOW_GLOBE,     ///< the page "Weihnachten" full: a snow globe on the shelf (and the bauble ball, the snowflake trail)
    REWARD_TEAM_PENNANT = 14,   ///< the page "Gemeinsam" full: the team's pennant beside the trophy shelf
    REWARD_FEAST_BASKET = 15,   ///< the page "Feste" full: a basket with an egg, a clover and a lantern on the shelf
    REWARD_ANGLER_HAT = 16,   ///< the page "Am Wasser" full: the angler's hat (an outfit, the editor, the shelf; and the koi ball)
    REWARD_MASTER_PLATE = 17,   ///< the page "Meisterlöcher" full: a golden plate on the shelf (and the ball "Meistergold")
    REWARD_TOUR_SCARF = 18,   ///< the page "Auf der Tour" full: the tour's scarf (an outfit, the editor, the shelf)
    REWARD_COUNT           ///< how many (the numbers may have gaps: a gap has no page and is never earned)
};

/** @brief One album reward. */
struct AlbumRewardS
{
    const char *m_nameDe = "";   ///< what it is (German)
    const char *m_nameEn = "";   ///< ... (English)
    const char *m_descDe = "";   ///< a line about it (German)
    const char *m_descEn = "";   ///< ... (English)
};

/**
 * @param[in] r  AlbumRewardE (clamped)
 * @return the reward
 */
const AlbumRewardS &albumReward( int r );

/**
 * @param[in] theme  a landscape
 * @return the animals that live there (album kinds, CritterKindE as int; the dachshund caddie, the owl and the fireflies
 *         of the evening count only for "all animals")
 */
std::vector<int> themeCritters( ThemeE theme );

/**
 * @param[in] theme  a landscape
 * @return how many of its animals are in the album
 */
int themeCrittersFound( ThemeE theme );

/**
 * @param[in] r  AlbumRewardE
 * @return its animals are all in the album (the golden trail: every animal; the sticker book's rewards: their page
 *         full, every page for the sticker frame)
 */
bool albumRewardEarned( int r );

/**
 * @param[in] r  AlbumRewardE
 * @return it may be used: earned, or "Alles freigeschaltet" is on (then it is marked as an album reward)
 */
bool albumRewardOpen( int r );

/** @brief Announces rewards earned since the last call (a toast each, once; kept as "reward:<n>" in the stats). */
void albumRewardsCheck();

/** @return the golden ball trail is open and switched on (settings golden_trail) */
bool goldenTrailOn();

}   // namespace evergreen
