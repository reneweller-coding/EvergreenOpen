/**
 * @file Weather.cpp
 * @brief The round's weather: the choice, the showers' timeline, the mist lifting, the sun's progress over the round,
 *        the light it gives and how the ground plays.
 * @author Rene Weller
 */
#include "Weather.h"

#include "Lang.h"
#include "Renderer.h"
#include "Rng.h"

#include <chrono>
#include <cstdlib>

namespace evergreen
{

namespace
{

ConditionsS g_conditions;   ///< how the ground and the wind play now
WeatherNowS g_now;          ///< the weather this moment
MoodE       g_mood = MoodE::AFTERNOON;
bool        g_night = false;      ///< the night is wished for (weatherSetNight())
float       g_holeClock = 0.0f;   ///< seconds since the hole began (the mist lifts)
float       g_clockSpeed = 1.0f;  ///< EVERGREEN_WEATHER_SPEED (tests: a shower in a few seconds)

/** @return a float from the environment, or a default */
float envFloat( const char *name, float fallback )
{
    const char *v = std::getenv( name );
    return v && *v ? static_cast<float>( std::atof( v ) ) : fallback;
}

/** @return a colour mix */
Vector3 mix3( Vector3 a, Vector3 b, float t )
{
    return { lerpf( a.x, b.x, t ), lerpf( a.y, b.y, t ), lerpf( a.z, b.z, t ) };
}

/** @brief The length of a shower's cycle (s): rain, the sun breaking through, the rainbow, fair weather. */
constexpr float ShowerCycle = 170.0f;

/** @brief The rain of a summer shower at a moment of its cycle, 0..1. */
float showerRain( float u )
{
    return 0.8f * smooth01( u / 8.0f ) * ( 1.0f - smooth01( ( u - 46.0f ) / 14.0f ) );
}

/** @brief How overcast a summer shower's sky is at a moment of its cycle, 0..1. */
float showerCloud( float u )
{
    return smooth01( ( u + 10.0f ) / 10.0f ) * ( 1.0f - smooth01( ( u - 50.0f ) / 18.0f ) );
}

/** @brief The rainbow after a shower at a moment of its cycle, 0..1. */
float showerBow( float u )
{
    return smooth01( ( u - 54.0f ) / 10.0f ) * ( 1.0f - smooth01( ( u - 125.0f ) / 25.0f ) );
}

/** @brief The moment in the shower's cycle (s); the cycle starts 10 s before the rain. */
float showerPhase( float clock )
{
    return std::fmod( clock, ShowerCycle ) - 10.0f;
}

/** @return winter is being played (rain falls as snow, the ground is frozen) */
bool winter()
{
    return g_now.m_season == SeasonE::WINTER;
}

/** @brief Sets the conditions of a weather. */
void conditionsFor( WeatherE w )
{
    ConditionsS c;
    if ( !winter() )
    {
        if ( w == WeatherE::SUMMER_RAIN ) c.m_roll = 1.25f, c.m_bounce = 0.86f;
        if ( w == WeatherE::DRIZZLE ) c.m_roll = 1.12f, c.m_bounce = 0.93f;
    }
    if ( w == WeatherE::BREEZY ) c.m_gusts = 1.7f, c.m_wind = 1.2f;
    // Winter: frozen, firm fairways; the ball runs out a little further (the cleared greens play as ever).
    if ( winter() ) c.m_fairwayRoll = 0.86f;
    g_conditions = c;
}

/** @brief The weather of the moment from the clock. */
void evaluate()
{
    WeatherNowS &n = g_now;
    n.m_rain = 0.0f;
    n.m_rainbow = 0.0f;
    n.m_mist = 0.0f;
    n.m_breeze = 0.0f;
    n.m_snow = 0.0f;
    if ( !n.m_active ) return;
    switch ( n.m_weather )
    {
    case WeatherE::SUMMER_RAIN:
    {
        const float u = showerPhase( n.m_clock );
        n.m_rain = showerRain( u );
        n.m_rainbow = showerBow( u );
        break;
    }
    case WeatherE::DRIZZLE:
        n.m_rain = 0.42f + 0.1f * std::sin( n.m_clock * 0.05f ) + 0.06f * std::sin( n.m_clock * 0.17f + 1.0f );
        break;
    case WeatherE::MORNING_MIST:
    {
        // Thick on the first holes, thin by the last; within a hole it lifts a little too.
        const float lift = clampf( n.m_progress * 1.05f, 0.0f, 0.92f );
        n.m_mist = ( 1.0f - lift ) * ( 0.78f + 0.22f * std::exp( -g_holeClock / 240.0f ) );
        break;
    }
    case WeatherE::BREEZY:
        n.m_breeze = 0.7f + 0.2f * std::sin( n.m_clock * 0.21f ) + 0.1f * std::sin( n.m_clock * 0.63f + 2.0f );
        break;
    default: break;
    }
    if ( winter() )
    {
        // Winter: the showers come as snow; gentle flakes drift in almost any weather (a few glittering ones when clear).
        const float base = n.m_weather == WeatherE::CLEAR ? 0.06f : n.m_weather == WeatherE::GOLDEN_HOUR ? 0.1f
                         : n.m_weather == WeatherE::MORNING_MIST ? 0.16f : 0.28f;
        n.m_snow = clampf( base + n.m_rain * 0.9f + 0.05f * std::sin( n.m_clock * 0.11f ), 0.0f, 1.0f );
        n.m_rain = 0.0f;
        n.m_rainbow = 0.0f;
    }
    if ( n.m_deep > 0.0f )   // the fireworks want a clear sky, and no rainbow stands in the night
        n.m_rain *= 1.0f - 0.9f * n.m_deep, n.m_snow *= 1.0f - 0.8f * n.m_deep, n.m_rainbow *= 1.0f - std::min( 1.0f, 1.3f * n.m_deep );
}

/** @return the luminance of a colour */
float luma( Vector3 c )
{
    return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z;
}

/**
 * @brief The season's light where the course's own look is another season.
 * @param[in,out] l  the light
 * @param[in]     s  the season shown
 */
void seasonLight( LightS &l, SeasonE s )
{
    switch ( s )
    {
    case SeasonE::SPRING:
        // Soft, fresh spring light: a gentler sun, a pastel horizon.
        l.m_sunColor = mix3( l.m_sunColor, { 1.10f, 1.02f, 0.90f }, 0.4f );
        l.m_skyAmbient = l.m_skyAmbient * 1.04f;
        l.m_horizon = mix3( l.m_horizon, { 0.94f, 0.92f, 0.90f }, 0.35f );
        l.m_grade = mix3( l.m_grade, { 1.01f, 1.01f, 0.98f }, 0.6f );
        break;
    case SeasonE::SUMMER:
        // Back from the autumn woods' low gold: a clearer, whiter sun.
        l.m_sunColor = mix3( l.m_sunColor, { 1.18f, 1.0f, 0.80f }, 0.45f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.84f, 0.85f, 0.82f }, 0.4f );
        l.m_grade = mix3( l.m_grade, { 1.02f, 1.0f, 0.96f }, 0.6f );
        break;
    case SeasonE::AUTUMN:
        // A warmer, lower-feeling sun and a golden haze.
        l.m_sunColor = mix3( l.m_sunColor, { 1.30f, 0.98f, 0.68f }, 0.45f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.90f, 0.83f, 0.70f }, 0.45f );
        l.m_horizon = mix3( l.m_horizon, { 0.98f, 0.86f, 0.72f }, 0.35f );
        l.m_grade = mix3( l.m_grade, { 1.05f, 1.0f, 0.93f }, 0.6f );
        l.m_mist = std::max( l.m_mist, 0.18f );
        break;
    case SeasonE::WINTER:
    {
        // Cold but cosy: a pale warm sun, a clear pale blue sky, much light thrown back by the snow, a faint frost mist.
        const float sky = std::max( luma( l.m_skyAmbient ), 0.5f );
        l.m_sunColor = mix3( l.m_sunColor, { 1.12f, 1.0f, 0.88f }, 0.6f );
        l.m_skyAmbient = mix3( l.m_skyAmbient, Vector3{ 0.94f, 1.0f, 1.12f } * ( sky * 1.08f ), 0.65f );
        l.m_groundAmbient = mix3( l.m_groundAmbient * 1.5f, { 0.50f, 0.52f, 0.56f }, 0.6f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.85f, 0.88f, 0.93f }, 0.6f );
        l.m_horizon = mix3( l.m_horizon, { 0.90f, 0.91f, 0.93f }, 0.55f );
        l.m_zenith = mix3( l.m_zenith, { 0.40f, 0.56f, 0.80f }, 0.5f );
        l.m_fogDensity *= 1.15f;
        l.m_clouds = std::max( l.m_clouds, 0.35f );
        l.m_grade = mix3( l.m_grade, { 1.03f, 1.0f, 0.98f }, 0.7f );
        l.m_bloom = std::max( l.m_bloom, 1.1f );
        l.m_mist = std::max( l.m_mist, 0.3f );
        break;
    }
    default: break;
    }
}

