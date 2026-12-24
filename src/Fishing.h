/**
 * @file Fishing.h
 * @brief Fishing on the walk ("Angeln"), the part without a window: what swims where (the twelve catches of the sticker
 *        page "Am Wasser"), where a golfer can sit by the water, and the calm game itself: cast with a slow bar, wait,
 *        the float twitches, then dives right down (press then), reel in by holding and letting go inside a wide zone.
 *        Nothing is ever lost by a miss, every fish goes back into the water.
 *
 * WalkFishing.cpp shows it on the walk (figure, rod, line, float, companion, HUD), GolferFishing.cpp has the figure's
 * poses, FishMesh.cpp the fish and the tackle, StickerArtFish.cpp the stickers, Sim_Fishing.cpp proves in the suite
 * "fishing" that every catch of the page can really be caught.
 *
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "Rng.h"
#include "Terrain.h"

#include <string>
#include <vector>

namespace evergreen
{

struct SettingsS;
struct StickerS;

/** @brief The kinds of water (bits: where a catch lives). */
enum FishWaterE : unsigned
{
    WATER_POND = 1,    ///< a pond or a lake
    WATER_BROOK = 2,   ///< a brook
    WATER_RIVER = 4,   ///< the river (Rebenhang)
    WATER_SEA = 8,     ///< the sea (Dünenkamm)
    WATER_ANY = 15     ///< all of them
};

/** @brief The catches, in the order of the sticker page (saved by their ids, not by these numbers). */
enum class FishE : int
{
    ROACH = 0,   ///< Rotauge
    PERCH,       ///< Flussbarsch
    CARP,        ///< Karpfen
    PIKE,        ///< Hecht
    TROUT,       ///< Bachforelle
    CATFISH,     ///< Wels
    KOI,         ///< Koi
    MACKEREL,    ///< Makrele
    FLOUNDER,    ///< Flunder
    SHOE,        ///< an old shoe
    GOLF_BALL,   ///< a lost golf ball
    BOTTLE,      ///< a message in a bottle
    COUNT        ///< how many
};
constexpr int FishCount = static_cast<int>( FishE::COUNT );   ///< how many catches there are

/** @brief One catch: its names, where and when it bites, how long it gets. */
struct FishS
{
    const char *m_id;        ///< short id (the album's "fish:<id>", the settings' "fish_cm_<id>")
    const char *m_nameDe;    ///< name (German)
    const char *m_nameEn;    ///< ... (English)
    const char *m_howDe;     ///< where and when (the sticker's line, German)
    const char *m_howEn;     ///< ... (English)
    unsigned    m_water;     ///< FishWaterE bits
    int         m_theme;     ///< only in this landscape (ThemeE), -1 anywhere
    unsigned    m_seasons;   ///< bits of SeasonE (1 spring .. 8 winter)
    unsigned    m_moods;     ///< bits of MoodE (1 morning .. 8 evening)
    float       m_min;       ///< its smallest length (cm)
    float       m_max;       ///< ... its longest
    float       m_weight;    ///< how often it bites, against the others
    float       m_bite;      ///< how long the float stays under (s)
    float       m_lively;    ///< how much the zone wanders while reeling in (0 .. 1)
    bool        m_find;      ///< not a fish: a find (kept, no record)
};

/**
 * @param[in] f  FishE as a number (clamped)
 * @return the catch
 */
const FishS &fishInfo( int f );

/**
 * @param[in] f  FishE as a number
 * @return its name in the language in use
 */
const char *fishName( int f );

/** @brief Where and when somebody fishes. */
struct FishTimeS
{
    unsigned m_water = WATER_POND;         ///< the water (one FishWaterE bit)
    ThemeE   m_theme = ThemeE::PARKLAND;   ///< the course's landscape
    int      m_season = 1;                 ///< SeasonE as a number (0 .. 3)
    int      m_mood = 1;                   ///< MoodE as a number (0 .. 3)
};

/**
 * @param[in] f     FishE as a number
 * @param[in] when  where and when
 * @return it bites there and then
 */
bool fishBites( int f, const FishTimeS &when );

/** @brief A place by the water where a golfer sits and fishes. */
struct FishSpotS
{
    Vector3  m_seat{};               ///< where the golfer sits (on the ground, or on the jetty's deck)
    Vector3  m_from{};               ///< where the golfer steps from (jetty: its start on the bank)
    float    m_yaw = 0.0f;           ///< facing the water (rad from +z towards +x)
    bool     m_jetty = false;        ///< at the end of a jetty, the legs hanging over the edge
    float    m_level = 0.0f;         ///< the water's level in front
    unsigned m_water = WATER_POND;   ///< which water (one FishWaterE bit)
    float    m_near = 2.0f;          ///< the shortest cast (m from the seat)
    float    m_far = 5.0f;           ///< the longest (open water up to there)
    bool     m_marked = false;       ///< one of the hole's fishing places (fishPlaces(): a bucket stands there)

