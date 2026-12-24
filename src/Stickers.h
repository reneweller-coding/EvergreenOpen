/**
 * @file Stickers.h
 * @brief The sticker book: the album as pages of stickers. A page per course holds the animals of its landscape (the
 *        same animals as its album reward, CritterAlbum.h), three pages hold the moments (lovely shots, special
 *        rounds, days out). Window-free: the menu draws the pages (MenuStickers.cpp), the art is StickerArt.h.
 *
 * A sticker is "found" when its album entry is (albumFound(): "critter:<kind>", "moment:<id>", kept in
 * SettingsS::m_discovered) and "stuck" once the book showed it arriving (stats "stuck:<id>"): a found sticker that is
 * not yet stuck peels off its sheet and is pressed onto its page the next time the page is opened.
 *
 * Moments come from the achievements (achievementUnlock() calls stickerFromAchievement()) and from a few things only
 * the round knows (stickerMoment(): a rainbow, a snow round, an evening round under the stars, the hundredth putt
 * holed). A full page earns its album reward: the course pages the existing ones, the moment pages and the whole book
 * four new ones (CritterAlbum.h: REWARD_GOLD_FRAME ... REWARD_STICKER_FRAME). Other features may ask
 * stickerPageComplete( page ) for rewards of their own (a ball colour, a pattern).
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief What a page collects. */
enum class StickerPageKindE : int
{
    COURSE = 0,   ///< the animals of a course's landscape
    MOMENTS       ///< moments of the game
};

/** @brief How a sticker is drawn (StickerArt.h): an animal's face or a moment's icon. */
enum class StickerIconE : int
{
    CRITTER = 0,      ///< the face of a critter kind (m_kind)
    BIRDIE,           ///< a little bird with "-1"
    EAGLE,            ///< an eagle's head
    ACE,              ///< the ball in the cup, a "1"
    CHIP_IN,          ///< a ball dropping into the cup from a hop
    LONG_DRIVE,       ///< a ball with speed lines
    LONG_PUTT,        ///< a dotted line to the cup
    PERFECT,          ///< a sparkling star
    PUTTS_100,        ///< a putter and "100"
    RAINBOW,          ///< a rainbow over a cloud
    SNOW,             ///< a snowman
    STARS,            ///< the moon and stars
    DRY,              ///< an umbrella over a ball (no water)
    UNDER_PAR,        ///< a ribbon with a minus
    FOURSOME,         ///< four little heads
    FULL_18,          ///< the flag with "18"
    CUP,              ///< a trophy
    DAILY,            ///< a calendar leaf
    PRACTICE,         ///< a bucket of balls
    STREAK,           ///< five balls in a row
    OWN_GOLFER,       ///< a paint brush and a face
    GIMME,            ///< a gift with a bow
    SECOND_CHANCE,    ///< a curved arrow
    COURSE_TOUR,      ///< a map with a path
    CHAMPION,         ///< a crown
    PHOTO_POSE,       ///< a little figure with its arms up
    PHOTO_LEAF,       ///< an autumn leaf
    PHOTO_SUNSET,     ///< the sun on the hills
    PHOTO_LANTERN,    ///< a lantern
    PHOTO_BRIDGE,     ///< a footbridge
    PHOTO_BENCH,      ///< a bench
    PHOTO_FLAG,       ///< the flag
    XMAS_GIFT,        ///< a present with a ball-shaped tag
    XMAS_SNOWMAN,     ///< a snowman with a putter
    XMAS_LIGHTS,      ///< a string of fairy lights in the dusk
    XMAS_TREE,        ///< a decorated fir with a flag on top
    XMAS_CANDY,       ///< the candy-cane ball and a candy cane
    XMAS_CAP,         ///< a pointed cap over two eyes
    TEAM_FIVE,        ///< two hands that clap together
    TEAM_ALTERNATE,   ///< one ball, two arrows round it
    TEAM_BEST,        ///< three balls, the middle one with a crown
    TEAM_BIRDIE,      ///< two little birds on a branch
    TEAM_BOTH,        ///< two flags leaning on each other
    TEAM_RESCUE,      ///< a life belt round a ball
    FEAST_FIREWORK,   ///< a flower of light over the hills by night
    FEAST_PIG,        ///< the lucky pig with its clover
    FEAST_EGG,        ///< a painted egg in the grass
    FEAST_BASKET,     ///< the basket full of eggs
    FEAST_HARE,       ///< the Easter hare
    FEAST_LANTERN,    ///< a paper lantern by night
    FEAST_WALK,       ///< a companion's face beside its little lantern
    FEAST_CAKE,       ///< the birthday cake
    FISH,             ///< a catch from the water (m_kind: FishE)
    MASTER,           ///< a master hole's landmark (m_kind: the course; Master.h)
    TOUR,             ///< a moment with the rivals (m_kind: TourStickerE, StoryStickers.h)
    COUNT             ///< how many
};