/**
 * @brief The evening round's twilight: the sun dims and reddens as it sets, the sky deepens to blue, a violet haze;
 *        a floor under the sky light keeps the course, the ball and the flag readable.
 * @param[in,out] l     the light
 * @param[in]     dusk  0 day .. 1 the last hole
 */
void twilight( LightS &l, float dusk )
{
    const float t = smooth01( ( dusk - 0.12f ) / 0.88f );
    l.m_sunColor = mix3( l.m_sunColor, { 1.30f, 0.66f, 0.40f }, 0.75f * t ) * ( 1.0f - 0.35f * t );
    l.m_zenith = mix3( l.m_zenith, { 0.10f, 0.15f, 0.36f }, 0.85f * t );
    l.m_horizon = mix3( l.m_horizon, { 0.92f, 0.62f, 0.58f }, 0.55f * t );
    l.m_fogColor = mix3( l.m_fogColor, { 0.56f, 0.54f, 0.70f }, 0.6f * t );
    l.m_skyAmbient = mix3( l.m_skyAmbient, { 0.42f, 0.46f, 0.74f }, 0.7f * t );
    l.m_groundAmbient = mix3( l.m_groundAmbient, { 0.34f, 0.30f, 0.32f }, 0.4f * t );
    l.m_grade = mix3( l.m_grade, { 1.04f, 0.98f, 0.97f }, t );
    l.m_clouds = std::min( l.m_clouds, lerpf( l.m_clouds, 0.3f, t ) );
    l.m_cloudShadow *= 1.0f - t;
    l.m_bloom = std::max( l.m_bloom, 1.25f + 0.25f * t );
    // Never dark: the sky light keeps a floor (the figures get their own on top, Renderer::frameUniforms()).
    const float floor = 0.5f;
    const float sky = luma( l.m_skyAmbient );
    if ( sky < floor ) l.m_skyAmbient = l.m_skyAmbient * ( floor / std::max( sky, 0.05f ) );
}