    /** @return the way the golfer faces (unit, level) */
    Vector3 forward() const;
    /** @return the point on the water a cast of a strength (0 .. 1) reaches */
    Vector3 floatAt( float cast ) const;
};

/**
 * @brief Looks for a place to sit and fish near a point: the end of a jetty, or the bank where the water is open,
 *        deep enough for a float and close to the seat.
 * @param[in]  t      the hole
 * @param[in]  at     the golfer (x, z)
 * @param[in]  reach  how far the water (or the jetty's start) may be (m)
 * @param[out] out    the place
 * @return there is one
 */
bool fishSpotNear( const Terrain &t, Vector2 at, float reach, FishSpotS &out );

/**
 * @brief The hole's fishing places (at most three): jetties first, then good banks near the line of play, well apart.
 * @param[in] t  the hole
 * @return the places (m_marked set), nearest the tee first
 */
std::vector<FishSpotS> fishPlaces( const Terrain &t );

/**
 * @brief The place as somebody sits there: on a jetty at the planks' end, a little to the lead side (the companion has
 *        the other half).
 * @param[in] s     the place
 * @param[in] lead  the golfer's lead side (unit, level)
 * @return the place with its seat moved
 */
FishSpotS fishSeated( const FishSpotS &s, Vector3 lead );

/**
 * @brief Where the companion sits: on the trail side, clear of the rod, as far down the bank as it stays dry; on a jetty
 *        on the planks' other half.
 * @param[in] t      the hole
 * @param[in] s      the place, fishSeated()
 * @param[in] trail  the golfer's trail side (unit, level)
 * @return its place (on a jetty with the deck's height)
 */
Vector3 fishPetSeat( const Terrain &t, const FishSpotS &s, Vector3 trail );

/**
 * @param[in] places  the hole's fishing places
 * @param[in] x       a point
 * @param[in] z       ... (m)
 * @return it lies where a float is cast from one of them: no reeds and lily pads there (Scenery.cpp)
 */
bool fishLane( const std::vector<FishSpotS> &places, float x, float z );

/** @brief The game's steps. */
enum class FishStepE : int
{
    READY = 0,   ///< the rod in both hands, the bar goes calmly to and fro: press to cast
    CAST,        ///< the rod swings, the float flies out and lands
    WAIT,        ///< the float bobs; now and then it twitches
    BITE,        ///< the float is right under: press
    REEL,        ///< hold and let go inside the zone
    LAND,        ///< the catch comes out of the water into the hands
    SHOW,        ///< held up: the name, the length
    RELEASE      ///< the fish slips back into the water (a find goes into the pocket)
};

/** @brief What happened in a frame (bits; sounds, rumble, the companion, the tests). */
enum FishEventE : unsigned
{
    FISH_EV_CAST = 1,         ///< the rod swings
    FISH_EV_SPLASH = 2,       ///< the float lands
    FISH_EV_NIBBLE = 4,       ///< a twitch
    FISH_EV_BITE = 8,         ///< the float dives
    FISH_EV_HOOK = 16,        ///< pressed in time
    FISH_EV_MISS = 32,        ///< too late: it let go (the float comes up, the waiting goes on)
    FISH_EV_EARLY = 64,       ///< pressed at a twitch: startled (the waiting goes on)
    FISH_EV_SLIP = 128,       ///< slipped off while reeling in (back to READY)
    FISH_EV_LAND = 256,       ///< out of the water
    FISH_EV_SHOW = 512,       ///< held up (the album and the records are written now)
    FISH_EV_RELEASE = 1024,   ///< let go
    FISH_EV_HOME = 2048       ///< back in the water (or in the pocket): the splash
};

/** @brief How the bar's rhythm, the bite and the zone are made (seconds and shares; the suite plays with them too). */
struct FishRulesS
{
    static constexpr float BarTime = 1.9f;     ///< the bar from one end to the other (s)
    static constexpr float CastTime = 1.25f;   ///< the cast from the press to the splash (s)
    static constexpr float CastFly = 0.62f;    ///< ... the float leaves the rod here (share)
    static constexpr float LandTime = 1.0f;    ///< out of the water into the hands (s)
    static constexpr float GiveTime = 1.7f;    ///< let go: leaning down, the fish slips off (s)
    static constexpr float GiveAt = 0.62f;     ///< ... it leaves the hands here (share)
    static constexpr float ZoneHalf = 0.20f;   ///< half the comfortable zone's width (share of the gauge)
    static constexpr float ReelTime = 3.6f;    ///< inside the zone, from the float to the bank (s)
    static constexpr float SlipTime = 5.0f;    ///< this long outside in one go and it slips off (s)
    static constexpr float Rise = 0.42f;       ///< the marker up while held (1/s)
    static constexpr float Fall = 0.34f;       ///< ... down when let go (1/s)
};

