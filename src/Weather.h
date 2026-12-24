/**
 * @file Weather.h
 * @brief The round's weather, always cosy: clear, fair with puffy clouds, breezy, a light summer rain that passes (the
 *        sun breaks through, a rainbow follows), morning mist that lifts during the round, golden hour, and a light
 *        drizzle (autumn and mountain courses only). Also the time passing over a round: the sun moves a little from
 *        hole 1 to 18 within the course's mood (or the tee time chosen in the setup).
 *
 * One weather per round, chosen from the course's landscape and mood with a seed, or wished for (SettingsS::m_weather,
 * --weather N, env EVERGREEN_WEATHER=N). Game calls weatherForHole() once a hole is loaded; the renderer turns the
 * hole's light into the weather's light (weatherLight()) every frame; the effects draw rain, splashes and things
 * drifting on the wind; the ball reads activeConditions() (rain: slower, softer greens and fairways); the wind reads
 * it too (breezy: stronger gusts). The HUD shows weatherHud().
 *
 * @author Rene Weller
 */
#pragma once

#include "Course.h"
#include "MathUtil.h"
#include "Season.h"

#include <string>

namespace evergreen
{

struct LightS;

/** @brief The weathers. */
enum class WeatherE : int
{
    CLEAR = 0,          ///< a clear sky, a few wisps
    FAIR = 1,           ///< fair: puffy clouds drifting, their shadows on the ground
    BREEZY = 2,         ///< breezy: fast clouds, trees and flags in the wind, stronger gusts
    SUMMER_RAIN = 3,    ///< light summer showers that pass: the sun breaks through, a rainbow afterwards
    MORNING_MIST = 4,   ///< mist in the hollows that lifts during the round
    GOLDEN_HOUR = 5,    ///< a low, warm, golden sun
    DRIZZLE = 6,        ///< a light, fine drizzle (autumn and mountain courses only)
    COUNT               ///< how many
};

/** @return how many weathers there are (menu rows: 0 .. weatherCount() - 1, plus "-1: as the course likes") */
int weatherCount();

/**
 * @param[in] w  a weather (WeatherE as a number; -1: "the course's", chosen per round)
 * @return its name in the language in use ("Sommerregen" / "Summer rain"; -1: "Wie der Platz" / "As the course likes")
 */
const char *weatherName( int w );

/**
 * @param[in] w      a weather
 * @param[in] theme  a landscape
 * @return the weather can happen there (drizzle only in the autumn woods and the mountains)
 */
bool weatherAllowed( WeatherE w, ThemeE theme );

/**
 * @brief The weather of a round, chosen like the course's sky likes it (links: often breezy; lakes and orchard
 *        mornings: mist; autumn: golden hours and drizzle ...).
 * @param[in] theme  the landscape
 * @param[in] mood   the light (tee time): mist only in the morning, golden hour never at midday
 * @param[in] seed   the round's seed
 * @return the weather
 */
WeatherE chooseWeather( ThemeE theme, MoodE mood, unsigned seed );

/**
 * @brief How the weather plays: small, and the HUD shows it. Every factor is 1 in clear weather (the sims see that).
 */
struct ConditionsS
{
    float m_roll = 1.0f;     ///< the rolling resistance on grass (> 1: the ball rolls out less)
    float m_bounce = 1.0f;   ///< the bounce kept on grass (< 1: softer, the ball stops sooner)
    float m_gusts = 1.0f;    ///< the wind's gustiness (> 1: stronger gusts)
    float m_wind = 1.0f;     ///< the wind's mean speed
    float m_fairwayRoll = 1.0f;   ///< the rolling resistance on fairways and tees on top of m_roll (winter: firm, < 1)
};

/**
 * @return how the ground and the wind play now (Ball.cpp's weather hook and Wind::reset() read it; all 1 unless a
 *         round's weather was set: the sim suites play in clear weather)
 */
const ConditionsS &activeConditions();

/**
 * @brief Sets the conditions directly (the checks).
 * @param[in] c  the conditions
 */
void setActiveConditions( const ConditionsS &c );

/** @brief What the HUD shows of the weather (the HUD's owner draws it, e.g. with the lie text). */
struct WeatherHudS
{
    int         m_weather = 0;      ///< WeatherE as a number
    std::string m_name;             ///< "Sommerregen" / "Summer rain"
    std::string m_condition;        ///< a short line of how it plays ("Grüns langsamer" / "Greens slower"), "" none
    int         m_rollPercent = 0;  ///< the roll on grass compared with dry weather (-15: 15 % less), 0 none
    int         m_bouncePercent = 0;///< the bounce on grass (-15: 15 % less), 0 none
    int         m_gustPercent = 0;  ///< the gusts (+60: 60 % stronger), 0 none
    bool        m_wet = false;      ///< the grass is wet (rain, drizzle)
    float       m_rain = 0.0f;      ///< how hard it rains now, 0..1
    bool        m_rainbow = false;  ///< a rainbow shows
};

/** @param[in] clock  seconds into a summer-rain round's shower cycle (170 s) @return the rain 0..1 then (for the sound test) */
float showerRainAt( float clock );

/** @param[in] clock  as showerRainAt() @return the rainbow 0..1 then */
float showerBowAt( float clock );

/** @return the weather for the HUD (the round's weather; m_weather 0 and empty strings before any round) */
WeatherHudS weatherHud();

/**
 * @brief A hole is loaded: picks the round's weather if it has none yet and sets the hole's weather, its conditions
 *        and the sun's progress over the round. Call before the hole's light and wind are made (lightFor(),
 *        HolePlay::start()).
 * @param[in] current  the round's weather so far (RoundS::m_weather; -1: none chosen yet)
 * @param[in] wish     the player's wish (SettingsS::m_weather or --weather; -1: as the course likes)
 * @param[in] theme    the course's landscape
 * @param[in] mood     the light it is played in (the course's mood or the tee time)
 * @param[in] hole     the hole's number on the course, 0-based (0 .. 17: the sun's progress)
 * @param[in] seed     the round's seed (0: one from the clock: every round its own weather)
 * @return the round's weather (store it in RoundS::m_weather)
 */
int weatherForHole( int current, int wish, ThemeE theme, MoodE mood, int hole, unsigned seed );

/**
 * @brief The season of the round (Season.h): call before weatherForHole(). Winter turns rain into snowfall, keeps
 *        the grass dry and makes the fairways firmer (ConditionsS::m_fairwayRoll); its light is cold but cosy, the
 *        other seasons shift the light a little (only where the course's own look is another season).
 * @param[in] season  the season shown
 * @param[in] native  the course's own season (nativeSeason())
 */
void weatherSetSeason( SeasonE season, SeasonE native );

/**
 * @param[in] w  a weather (WeatherE as a number)
 * @return its name as the round shows it: in winter the showers are snow ("Schneeschauer" / "Snow showers")
 */
const char *weatherShownName( int w );

/** @return the same for a season that is not shown yet (the daily round's page) */
const char *weatherShownName( int w, SeasonE season );

/**
 * @brief The night (the tee time "Nacht", Night.h): call before weatherForHole(); only an evening round turns into it.
 * @param[in] night  play at night
 */
void weatherSetNight( bool night );

/** @brief Calm weather again (the title, the menus' pages). */
void weatherReset();

/**
 * @brief Moves the weather's clock on (showers come and go, the mist lifts). The effects layer calls it every frame.
 * @param[in] dt  seconds
 */
void weatherUpdate( float dt );

/**
 * @brief The wind the weather's things drift in (Scenery::setWind() passes it on).
 * @param[in] wind  the air's velocity (m/s)
 */
void weatherSetWind( Vector3 wind );

/** @brief The weather as it is this moment (the effects and the renderer read it). */
struct WeatherNowS
{
    WeatherE m_weather = WeatherE::CLEAR;   ///< the round's weather
    ThemeE   m_theme = ThemeE::PARKLAND;    ///< the landscape
    float    m_rain = 0.0f;                 ///< rain falling, 0..1
    float    m_wet = 0.0f;                  ///< the grass's sheen, 0..1
    float    m_rainbow = 0.0f;              ///< the rainbow, 0..1
    float    m_mist = 0.0f;                 ///< the weather's own mist, 0..1
    float    m_breeze = 0.0f;               ///< extra wind for the trees, the grass and the drifting things, 0..1
    float    m_progress = 0.0f;             ///< the round's time of day, 0 (hole 1) .. 1 (hole 18)
    SeasonE  m_season = SeasonE::SUMMER;    ///< the season (weatherSetSeason())
    SeasonE  m_native = SeasonE::SUMMER;    ///< the course's own season
    float    m_snow = 0.0f;                 ///< snow falling, 0..1 (winter)
    float    m_dusk = 0.0f;                 ///< the evening round's twilight, 0 (day) .. 1 (stars, lit windows, fireflies)
    Vector3  m_wind{};                      ///< the hole's mean wind (m/s)
    float    m_clock = 0.0f;                ///< the weather's clock (s)
    bool     m_active = false;              ///< a round's weather is set (else calm)
    bool     m_night = false;               ///< the tee time "Nacht": moon and stars over the whole round (Night.h)
    float    m_deep = 0.0f;                 ///< the night coming over a day's hole for the fireworks, 0..1 (weatherRaiseDusk())
};

/** @return the weather now */
const WeatherNowS &weatherNow();

/**
 * @brief The hole's light as the weather and the time of day make it now: clouds, rain, the mist, the sun's place.
 * @param[in] base  the hole's light (lightFor())
 * @return the light to draw with
 */
LightS weatherLight( const LightS &base );

/**
 * @brief The dusk falls while a hole is shown (New Year's fireworks, Feasts.h): raises WeatherNowS::m_dusk until the next hole.
 * @param[in] dusk   at least this much, 0 .. 1
 * @param[in] night  how far the night itself has come over it, 0 .. 1 (a dark, clear sky; showers thin out)
 */
void weatherRaiseDusk( float dusk, float night = 0.0f );

}   // namespace evergreen