/**
 * @brief The night: moonlight from high up, a deep blue sky, cool tones. A floor under the sky light keeps the ball,
 *        the lines, the flag, the green's slopes and the water's edges readable.
 * @param[in,out] l  the light
 */
void moonlight( LightS &l )
{
    const Vector3 d = Vector3Normalize( l.m_sunDir );
    const float   h = std::max( std::hypot( d.x, d.z ), 1e-3f ), elev = 34.0f * DegToRad;
    l.m_sunDir = { d.x / h * std::cos( elev ), std::sin( elev ), d.z / h * std::cos( elev ) };
    l.m_sunColor = { 0.42f, 0.55f, 0.82f };
    l.m_zenith = { 0.025f, 0.045f, 0.13f };
    l.m_horizon = { 0.17f, 0.23f, 0.40f };
    l.m_fogColor = { 0.13f, 0.18f, 0.31f };
    l.m_skyAmbient = { 0.34f, 0.43f, 0.68f };
    l.m_groundAmbient = { 0.20f, 0.23f, 0.33f };
    l.m_grade = { 0.95f, 0.99f, 1.07f };
    l.m_clouds = std::min( l.m_clouds, 0.22f );
    l.m_cloudShadow = 0.0f;
    l.m_bloom = std::max( l.m_bloom, 1.4f );
    l.m_figureSky = l.m_figureSky * 0.85f;
    l.m_night = 1.0f;
}

}   // namespace

void weatherSetNight( bool night )
{
    g_night = night;
}

int weatherCount()
{
    return static_cast<int>( WeatherE::COUNT );
}

