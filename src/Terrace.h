/**
 * @file Terrace.h
 * @brief "Terrasse einrichten": the places on the clubhouse's terrace, the pieces that may stand in them, the acorns
 *        that bring new pieces, and what the player chose. No window, no meshes (TerraceItems.h, TerraceDecor.h).
 *
 * The acorns are never kept as a purse: what was earned is worked out from the statistics each time (holes, pars, birdies,
 * minigolf, the stickers found), what was spent from the pieces owned. So everything played before counts, and nothing
 * can count twice, whatever backup is restored. Nothing ever gets lost, wears out or costs money.
 *
 * Settings (all in SettingsS::m_stats): `terrace_own:<item id>` 1, `terrace_at:<place id>` the piece's number (TerraceItemE,
 * 0 none; missing: as it was), `terrace_turn:<place id>` steps turned, `terrace_all` 1: every piece at once,
 * `terrace_mine:<place id>` the player's own arrangement while "as it was" is shown (the piece + 1000 a step turned).
 *
 * The frame is the clubhouse's (Clubhouse.cpp): the floor is y = 0, +z looks out over the course, +x is the LEFT.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace evergreen
{

/** @brief The places (their ids are kept in the settings; the order is the page's). */
enum class TerracePlaceE : int
{
    BASKET = 0,   ///< in front, where a companion's bed fits
    BOARD,        ///< beside the notice board
    LAWN,         ///< a grassy hump beyond the railing
    RAILTOP,      ///< on the railing
    TABLE,        ///< on the table
    BENCH,        ///< at the railing behind the table
    SUN,          ///< the open floor on the right
    CORNER,       ///< the railing's right corner
    EAVE,         ///< hanging from the veranda's beam
    VERANDA,      ///< under the veranda's roof
    HOUSE,        ///< by the wall between the windows
    WALL,         ///< on the wall over the cat's bench
    NICHE,        ///< under the trophy shelf
    DOOR,         ///< beside the door
    COUNT         ///< how many
};

/** @brief The pieces. The numbers are kept in the settings: append, never renumber. */
enum class TerraceItemE : int
{
    NONE = 0,            ///< the place stays free
    BENCH = 1,           ///< the garden bench (as it was)
    BUSH = 2,            ///< a round bush in a pot (as it was)
    TEA = 3,             ///< the teapot and two cups (as it was)
    FLOWERBOX = 4,       ///< a flower box (as it was)
    LANTERN = 5,         ///< a floor lantern with a candle
    BED_DACHSHUND = 6,   ///< the dachshund's wicker basket
    GOLFBAG = 7,         ///< an old golf bag
    WALLLAMP = 8,        ///< a wall lantern
    HANGBASKET = 9,      ///< a hanging basket of flowers
    DECKCHAIR = 10,      ///< a striped deck chair and a lemonade
    BIRDBATH = 11,       ///< a stone bird bath
    ROCKER = 12,         ///< a rocking chair
    SWINGSEAT = 13,      ///< a garden swing seat
    STRANDKORB = 14,     ///< a hooded beach chair
    PARASOL = 15,        ///< a parasol with a little table
    HAMMOCK = 16,        ///< a hammock
    BARREL = 17,         ///< a barrel with a draughts board
    ROSEBENCH = 18,      ///< a bench under a rose arch
    SUNFLOWERS = 19,     ///< a tub of sunflowers (tulips in spring)
    LEMON = 20,          ///< a little lemon tree
    LAVENDER = 21,       ///< a zinc tub of lavender
    HERBS = 22,          ///< a crate of herbs
    BOUQUET = 23,        ///< a jug of flowers
    PAPERLAMP = 24,      ///< two paper lanterns
    FIREFLIES = 25,      ///< a jar of fireflies
    FIREBOWL = 26,       ///< a fire bowl
    MOONLAMP = 27,       ///< a moon lamp
    BED_BADGER = 28,     ///< the badger's burrow
    BED_FOX = 29,        ///< the fox cub's tent
    BED_HEDGEHOG = 30,   ///< the hedgehog's little house of leaves
    BED_DUCK = 31,       ///< the duck's nest of reeds
    BED_LAMB = 32,       ///< the lamb's bed of hay
    GNOME = 33,          ///< a garden gnome with a golf club
    WINDCHIME = 34,      ///< a wind chime
    RADIO = 35,          ///< an old wireless
    WINDMILL = 36,       ///< a little windmill
    TELESCOPE = 37,      ///< a brass telescope
    CUCKOO = 38,         ///< a cuckoo clock
    PICTURE = 39,        ///< a painting of the first hole
    FLAMINGO = 40,       ///< a garden flamingo
    BARROW = 41,         ///< a wheelbarrow full of flowers
    FEEDER = 42,         ///< a feeding house with a blue tit
    PINWHEELS = 43,      ///< three pinwheels
    CAKE = 44,           ///< a cherry cake
    COUNT                ///< how many (with NONE)
};