/** @brief One sticker. */
struct StickerS
{
    std::string  m_id;              ///< its album id ("critter:fox", "moment:ace")
    std::string  m_nameDe;          ///< name (German)
    std::string  m_nameEn;          ///< ... (English)
    std::string  m_howDe;           ///< how it is found / what it shows (German)
    std::string  m_howEn;           ///< ... (English)
    StickerIconE m_icon = StickerIconE::CRITTER;   ///< how it is drawn
    int          m_kind = -1;       ///< CRITTER: the critter kind (CritterKindE); FISH: which (FishE); MASTER: the course; TOUR: which (TourStickerE)
};

/** @brief One page of the book. */
struct StickerPageS
{
    std::string           m_id;       ///< "page:<course id>", "page:shots", "page:rounds", "page:days", "page:photos"
    std::string           m_nameDe;   ///< the page's title (German)
    std::string           m_nameEn;   ///< ... (English)
    StickerPageKindE      m_kind = StickerPageKindE::COURSE;   ///< what it collects
    int                   m_course = -1;   ///< COURSE: the course's index
    int                   m_reward = -1;   ///< the album reward a full page earns (AlbumRewardE), -1 none
    Color                 m_paper{ 250, 244, 228, 255 };       ///< the page's tint
    bool                  m_extra = false;   ///< a seasonal page, or one added later: it does not count for the whole book's reward
    std::vector<StickerS> m_stickers;      ///< its stickers, in the order they are placed
};

/** @return how many pages the book has (the courses' pages first, then the moments') */
int stickerPageCount();

/**
 * @param[in] reward  an album reward (AlbumRewardE)
 * @return the title of the page of moments that earns it, in the language that is set; empty for the animals' rewards
 */
std::string stickerRewardPage( int reward );

/**
 * @param[in] page  0 .. stickerPageCount() - 1 (clamped)
 * @return the page
 */
const StickerPageS &stickerPage( int page );

/**
 * @param[in] id  a page's id ("page:lindenhain", "page:shots" ...)
 * @return its index, or -1
 */
int stickerPageIndex( const std::string &id );

/**
 * @param[in] page  a page's index
 * @return every sticker of the page is found (false for an unknown page)
 */
bool stickerPageComplete( int page );

/**
 * @param[in] pageId  a page's id
 * @return every sticker of the page is found
 */
bool stickerPageComplete( const std::string &pageId );

/**
 * @param[in] page  a page's index
 * @return how many of its stickers are found
 */
int stickerPageFound( int page );

/** @return how many pages are complete */
int stickerPagesComplete();

/**
 * @param[in] full  only the complete ones
 * @return how many pages count for the whole book's reward (all but the seasonal extras)
 */
int stickerBookPages( bool full );

/**
 * @param[in] id  a sticker's id
 * @return it is found (its album entry is)
 */
bool stickerFound( const std::string &id );

/**
 * @param[in] id  a sticker's id
 * @return it is found and the book has shown it arriving
 */
bool stickerStuck( const std::string &id );

/**
 * @brief The book has pressed a sticker onto its page (stats "stuck:<id>").
 * @param[in] id  the sticker's id
 */
void stickerMarkStuck( const std::string &id );

/**
 * @param[in] page  a page's index
 * @return its stickers that are found but not yet stuck, in page order
 */
std::vector<int> stickerPageArrivals( int page );

/** @return how many stickers wait to be stuck in the whole book */
int stickerArrivalsWaiting();

/**
 * @brief A moment happened: its sticker is found (kept, a toast "Neuer Sticker!", the rewards looked at).
 * @param[in] id  the moment's id without "moment:" ("rainbow", "snow_round", "starry_evening", "putts_100" ...)
 * @return newly found
 */
bool stickerMoment( const std::string &id );

/**
 * @brief An achievement was unlocked: the moment that belongs to it is found (no-op for the others).
 * @param[in] id  the achievement's id
 */
void stickerFromAchievement( const std::string &id );

/** @brief Finds the moments the settings already earn (achievements of older saves, counters such as putts_holed). */
void stickersCheck();

/**
 * @brief A sticker's page and place.
 * @param[in]  id    a sticker's id
 * @param[out] page  the first page that holds it
 * @param[out] slot  its place there
 * @return it is in the book
 */
bool stickerWhere( const std::string &id, int *page, int *slot );

}   // namespace evergreen