const char *weatherName( int w )
{
    switch ( w )
    {
    case 0: return L( "Klar", "Clear" );
    case 1: return L( "Schönwetterwolken", "Fair clouds" );
    case 2: return L( "Frische Brise", "Breezy" );
    case 3: return L( "Sommerregen", "Summer rain" );
    case 4: return L( "Morgennebel", "Morning mist" );
    case 5: return L( "Goldene Stunde", "Golden hour" );
    case 6: return L( "Nieselregen", "Drizzle" );
    default: return L( "Wie der Platz", "As the course likes" );
    }
}

bool weatherAllowed( WeatherE w, ThemeE theme )
{
    if ( w == WeatherE::DRIZZLE ) return theme == ThemeE::AUTUMN || theme == ThemeE::ALPINE;
    return w >= WeatherE::CLEAR && w < WeatherE::COUNT;
}

WeatherE chooseWeather( ThemeE theme, MoodE mood, unsigned seed )
{
    // Weights per landscape: clear, fair, breezy, summer rain, morning mist, golden hour, drizzle.
    float w[7] = { 2.0f, 3.0f, 1.5f, 1.5f, 2.0f, 1.5f, 0.0f };
    switch ( theme )
    {
    case ThemeE::LAKES: w[0] = 2.0f, w[1] = 2.0f, w[2] = 1.0f, w[3] = 1.5f, w[4] = 3.5f, w[5] = 1.0f; break;
    case ThemeE::LINKS: w[0] = 1.5f, w[1] = 2.5f, w[2] = 3.5f, w[3] = 1.5f, w[4] = 0.5f, w[5] = 1.0f; break;
    case ThemeE::AUTUMN: w[0] = 1.0f, w[1] = 2.0f, w[2] = 1.5f, w[3] = 0.5f, w[4] = 1.5f, w[5] = 3.0f, w[6] = 1.5f; break;
    case ThemeE::ALPINE: w[0] = 3.0f, w[1] = 2.5f, w[2] = 1.5f, w[3] = 1.0f, w[4] = 1.0f, w[5] = 1.0f, w[6] = 1.0f; break;
    case ThemeE::ORCHARD: w[0] = 2.0f, w[1] = 3.0f, w[2] = 1.5f, w[3] = 2.0f, w[4] = 1.5f, w[5] = 1.0f; break;
    case ThemeE::HEATH: w[0] = 2.0f, w[1] = 3.0f, w[2] = 3.0f, w[3] = 1.0f, w[4] = 1.5f, w[5] = 1.5f; break;      // breezy and fair
    case ThemeE::VINEYARD: w[0] = 3.5f, w[1] = 3.0f, w[2] = 0.8f, w[3] = 0.6f, w[4] = 1.5f, w[5] = 1.2f; break;   // clear; golden hour now and then (with the harvest colours it is very orange)
    default: break;
    }
    if ( mood != MoodE::MORNING ) w[4] = 0.0f;   // mist lies in the morning
    if ( mood == MoodE::MIDDAY ) w[5] = 0.0f;    // no golden hour at noon
    float total = 0.0f;
    for ( float v : w ) total += v;
    Rng   rng( static_cast<uint64_t>( seed ) * 0x9E3779B1u + static_cast<uint64_t>( theme ) * 977u + 13u );
    float pick = rng.uniform() * total;
    for ( int i = 0; i < 7; ++i )
    {
        if ( pick < w[i] ) return static_cast<WeatherE>( i );
        pick -= w[i];
    }
    return WeatherE::FAIR;
}

const ConditionsS &activeConditions()
{
    return g_conditions;
}

void setActiveConditions( const ConditionsS &c )
{
    g_conditions = c;
}

