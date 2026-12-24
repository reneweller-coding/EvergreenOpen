/**
 * @file Feasts.h
 * @brief The feasts through the year beside Christmas time (Xmas.h): New Year's Eve, Easter, the lantern festival and
 *        the player's birthday. No GPU in here: which feast is on, what it does to "as the course" (season, light), what
 *        its moments give, and the state the round shares with the layers (the finale's fireworks, the Easter basket).
 *
 * The rules:
 * - Settings: `feast_auto` 0 automatic (the date) or 1 off, `feast_pick` a feast the player switched on by hand
 *   (0 none, else FeastE + 1), `feast_birth_day` and `feast_birth_month` (0: not told). `--feast NAME` (newyear, easter,
 *   lantern, birthday, none) overrides them for a run.
 * - Sims, demos and every hidden run never look at the date nor at the settings: there a feast is on with `--feast` only.
 * - New Year's Eve lies in Christmas time and comes on top of it. Easter or the lantern festival picked by hand put an
 *   automatic Christmas aside (no eggs in the snow); the key `xmas` set to on keeps it.
 * - Where the player says "As the course", Easter is spring and the lantern festival is autumn with evening light.
 * - What stands on the ground (snowmen, presents, posts, the lucky pig) is solid (Obstacles.h). In the daily round nothing of
 *   it stands there at all: every device plays the same hole, whatever its feasts.
 *
 * Game::loadHole() and Cosy::loadGarden() ask feastsBegin() whenever a hole is built; feastActive() is what is shown.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Round.h"

#include <string>

namespace evergreen
{

/** @brief The feasts (Christmas is Xmas.h's). */
enum class FeastE : int
{
    NEW_YEAR = 0,   ///< 30 December to 1 January: fireworks after the round's last hole, a lucky pig
    EASTER,         ///< a week before Easter Sunday to Easter Monday: painted eggs to find, a hare
    LANTERN,        ///< 1 to 15 November: paper lanterns
    BIRTHDAY,       ///< the player's own day: a cake, balloons, party hats
    COUNT           ///< how many
};

/** @brief A day of a year. */
struct DayS
{
    int m_year = 2026;   ///< the year
    int m_month = 1;     ///< 1 .. 12
    int m_day = 1;       ///< 1 .. 31
};

/** @brief What is celebrated. */
struct FeastStateS
{
    bool m_on[static_cast<int>( FeastE::COUNT )] = {};   ///< by FeastE
    bool m_xmas = false;                                 ///< Christmas time (Xmas.h) goes with it

    /** @return the same in everything */
    bool operator==( const FeastStateS & ) const = default;
};

/**
 * @brief Easter Sunday of the Gregorian calendar (the anonymous computus).
 * @param[in] year  the year (1583 or later)
 * @return the day
 */
DayS easterSunday( int year );

/** @return the days of a month (28 .. 31) */
int daysInMonth( int year, int month );

/** @return the days from a to b (negative: b lies before a) */
int daysBetween( const DayS &a, const DayS &b );

/**
 * @param[in] f        a feast
 * @param[in] d        a day
 * @param[in] birthDay, birthMonth  the birthday (0: not told); a day the month does not have is its last one (29 February)
 * @return the feast is celebrated on that day
 */
bool feastDate( FeastE f, const DayS &d, int birthDay = 0, int birthMonth = 0 );

/**
 * @brief What is celebrated in a run.
 * @param[in] s         the settings (feast_*, xmas)
 * @param[in] o         the command line (--feast, --xmas)
 * @param[in] scripted  a sim, a demo or a hidden run: only the switches count
 * @param[in] today     the date
 * @return the feasts and Christmas
 */
FeastStateS feastsDecide( const SettingsS &s, const LaunchS &o, bool scripted, const DayS &today );

/**
 * @brief Works out what is celebrated now (Christmas too: xmasActive()) and keeps it.
 * @param[in] s  the settings
 * @param[in] o  the command line
 * @return it changed since the last call (what is decorated must be built again)
 */
bool feastsBegin( const SettingsS &s, const LaunchS &o );

/** @return the feast is being celebrated */
bool feastActive( FeastE f );

/** @brief Sets a feast directly (the sims). */
void setFeastActive( FeastE f, bool on );

/**
 * @brief "As the course" at a feast: Easter is spring, the lantern festival autumn; Christmas time winter (xmasSeasonWish()).
 * @param[in] wish  the season wished for (-1: as the course)
 * @return the wish to resolve
 */
int feastSeasonWish( int wish );

/**
 * @brief "As the course" for the light: the lantern festival is played into the evening; the terrace at New Year's Eve and at
 *        the lantern festival is always seen in the evening.
 * @param[in] title  the clubhouse's terrace is shown
 * @param[in] wish   the tee time wished for (-1: the course's own)
 * @return the wish (MoodE as a number, or -1)
 */