constexpr int TerracePlaces = static_cast<int>( TerracePlaceE::COUNT );   ///< how many places
constexpr int TerraceItems = static_cast<int>( TerraceItemE::COUNT );     ///< how many pieces, NONE among them

/** @brief A place: where it is, the room it has, how it is looked at. */
struct TerracePlaceS
{
    const char  *m_id;                  ///< the settings' id
    const char  *m_nameDe, *m_nameEn;   ///< its name
    Vector3      m_at;                  ///< its foot (its hook, its nail)
    float        m_yaw;                 ///< the way a piece's front looks (rad from +z towards +x)
    float        m_round;               ///< the room's radius round the foot (m; 0: a box, m_half)
    Vector3      m_half;                ///< a box's half room along the piece's own x and z (y unused)
    float        m_low, m_high;         ///< the room's lowest and highest point over the foot (m)
    int          m_turns;               ///< in how many steps a piece turns (1: it does not)
    TerraceItemE m_default;             ///< what stood there before the player could choose
    Vector3      m_eye;                 ///< the camera that looks at it
    float        m_lookY;               ///< ... at this height over the foot
};

/** @brief A piece. */
struct TerraceItemS
{
    const char *m_id;                  ///< the settings' id
    const char *m_nameDe, *m_nameEn;   ///< its name
    const char *m_lineDe, *m_lineEn;   ///< a line about it
    int         m_cost;                ///< acorns (0: there from the start)
    int         m_companion;           ///< a bed: whose (CompanionE), else -1
    unsigned    m_places;              ///< where it may stand (bits by TerracePlaceE)
};

/** @brief What stands where. */
struct TerraceLayoutS
{
    int m_item[TerracePlaces] = {};   ///< TerraceItemE per place
    int m_turn[TerracePlaces] = {};   ///< steps turned per place

    bool operator==( const TerraceLayoutS &o ) const = default;
};

/** @brief What a menu page wants the terrace to show (Clubhouse::show()). */
struct TerraceShowS
{
    int m_place = -1;       ///< the place looked at (-1: none)
    int m_item = -1;        ///< a piece shown there though it is not (yet) the player's (-1: what stands there)
    int m_turn = 0;         ///< ... turned
    int m_companion = -1;   ///< the companion on the stage (-1: none)
    int m_trick = -1;       ///< ... its trick (-1: it sits)
};

/**
 * @param[in] p  TerracePlaceE (clamped)
 * @return the place
 */
const TerracePlaceS &terracePlace( int p );

/**
 * @param[in] i  TerraceItemE (clamped)
 * @return the piece
 */
const TerraceItemS &terraceItem( int i );

/** @return the piece may stand there (NONE anywhere) */
bool terraceFits( int item, int place );

/** @brief Guests of the season the pieces make room for (bits). */
enum TerraceGuestE : unsigned
{
    GUEST_SNOWMAN = 1u,   ///< Christmas time's snowman in the garden: the lawn's hump gives way
    GUEST_FEAST =
        2u   ///< a feast's lucky pig, hare, lantern or cake on the boards (ClubhouseFeasts.cpp): what lies in front moves aside
};

constexpr Vector3 WallPennant = { 4.06f, 2.26f,
                                  5.15f };   ///< the team's pennant hangs from here, 0.75 m long (Clubhouse.cpp)
constexpr Vector3 WallCups = { 4.07f, 1.12f,
                               5.45f };   ///< the weekly cups' bracket over the cat's bench (WeekCupShelf.cpp)