int weatherForHole( int current, int wish, ThemeE theme, MoodE mood, int hole, unsigned seed )
{
    const bool fresh = current < 0;
    if ( fresh )
    {
        // EVERGREEN_WEATHER=N (tests) before the wish, the wish before the course's own choice.
        const char *env = std::getenv( "EVERGREEN_WEATHER" );
        if ( env && *env ) wish = std::atoi( env );
        if ( wish >= 0 && wish < weatherCount() )
            current = wish;
        else
        {
            if ( seed == 0 ) seed = static_cast<unsigned>( std::chrono::steady_clock::now().time_since_epoch().count() );
            current = static_cast<int>( chooseWeather( theme, mood, seed ) );
        }
        // Drizzle only where it belongs; elsewhere a summer shower.
        if ( !weatherAllowed( static_cast<WeatherE>( current ), theme ) ) current = static_cast<int>( WeatherE::SUMMER_RAIN );
        g_now.m_clock = envFloat( "EVERGREEN_WEATHER_T", 6.0f );
        g_now.m_wet = current == static_cast<int>( WeatherE::SUMMER_RAIN ) ? 0.55f : current == static_cast<int>( WeatherE::DRIZZLE ) ? 0.8f : 0.0f;
        if ( winter() ) g_now.m_wet = 0.0f;   // snow on frozen ground: the grass stays dry
        g_clockSpeed = envFloat( "EVERGREEN_WEATHER_SPEED", 1.0f );
    }
    g_now.m_weather = static_cast<WeatherE>( std::clamp( current, 0, weatherCount() - 1 ) );
    g_now.m_theme = theme;
    g_now.m_progress = clampf( static_cast<float>( hole ) / 17.0f, 0.0f, 1.0f );
    // The evening round: the sun sets over the holes, the twilight comes on the last ones (lit windows, stars).
    g_now.m_dusk = mood == MoodE::EVENING ? 0.12f + 0.88f * smooth01( ( g_now.m_progress - 0.4f ) / 0.6f ) : 0.0f;
    g_now.m_night = g_night && mood == MoodE::EVENING;
    g_now.m_deep = 0.0f;
    if ( g_now.m_night )
    {
        g_now.m_dusk = 1.0f;
        if ( g_now.m_weather == WeatherE::GOLDEN_HOUR ) g_now.m_weather = WeatherE::CLEAR;   // no golden hour in the dark
    }
    g_now.m_active = true;
    g_mood = mood;
    g_holeClock = 0.0f;
    conditionsFor( g_now.m_weather );
    evaluate();
    return static_cast<int>( g_now.m_weather );
}

void weatherRaiseDusk( float dusk, float night )
{
    g_now.m_dusk = std::max( g_now.m_dusk, clampf( dusk, 0.0f, 1.0f ) );
    g_now.m_deep = std::max( g_now.m_deep, clampf( night, 0.0f, 1.0f ) );
}

void weatherReset()
{
    g_now = WeatherNowS{};
    g_conditions = ConditionsS{};
}

void weatherSetSeason( SeasonE season, SeasonE native )
{
    g_now.m_season = season;
    g_now.m_native = native;
}

const char *weatherShownName( int w )
{
    return weatherShownName( w, g_now.m_season );
}

const char *weatherShownName( int w, SeasonE season )
{
    if ( season == SeasonE::WINTER )
    {
        if ( w == static_cast<int>( WeatherE::SUMMER_RAIN ) ) return L( "Schneeschauer", "Snow showers" );
        if ( w == static_cast<int>( WeatherE::DRIZZLE ) ) return L( "Leichter Schneefall", "Light snowfall" );
        if ( w == static_cast<int>( WeatherE::MORNING_MIST ) ) return L( "Raureif und Nebel", "Hoarfrost and mist" );
    }
    // "Summer rain" only in summer: a spring or an autumn shower is just a shower.
    if ( season != SeasonE::SUMMER && w == static_cast<int>( WeatherE::SUMMER_RAIN ) ) return L( "Regenschauer", "Showers" );
    return weatherName( w );
}

void weatherUpdate( float dt )
{
    if ( !g_now.m_active ) return;
    const float t = dt * g_clockSpeed;
    g_now.m_clock += t;
    g_holeClock += t;
    evaluate();
    // The grass gets wet in the rain and dries slowly in the sun.
    if ( g_now.m_rain > 0.05f ) g_now.m_wet = std::min( 1.0f, g_now.m_wet + ( 1.0f - g_now.m_wet ) * t / 14.0f );
    else g_now.m_wet = std::max( 0.0f, g_now.m_wet - g_now.m_wet * t / 260.0f );
}

void weatherSetWind( Vector3 wind )
{
    g_now.m_wind = wind;
}

const WeatherNowS &weatherNow()
{
    return g_now;
}

float showerRainAt( float clock )
{
    return showerRain( showerPhase( clock ) );
}