int feastMoodWish( bool title, int wish );

/**
 * @brief Whether the feasts' things may stand on the ground of this hole (never in the daily round).
 * @param[in] on  they may
 * @return it changed
 */
bool setFeastGround( bool on );

/** @return the feasts' things stand on the ground */
bool feastGround();

/** @return a feast's name in the language in use */
const char *feastName( FeastE f );

/** @return a greeting for the title ("Prosit Neujahr!"), or nullptr when no feast is on (the birthday comes first) */
const char *feastGreeting();

/** @return the name on the command line ("newyear") */
const char *feastKey( FeastE f );

/** @return when it is this year, for the options page ("30. Dezember bis 1. Januar") */
std::string feastWhen( FeastE f, const DayS &today, int birthDay, int birthMonth );

/** @return today by the system's clock */
DayS today();

// ---- what they give ----

/** @brief A present of a feast for good (stats "feast:<key>"). */
enum class FeastGiftE : int
{
    SPARKS = 0,   ///< the trail "Funken": a hole at New Year's Eve
    EASTER_EGG,   ///< the ball "Osterei": twelve eggs in the basket
    LAMPION,      ///< the ball "Lampion": a hole at the lantern festival
    COUNT         ///< how many
};

constexpr int FeastEggsForBall = 12;      ///< so many eggs found (over all the rounds) give the ball
constexpr int FeastEggsForSticker = 30;   ///< ... the full basket's sticker

/** @return the present is in the bag */
bool feastGift( const SettingsS &s, FeastGiftE g );

/**
 * @brief A hole finished in a real round (recordHole()): the presents and the sticker page's moments of it.
 * @param[in,out] s    the settings
 * @param[in]     par  the hole's par
 * @param[in]     h    its score
 */
void feastHoleMoments( SettingsS &s, int par, const HoleScoreS &h );

// ---- the Easter basket (FeastDecor.cpp counts, FeastHud.cpp shows) ----

/** @brief The basket on this hole. */
struct BasketS
{
    int   m_found = 0;      ///< eggs found here
    int   m_hidden = 0;     ///< eggs on the hole (0: no Easter here)
    float m_age = 99.0f;    ///< seconds since the last one was found
    float m_shown = 0.0f;   ///< seconds this hole has been played
    bool  m_open = true;    ///< eggs may be found now (the game sets it: not while a computer rival plays)
    bool  m_real = false;   ///< ... and count in the book (a real round or walk)
    bool  m_foot = false;   ///< on foot (the walk): one has to step close
};

/** @return the basket */
BasketS &feastBasket();

/**
 * @brief An egg found: counted in the settings (stats "feast:eggs"), with its presents and stickers.
 * @param[in,out] s  the settings (null: only this hole's basket)
 */
void feastEggFound( SettingsS *s );

/** @return the feasts being celebrated */
const FeastStateS &feastsNow();

// ---- the finale: the fireworks over the round's last hole (Game.cpp, FeastDecor.cpp) ----

constexpr float FinaleWait = 17.0f;   ///< so long the last hole stays for the fireworks (a press goes on at once)
constexpr float FinaleFirst = 1.7f;   ///< the first rocket starts so long after the last putt: the dusk falls first
constexpr float FinaleShow = 14.5f;   ///< the show's length; quiet single ones follow behind the scorecard

/** @brief How the finale is seen: the camera stands by the green and looks up over the flag where the fewest trees are. */
struct FinaleStageS
{
    Vector3 m_pos{};           ///< the camera
    Vector3 m_target{};        ///< what it looks at
    Vector3 m_centre{};        ///< the middle of the fireworks
    float   m_ground = 0.0f;   ///< the rockets start at this height
};

/**
 * @brief Finds the finale's view of a hole (pure: the suite checks it on every hole).
 * @param[in] t       the hole
 * @param[in] golfer  the golfer's feet (kept in the picture where it can be, never in front of the lens)
 * @return the stage
 */
FinaleStageS feastFinaleView( const Terrain &t, Vector3 golfer );

/** @brief The round is over: the fireworks begin (forgotten when a hole is loaded). */
void feastFinaleStart( const FinaleStageS &stage );

/** @return the running finale's stage */
const FinaleStageS &feastFinaleStage();

/** @brief No fireworks. */
void feastFinaleStop();

/** @return once a finale: the first flowers have opened (the sticker) */
bool feastFinaleSeen();

/** @return seconds since they began, negative: none */
float feastFinaleTime();

/** @brief Moves the finale's clock on. */
void feastFinaleUpdate( float dt );

}   // namespace evergreen