/** @return the guests there are just now (Feasts.h, Xmas.h) */
unsigned terraceGuests( bool winter );

/**
 * @brief Where a place is.
 * @param[in] place   the place
 * @param[in] guests  who else is there (TerraceGuestE): a place or two moves aside
 * @return its foot
 */
Vector3 terraceFoot( int place, unsigned guests );

/** @return the way a piece's front looks after some steps of turning (rad) */
float terraceYaw( int place, int turn );

/** @return the terrace as it was */
TerraceLayoutS terraceDefault();

/** @return what the player has standing where (wrong numbers in the settings: as it was) */
TerraceLayoutS terraceLayout( const SettingsS &s );

/**
 * @brief Puts a piece into a place (whether it is owned is the page's business: what stands stays standing).
 * @param[in,out] s      the settings
 * @param[in]     place  the place
 * @param[in]     item   the piece (one that does not fit is ignored)
 * @param[in]     turn   steps turned
 */
void terraceSet( SettingsS &s, int place, int item, int turn );

/** @brief Everything as it was before (the pieces stay yours); the player's own arrangement is kept for terraceMine(). */
void terraceReset( SettingsS &s );

/** @return the player's own arrangement waits: the terrace is as it was after a terraceReset() */
bool terraceHasMine( const SettingsS &s );

/** @brief The player's own arrangement again, as it was before terraceReset(). */
void terraceMine( SettingsS &s );

/** @return nothing differs from the terrace as it was */
bool terraceIsDefault( const SettingsS &s );

/** @return "Alle Stücke sofort" is on */
bool terraceAll( const SettingsS &s );

/** @brief Switches "Alle Stücke sofort"; the acorns and the pieces owned stay as they are. */
void setTerraceAll( SettingsS &s, bool on );

/** @return the piece is the player's own (from the start, or for acorns) */
bool terraceOwned( const SettingsS &s, int item );

/** @return the piece can be placed (owned, or every piece at once) */
bool terraceOpen( const SettingsS &s, int item );

// ---- The acorns ----

constexpr int AcornsHole = 3;      ///< for a hole played
constexpr int AcornsPar = 1;       ///< more for a par
constexpr int AcornsBirdie = 2;    ///< more for a birdie or better
constexpr int AcornsSticker = 3;   ///< for a sticker found
constexpr int AcornsMini = 9;      ///< for a round of minigolf (one a lane)

/** @return the acorns everything played so far has brought */
int terraceEarned( const SettingsS &s );

/** @return the acorns given for the pieces owned */
int terraceSpent( const SettingsS &s );

/** @return the acorns at hand (never below 0) */
int terraceAcorns( const SettingsS &s );

/**
 * @brief Exchanges acorns for a piece.
 * @param[in,out] s     the settings
 * @param[in]     item  the piece
 * @return it is the player's now (false: owned already, or not enough acorns yet)
 */
bool terraceTrade( SettingsS &s, int item );

/** @return how many pieces could be exchanged with the acorns at hand (each on its own) */
int terraceAffordable( const SettingsS &s );

/** @return how many pieces the player owns (of TerraceItems - 1) */
int terraceOwnedCount( const SettingsS &s );

/**
 * @brief What the page offers for a place: free, then the pieces from the start and the owned ones, then the others from
 *        the cheapest on.
 * @param[in] s      the settings
 * @param[in] place  the place
 * @return TerraceItemE numbers
 */
std::vector<int> terraceChoices( const SettingsS &s, int place );

/**
 * @brief The acorns one finished hole brings.
 * @param[in] par       the hole's par
 * @param[in] strokes   its strokes
 * @param[in] pickedUp  not finished: the hole counts, no par
 * @return acorns
 */
int terraceHoleAcorns( int par, int strokes, bool pickedUp );

/**
 * @brief A team's hole: it is nobody's own in the statistics, so its acorns have a counter of their own ("terrace_team").
 * @param[in,out] s         the settings
 * @param[in]     par       the hole's par
 * @param[in]     strokes   the team's strokes
 * @param[in]     pickedUp  the ball was picked up
 */
void terraceTeamHole( SettingsS &s, int par, int strokes, bool pickedUp );

}   // namespace evergreen