/** @brief The game's state. */
struct FishingS
{
    FishStepE m_step = FishStepE::READY;   ///< where it is
    float     m_time = 0.0f;               ///< seconds in this step
    float     m_clock = 0.0f;              ///< seconds since sitting down
    float     m_bar = 0.0f;                ///< READY: the bar's marker 0 .. 1 (0.5 the middle)
    float     m_cast = 0.5f;               ///< the last cast's strength 0 .. 1 (how far)
    float     m_good = 0.0f;               ///< ... how near the middle it was pressed 0 .. 1 (a longer fish)
    int       m_fish = 0;                  ///< what bites next (FishE)
    float     m_cm = 0.0f;                 ///< ... its length
    float     m_biteAt = 0.0f;             ///< WAIT: the bite comes at this m_time
    float     m_nibble[3] = {};            ///< ... the twitches before it (m_time; <= 0 none)
    float     m_dip = 0.0f;                ///< the float under water: 0 bobbing .. 0.4 a twitch .. 1 right down
    float     m_mark = 0.0f;               ///< REEL: the marker 0 .. 1
    float     m_zone = 0.5f;               ///< ... the zone's middle
    float     m_home = 0.0f;               ///< ... how far in the catch is 0 .. 1
    float     m_out = 0.0f;                ///< ... seconds outside the zone in one go
    bool      m_inside = false;            ///< ... the marker is in the zone now
    bool      m_hold = false;              ///< ... the button is held now
    bool      m_new = false;               ///< SHOW: its first time
    bool      m_record = false;            ///< ... longer than ever
    int       m_misses = 0;                ///< bites missed in a row (the float stays under longer then)
    int       m_catches = 0;               ///< landed since sitting down
    int       m_note = 0;                  ///< the bottle's message
    Rng       m_rng{ 1 };                  ///< its dice
};

/**
 * @brief Sits down: READY, with dice of its own.
 * @param[out] s     the state
 * @param[in]  seed  the dice
 */
void fishStart( FishingS &s, uint64_t seed );

/**
 * @brief A step of the game.
 * @param[in,out] s         the state
 * @param[in]     when      where and when
 * @param[in,out] settings  the album and the records (nullptr: none kept, everything counts as new)
 * @param[in]     dt        seconds
 * @param[in]     press     the action was pressed this frame
 * @param[in]     hold      ... is held
 * @return what happened (FishEventE bits)
 */
unsigned fishUpdate( FishingS &s, const FishTimeS &when, SettingsS *settings, float dt, bool press, bool hold );

/**
 * @brief What the computer would do now (the demo, the suite).
 * @param[in]  s      the state
 * @param[out] press  press
 * @param[out] hold   hold
 */
void fishHands( const FishingS &s, bool &press, bool &hold );

/**
 * @brief Chooses what bites: everything that lives there and then by its weight, what is still missing on the page
 *        more often.
 * @param[in]     when      where and when
 * @param[in]     settings  the album (nullptr: none)
 * @param[in,out] rng       the dice
 * @return FishE as a number (there is always the old shoe)
 */
int fishChoose( const FishTimeS &when, const SettingsS *settings, Rng &rng );

/**
 * @param[in] s  the settings
 * @param[in] f  FishE as a number
 * @return the longest one caught (cm; 0 none)
 */
float fishRecord( const SettingsS &s, int f );

/**
 * @param[in] s  the settings
 * @return how many of the page's twelve are found
 */
int fishFound( const SettingsS &s );

/**
 * @param[in] f   FishE as a number
 * @param[in] cm  its length
 * @return the length as shown ("42 cm", the shoe's size)
 */
std::string fishLength( int f, float cm );

/**
 * @brief The twelve stickers of the page "page:fish" (Stickers.cpp asks for them).
 * @param[out] out  they are appended
 */
void fishStickers( std::vector<StickerS> &out );

/**
 * @param[in] sticker  a sticker's id
 * @param[in] s        the settings
 * @return for a catch's sticker its record and how often ("Rekord: 42 cm · 3-mal gefangen"), "" for any other
 */
std::string fishBookLine( const std::string &sticker, const SettingsS &s );

/**
 * @param[in] n  which (any number)
 * @return a bottle's message in the language in use
 */
const char *fishNote( int n );

}   // namespace evergreen