float showerBowAt( float clock )
{
    return showerBow( showerPhase( clock ) );
}

WeatherHudS weatherHud()
{
    WeatherHudS h;
    if ( !g_now.m_active ) return h;
    h.m_weather = static_cast<int>( g_now.m_weather );
    h.m_name = weatherShownName( h.m_weather );
    const ConditionsS &c = g_conditions;
    // The roll on grass shrinks roughly with the rolling resistance; the bounce with the restitution.
    h.m_rollPercent = c.m_roll != 1.0f ? static_cast<int>( std::lround( ( 1.0f / c.m_roll - 1.0f ) * 100.0f ) ) : 0;
    h.m_bouncePercent = c.m_bounce != 1.0f ? static_cast<int>( std::lround( ( c.m_bounce - 1.0f ) * 100.0f ) ) : 0;
    h.m_gustPercent = c.m_gusts != 1.0f ? static_cast<int>( std::lround( ( c.m_gusts - 1.0f ) * 100.0f ) ) : 0;
    h.m_wet = !winter() && ( g_now.m_weather == WeatherE::SUMMER_RAIN || g_now.m_weather == WeatherE::DRIZZLE );
    h.m_rain = g_now.m_rain;
    h.m_rainbow = g_now.m_rainbow > 0.3f;
    if ( h.m_wet )
        h.m_condition = L( "Nasses Gras: Grüns und Fairways langsamer, weicher", "Wet grass: slower, softer greens and fairways" );
    else if ( g_now.m_weather == WeatherE::BREEZY )
        h.m_condition = L( "Frische Brise: stärkere Böen", "Breezy: stronger gusts" );
    else if ( winter() )
        h.m_condition = L( "Gefrorener Boden: Fairways rollen weiter", "Frozen ground: fairways roll further" );
    if ( winter() && c.m_fairwayRoll != 1.0f )
        h.m_rollPercent = static_cast<int>( std::lround( ( 1.0f / c.m_fairwayRoll - 1.0f ) * 100.0f ) );
    return h;
}

LightS weatherLight( const LightS &base )
{
    LightS            l = base;
    const WeatherNowS &n = g_now;
    if ( !n.m_active ) return l;

    // The time of day over the round: the sun wanders west a little and climbs (morning) or sinks (afternoon,
    // evening) from hole 1 to 18.
    {
        const float   p = n.m_progress - 0.5f;
        const Vector3 d = Vector3Normalize( l.m_sunDir );
        float         elev = std::asin( clampf( d.y, -1.0f, 1.0f ) );
        const float   lowBefore = clampf( ( 0.42f - d.y ) / 0.3f, 0.0f, 1.0f );
        switch ( g_mood )
        {
        case MoodE::MORNING: elev += p * 9.0f * DegToRad; break;
        case MoodE::MIDDAY: elev -= p * 4.0f * DegToRad; break;
        case MoodE::AFTERNOON: elev -= p * 9.0f * DegToRad; break;
        case MoodE::EVENING:
            // The evening round: the sun sinks from hole to hole until it touches the hills on the last ones.
            elev += ( 4.0f - 14.0f * n.m_progress ) * DegToRad;
            l.m_sunColor = mix3( l.m_sunColor, { 1.55f, 0.92f, 0.58f }, clampf( p * 0.5f + 0.1f, 0.0f, 0.35f ) );
            l.m_horizon = mix3( l.m_horizon, { 1.0f, 0.66f, 0.54f }, clampf( p * 0.4f + 0.05f, 0.0f, 0.25f ) );
            break;
        }
        if ( n.m_weather == WeatherE::GOLDEN_HOUR ) elev = std::min( elev, std::max( 11.0f * DegToRad, elev * 0.55f ) );
        if ( n.m_season == SeasonE::WINTER && n.m_native != SeasonE::WINTER ) elev *= 0.8f;   // the low winter sun
        elev = clampf( elev, ( g_mood == MoodE::EVENING ? 2.5f : 7.0f ) * DegToRad, 72.0f * DegToRad );
        const float   turn = p * 22.0f * DegToRad;
        const Vector2 h0 = Vector2Normalize( { d.x, d.z } );
        const Vector2 h = { h0.x * std::cos( turn ) + h0.y * std::sin( turn ), -h0.x * std::sin( turn ) + h0.y * std::cos( turn ) };
        l.m_sunDir = { h.x * std::cos( elev ), std::sin( elev ), h.y * std::cos( elev ) };
        // A lower sun leaves more in shade: the sky light grows as in lightFor().
        const float lowAfter = clampf( ( 0.42f - std::sin( elev ) ) / 0.3f, 0.0f, 1.0f );
        const float k = ( 1.0f + 0.85f * lowAfter ) / ( 1.0f + 0.85f * lowBefore ), kg = ( 1.0f + 0.6f * lowAfter ) / ( 1.0f + 0.6f * lowBefore );
        l.m_skyAmbient = l.m_skyAmbient * k;
        l.m_groundAmbient = l.m_groundAmbient * kg;
    }

    switch ( n.m_weather )
    {
    case WeatherE::CLEAR:
        l.m_clouds = std::min( l.m_clouds, l.m_rich > 0.0f ? 0.3f : 0.1f );   // a few small heaps and their shadows (LightPost.h)
        if ( l.m_rich <= 0.0f ) l.m_cloudShadow = 0.0f;
        l.m_fogDensity *= 0.85f;
        break;
    case WeatherE::FAIR:
        l.m_clouds = std::max( l.m_clouds, 0.58f );
        l.m_cloudShadow = std::max( l.m_cloudShadow, l.m_rich > 0.0f ? 0.36f : 0.45f );   // the rich light has its own blue shade
        l.m_cloudSpeed *= 1.3f;
        break;
    case WeatherE::BREEZY:
        l.m_clouds = std::max( l.m_clouds, 0.5f );
        l.m_cloudShadow = std::max( l.m_cloudShadow, l.m_rich > 0.0f ? 0.36f : 0.42f );
        l.m_cloudSpeed *= 2.6f;
        l.m_wind = std::max( l.m_wind, 0.55f + 0.4f * n.m_breeze );
        l.m_fogDensity *= 0.8f;
        break;
    case WeatherE::SUMMER_RAIN:
    case WeatherE::DRIZZLE:
    {
        // A soft, light grey sky, never a dark one: the sun is veiled, the sky light grows, the grade stays warm.
        const bool  drizzle = n.m_weather == WeatherE::DRIZZLE;
        const float o = drizzle ? 0.78f : showerCloud( showerPhase( n.m_clock ) );
        l.m_clouds = lerpf( std::max( l.m_clouds, 0.45f ), 0.92f, o );
        l.m_cloudShadow = lerpf( std::max( l.m_cloudShadow, 0.4f ), 0.12f, o );
        l.m_sunColor = l.m_sunColor * ( 1.0f - 0.55f * o );
        const float sky = 0.2126f * l.m_skyAmbient.x + 0.7152f * l.m_skyAmbient.y + 0.0722f * l.m_skyAmbient.z;
        l.m_skyAmbient = mix3( l.m_skyAmbient, Vector3{ 0.98f, 1.0f, 1.04f } * ( sky * 1.45f ), o );
        l.m_groundAmbient = l.m_groundAmbient * ( 1.0f + 0.35f * o );
        l.m_zenith = mix3( l.m_zenith, { 0.56f, 0.62f, 0.72f }, 0.65f * o );
        l.m_horizon = mix3( l.m_horizon, { 0.84f, 0.85f, 0.86f }, 0.55f * o );
        l.m_fogColor = mix3( l.m_fogColor, { 0.80f, 0.82f, 0.84f }, 0.55f * o );
        l.m_fogDensity *= 1.0f + 1.4f * n.m_rain;
        l.m_grade = mix3( l.m_grade, { 1.04f, 1.0f, 0.96f }, o );
        l.m_cloudSpeed *= 1.6f;
        // After the shower: the sun breaks through, the wet world glows a little.
        l.m_bloom *= 1.0f + 0.25f * n.m_rainbow;
        l.m_sunColor = l.m_sunColor * ( 1.0f + 0.06f * n.m_rainbow );
        break;
    }
    case WeatherE::MORNING_MIST:
        l.m_fogDensity *= 1.0f + 1.6f * n.m_mist;
        l.m_fogColor = mix3( l.m_fogColor, { 0.92f, 0.92f, 0.90f }, 0.5f * n.m_mist );
        l.m_horizon = mix3( l.m_horizon, { 0.94f, 0.93f, 0.90f }, 0.4f * n.m_mist );
        l.m_sunColor = l.m_sunColor * ( 1.0f - 0.12f * n.m_mist );
        l.m_clouds = std::min( l.m_clouds, 0.3f );
        break;
    case WeatherE::GOLDEN_HOUR:
    {
        // The beech woods are gold and red already: there the golden hour warms gently (else all turns amber).
        const bool gold = n.m_theme == ThemeE::AUTUMN;
        l.m_sunColor = mix3( l.m_sunColor, { 1.52f, 1.0f, 0.62f }, gold ? 0.35f : 0.7f );
        l.m_horizon = mix3( l.m_horizon, { 1.0f, 0.74f, 0.52f }, gold ? 0.3f : 0.5f );
        l.m_fogColor = mix3( l.m_fogColor, { 0.94f, 0.80f, 0.64f }, gold ? 0.2f : 0.45f );
        // Warm light in the shade too: a low sun must never leave the ground dull.
        l.m_skyAmbient = l.m_skyAmbient * ( gold ? Vector3{ 1.16f, 1.12f, 1.06f } : Vector3{ 1.22f, 1.12f, 1.0f } );
        l.m_groundAmbient = l.m_groundAmbient * 1.2f;
        l.m_grade = gold ? Vector3{ 1.04f, 1.0f, 0.95f } : Vector3{ 1.07f, 0.99f, 0.89f };
        l.m_bloom = std::max( l.m_bloom, 1.35f );
        l.m_clouds = std::clamp( l.m_clouds, 0.3f, 0.45f );
        break;
    }
    default: break;
    }
    if ( n.m_season != n.m_native ) seasonLight( l, n.m_season );
    if ( n.m_dusk > 0.0f ) twilight( l, n.m_dusk );
    if ( n.m_dusk > 0.0f && n.m_theme == ThemeE::AUTUMN )
    {
        // The beech woods' evening round: the sinking sun leaves the fairways between the tall trees in shade, dark
        // olive under an orange bounce light. A fuller sky light and a less orange one from the ground keep them
        // green and readable; the figures (LightS::m_figureSky, m_figureGround) get the lift taken back, or their
        // faces and shirts wash out.
        const float t = smooth01( ( n.m_dusk - 0.12f ) / 0.88f );
        const float ks = 1.0f + 0.3f * t, kg = 1.0f + 0.2f * t;
        l.m_skyAmbient = l.m_skyAmbient * ks;
        l.m_groundAmbient = mix3( l.m_groundAmbient, Vector3{ 1.0f, 1.0f, 1.0f } * luma( l.m_groundAmbient ), 0.3f * t ) * kg;
        l.m_figureSky = l.m_figureSky * ( 1.0f / ks );
        l.m_figureGround = l.m_figureGround * ( 1.0f / kg );
    }
    if ( n.m_night ) moonlight( l );
    else if ( n.m_deep > 0.0f )
    {
        // The night comes over a day's hole (weatherRaiseDusk()): everything on the way to the moonlight.
        LightS      m = l;
        const float t = n.m_deep;
        moonlight( m );
        l.m_sunDir = Vector3Normalize( mix3( Vector3Normalize( l.m_sunDir ), m.m_sunDir, t ) );
        for ( Vector3 LightS::*v : { &LightS::m_sunColor, &LightS::m_zenith, &LightS::m_horizon, &LightS::m_fogColor, &LightS::m_skyAmbient, &LightS::m_groundAmbient, &LightS::m_grade, &LightS::m_figureSky } )
            l.*v = mix3( l.*v, m.*v, t );
        for ( float LightS::*v : { &LightS::m_clouds, &LightS::m_cloudShadow, &LightS::m_bloom, &LightS::m_night } ) l.*v = lerpf( l.*v, m.*v, t );
    }
    l.m_rain = n.m_rain;
    l.m_wet = n.m_wet;
    l.m_rainbow = n.m_rainbow;
    l.m_dusk = n.m_dusk;
    if ( n.m_mist > 0.0f )
    {
        l.m_mist = std::max( l.m_mist, n.m_mist );
        l.m_mistHeight = 1.5f + 5.0f * n.m_mist;
    }
    return l;
}

}   // namespace evergreen
