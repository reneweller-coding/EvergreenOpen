/**
 * @file CrowdWear.cpp
 * @brief The spectators' wardrobe (CrowdWear.h).
 * @author Rene Weller
 */
#include "CrowdWear.h"

#include "Feasts.h"
#include "MathUtil.h"
#include "Season.h"
#include "Weather.h"
#include "Xmas.h"

#include <algorithm>
#include <cstring>

namespace evergreen
{

namespace
{

const Color Skins[] = { { 250, 214, 186, 255 }, { 244, 200, 168, 255 }, { 232, 184, 146, 255 }, { 214, 160, 118, 255 },
                        { 182, 126, 88, 255 },  { 142, 94, 64, 255 },   { 108, 72, 52, 255 } };
const Color Hairs[] = { { 70, 48, 36, 255 },  { 112, 74, 44, 255 }, { 158, 104, 56, 255 },  { 222, 184, 112, 255 },
                        { 190, 88, 44, 255 }, { 44, 38, 40, 255 },  { 204, 200, 196, 255 }, { 240, 236, 228, 255 } };
const Color Tops[] = { { 238, 112, 98, 255 },  { 246, 176, 74, 255 }, { 252, 214, 96, 255 },  { 122, 186, 108, 255 },
                       { 84, 164, 158, 255 },  { 98, 156, 216, 255 }, { 124, 122, 200, 255 }, { 214, 128, 176, 255 },
                       { 250, 240, 222, 255 }, { 196, 92, 88, 255 },  { 66, 104, 150, 255 },  { 236, 150, 150, 255 },
                       { 150, 200, 214, 255 }, { 170, 140, 104, 255 } };
const Color Easter[] = { { 250, 200, 210, 255 },
                         { 252, 232, 150, 255 },
                         { 176, 222, 170, 255 },
                         { 176, 210, 244, 255 },
                         { 218, 196, 240, 255 } };
const Color Legs[] = { { 74, 92, 132, 255 }, { 112, 96, 82, 255 },  { 222, 206, 176, 255 },
                       { 88, 92, 100, 255 }, { 142, 112, 82, 255 }, { 96, 124, 104, 255 } };
const Color Shoes[] = { { 248, 246, 240, 255 }, { 120, 78, 52, 255 }, { 70, 66, 72, 255 }, { 214, 92, 80, 255 } };
const Color Scarves[] = {
    { 214, 72, 66, 255 }, { 66, 132, 120, 255 }, { 240, 178, 68, 255 }, { 92, 112, 182, 255 }, { 186, 96, 150, 255 }
};
const Color Brollies[] = { { 232, 92, 84, 255 },   { 250, 200, 78, 255 },  { 88, 156, 208, 255 },
                           { 112, 178, 116, 255 }, { 208, 124, 184, 255 }, { 110, 108, 178, 255 } };
const Color Papers[] = {
    { 255, 172, 72, 255 }, { 255, 120, 92, 255 }, { 255, 214, 96, 255 }, { 158, 214, 128, 255 }, { 132, 190, 246, 255 }
};
const Color Cream = { 250, 246, 236, 255 };

/** @brief The person's own dice: the same looks every time. */
struct DiceS
{
    unsigned m_s;

    /** @return 0 .. 1 */
    float roll()
    {
        m_s = m_s * 1664525u + 1013904223u;
        return static_cast<float>( ( m_s >> 9 ) & 0x3fffu ) / 16384.0f;
    }

    /** @return one of a list */
    template <size_t N>
    Color pick( const Color ( &list )[N] )
    {
        return list[static_cast<size_t>( roll() * static_cast<float>( N ) ) % N];
    }
};

/** @return a colour times k */
Color shade( Color c, float k )
{
    auto f = [k]( unsigned char v )
    { return static_cast<unsigned char>( std::clamp( static_cast<float>( v ) * k, 0.0f, 255.0f ) ); };
    return { f( c.r ), f( c.g ), f( c.b ), 255 };
}

/** @return a byte for the palette's numbers */
unsigned char byteOf( float v )
{
    return static_cast<unsigned char>( std::clamp( v + 0.5f, 0.0f, 255.0f ) );
}

/** @brief A rival's own look, in the crowd's make. */
void wearRival( CrowdWearS &w, const CharacterS &c )
{
    const FigureS &f = c.m_figure;
    const FaceS   &face = f.m_face;
    switch ( f.m_hair )
    {
    case HairE::NONE: w.m_hair = CrowdHairE::RIM; break;
    case HairE::LONG: w.m_hair = CrowdHairE::LONG; break;
    case HairE::BUNS: w.m_hair = CrowdHairE::BUNS; break;
    case HairE::PONYTAIL: w.m_hair = CrowdHairE::TAIL; break;
    default: w.m_hair = CrowdHairE::SHORT; break;
    }
    switch ( f.m_headwear )
    {
    case HeadwearE::NONE: w.m_hat = CrowdHatE::NONE; break;
    case HeadwearE::BOBBLE:
    case HeadwearE::EARHAT:
    case HeadwearE::WOOLHAT: w.m_hat = CrowdHatE::BOBBLE; break;
    case HeadwearE::FLATCAP: w.m_hat = CrowdHatE::FLATCAP; break;
    case HeadwearE::BUCKET:
    case HeadwearE::SOUWESTER:
    case HeadwearE::ANGLER: w.m_hat = CrowdHatE::BUCKET; break;
    case HeadwearE::STRAWHAT: w.m_hat = CrowdHatE::STRAW; break;
    case HeadwearE::POINTED: w.m_hat = CrowdHatE::POINTED; break;
    case HeadwearE::EARMUFFS: w.m_hat = CrowdHatE::MUFFS; break;
    default: w.m_hat = CrowdHatE::CAP; break;
    }
    w.m_legs = f.m_legwear == LegwearE::SKIRT    ? CrowdLegsE::SKIRT
               : f.m_legwear == LegwearE::SHORTS ? CrowdLegsE::SHORTS
                                                 : CrowdLegsE::TROUSERS;
    w.m_sleeves = f.m_top == TopE::SWEATER || f.m_top == TopE::JACKET;
    w.m_scarf = ( f.m_accessories & ACC_SCARF ) != 0;
    w.m_glasses = f.m_glasses;
    w.m_beard = f.m_beard > 0.0f;
    w.m_colors[ROLE_SKIN] = w.m_colors[ROLE_HAND] = w.m_colors[ROLE_SHIN] = c.m_skin;
    w.m_colors[ROLE_HAIR] = f.m_hairColor;
    w.m_colors[ROLE_TOP] = c.m_shirt, w.m_colors[ROLE_TOP2] = f.m_top2;
    w.m_colors[ROLE_LEGS] = c.m_trousers, w.m_colors[ROLE_SHOES] = c.m_shoes;
    w.m_colors[ROLE_HAT] = c.m_cap, w.m_colors[ROLE_HAT2] = f.m_headwear2;
    w.m_colors[ROLE_ACC] = f.m_accessory, w.m_colors[ROLE_ACC2] = f.m_accessory2;
    w.m_colors[ROLE_IRIS] = f.m_iris;
    w.m_colors[ROLE_BROW] = face.m_brow.a > 0 ? face.m_brow : shade( f.m_hairColor, 0.66f );
    w.m_colors[ROLE_DATA0] = { byteOf( f.m_eyes * 128.0f ), byteOf( static_cast<float>( face.m_eye ) ),
                               byteOf( static_cast<float>( face.m_mouth ) ), byteOf( face.m_lids * 255.0f ) };
    w.m_colors[ROLE_DATA1] = { byteOf( f.m_freckles ? 1.0f : 0.0f ), byteOf( face.m_wrinkles * 255.0f ),
                               byteOf( face.m_lashes ? 1.0f : 0.0f ), byteOf( face.m_mouthW * 128.0f ) };
    w.m_colors[ROLE_DATA2] = { byteOf( static_cast<float>( std::min( f.m_pattern, 3 ) ) ), 0,
                               byteOf( w.m_beard ? 1.0f : 0.0f ), 255 };
    w.m_smile = clampf( 0.55f + face.m_smile, 0.3f, 1.0f );
}

}   // namespace

bool CrowdDayS::operator==( const CrowdDayS &o ) const
{
    return m_season == o.m_season && m_rain == o.m_rain && m_dark == o.m_dark && m_xmas == o.m_xmas &&
           m_newYear == o.m_newYear && m_easter == o.m_easter && m_lanterns == o.m_lanterns &&
           m_birthday == o.m_birthday && std::memcmp( &m_flag, &o.m_flag, sizeof( Color ) ) == 0 &&
           std::memcmp( &m_flag2, &o.m_flag2, sizeof( Color ) ) == 0;
}

CrowdDayS crowdDay()
{
    CrowdDayS          d;
    const WeatherNowS &w = weatherNow();
    d.m_season = static_cast<int>( activeSeason() );
    // The round's weather, not this moment's rain: a shower comes and goes, nobody changes clothes for it.
    d.m_rain = w.m_active && ( w.m_weather == WeatherE::SUMMER_RAIN || w.m_weather == WeatherE::DRIZZLE ) &&
               activeSeason() != SeasonE::WINTER;
    d.m_dark = w.m_night || w.m_dusk > 0.35f;
    d.m_xmas = xmasActive() && activeSeason() == SeasonE::WINTER;
    d.m_newYear = feastActive( FeastE::NEW_YEAR );
    d.m_easter = feastActive( FeastE::EASTER );
    d.m_lanterns = feastActive( FeastE::LANTERN );
    d.m_birthday = feastActive( FeastE::BIRTHDAY );
    return d;
}

CrowdWearS crowdWear( const CrowdPersonS &p, const CrowdDayS &day, const CharacterS *rival )
{
    CrowdWearS    w;
    DiceS         dice{ p.m_seed * 2654435u + 17u };
    const SeasonE season = static_cast<SeasonE>( day.m_season );
    const bool    winter = season == SeasonE::WINTER, cool = winter || season == SeasonE::AUTUMN;
    for ( int i = 0; i < 3; ++i ) dice.roll();
    // Always the same number of rolls, so another day changes the clothes but not the person.
    const float styleR = dice.roll(), hatR = dice.roll(), legR = dice.roll(), extraR = dice.roll(),
                glassR = dice.roll(), oldR = dice.roll(), faceR = dice.roll(), mouthR = dice.roll(), patR = dice.roll(),
                propR = dice.roll(), smileR = dice.roll();
    const Color skin = dice.pick( Skins ), top = dice.pick( Tops ), top2 = dice.pick( Tops ), legs = dice.pick( Legs ),
                shoes = dice.pick( Shoes ), scarf = dice.pick( Scarves ), brolly = dice.pick( Brollies ),
                paper = dice.pick( Papers ), hat = dice.pick( Tops ), easter = dice.pick( Easter );
    const bool  old = !p.m_child && oldR > 0.72f;
    const size_t hairAt = static_cast<size_t>( dice.roll() * 5.99f );
    Color        hair = old ? Hairs[6 + ( oldR > 0.86f ? 1 : 0 )] : Hairs[hairAt];
    if ( static_cast<int>( skin.r ) < 190 && !old ) hair = Hairs[hairAt % 2 ? 5 : 0];
    if ( rival )
        wearRival( w, *rival );
    else
    {
        w.m_hair = styleR < 0.34f   ? CrowdHairE::SHORT
                   : styleR < 0.50f ? CrowdHairE::BOB
                   : styleR < 0.66f ? CrowdHairE::LONG
                   : styleR < 0.76f ? CrowdHairE::TAIL
                   : styleR < 0.90f ? CrowdHairE::CURLS
                   : p.m_child      ? CrowdHairE::BUNS
                   : old            ? CrowdHairE::RIM
                                    : CrowdHairE::BUNS;
        w.m_beard =
            !p.m_child && ( w.m_hair == CrowdHairE::RIM || ( w.m_hair == CrowdHairE::SHORT && extraR < 0.32f ) );
        w.m_glasses = glassR < ( old ? 0.5f : 0.2f );
        w.m_legs = legR < 0.26f && !w.m_beard                        ? CrowdLegsE::SKIRT
                   : legR < ( p.m_child ? 0.75f : 0.42f ) && !winter ? CrowdLegsE::SHORTS
                                                                     : CrowdLegsE::TROUSERS;
        w.m_sleeves = cool || extraR > 0.7f;
        w.m_colors[ROLE_SKIN] = w.m_colors[ROLE_HAND] = w.m_colors[ROLE_SHIN] = skin;
        w.m_colors[ROLE_HAIR] = hair;
        w.m_colors[ROLE_TOP] = day.m_easter ? easter : top, w.m_colors[ROLE_TOP2] = patR < 0.3f ? top2 : Cream;
        w.m_colors[ROLE_LEGS] = w.m_legs == CrowdLegsE::SKIRT ? shade( top2, 0.9f ) : legs,
        w.m_colors[ROLE_SHOES] = shoes;
        w.m_colors[ROLE_HAT] = hat, w.m_colors[ROLE_HAT2] = Cream;
        w.m_colors[ROLE_IRIS] = faceR < 0.4f   ? Color{ 96, 66, 42, 255 }
                                : faceR < 0.7f ? Color{ 72, 116, 150, 255 }
                                               : Color{ 92, 132, 84, 255 };
        w.m_colors[ROLE_BROW] = shade( hair, old ? 0.78f : 0.62f );
        const float mouth = mouthR < 0.55f   ? 0.0f
                            : mouthR < 0.75f ? 1.0f
                            : mouthR < 0.87f ? 2.0f
                            : p.m_child      ? 3.0f
                                             : 4.0f;
        w.m_colors[ROLE_DATA0] = { byteOf( 128.0f * ( p.m_child ? 1.12f : 0.94f + 0.12f * smileR ) ),
                                   byteOf( faceR < 0.5f    ? 0.0f
                                           : faceR < 0.85f ? 1.0f
                                                           : 2.0f ),
                                   byteOf( mouth ), 0 };
        w.m_colors[ROLE_DATA1] = { byteOf( extraR > 0.82f ? 1.0f : 0.0f ), byteOf( old ? 200.0f : 0.0f ),
                                   byteOf( !w.m_beard && styleR > 0.45f ? 1.0f : 0.0f ),
                                   byteOf( 128.0f * ( 0.92f + 0.2f * extraR ) ) };
        w.m_colors[ROLE_DATA2] = { byteOf( patR < 0.22f   ? 1.0f
                                           : patR < 0.30f ? 3.0f
                                                          : 0.0f ),
                                   0, byteOf( w.m_beard ? 1.0f : 0.0f ), 255 };
        w.m_smile = 0.5f + 0.4f * smileR;
        const bool roomy = w.m_hair != CrowdHairE::BUNS && w.m_hair != CrowdHairE::CURLS;   // a hat fits on it
        if ( roomy && hatR < 0.42f )
            w.m_hat = old                         ? ( hatR < 0.24f ? CrowdHatE::FLATCAP : CrowdHatE::STRAW )
                      : hatR < 0.24f              ? CrowdHatE::CAP
                      : season == SeasonE::SUMMER ? CrowdHatE::STRAW
                                                  : CrowdHatE::BUCKET;
        if ( w.m_hat == CrowdHatE::STRAW ) w.m_colors[ROLE_HAT] = { 238, 208, 140, 255 }, w.m_colors[ROLE_HAT2] = scarf;
        if ( w.m_hat == CrowdHatE::FLATCAP ) w.m_colors[ROLE_HAT] = shade( legs, 1.1f );
    }
    // Dressed for the day, a rival too.
    if ( winter )
    {
        w.m_sleeves = true;
        w.m_scarf = w.m_scarf || extraR < 0.75f;
        if ( w.m_hat != CrowdHatE::BOBBLE )
            w.m_hat = w.m_hair == CrowdHairE::BUNS || w.m_hair == CrowdHairE::CURLS ? CrowdHatE::MUFFS
                      : hatR < 0.75f || rival                                       ? CrowdHatE::BOBBLE
                                                                                    : CrowdHatE::MUFFS;
        w.m_colors[ROLE_HAND] = shade( scarf, 0.96f );
        w.m_colors[ROLE_SHIN] = shade( w.m_colors[ROLE_LEGS], 0.7f );
        if ( !rival ) w.m_colors[ROLE_HAT] = scarf;
    }
    else if ( season == SeasonE::AUTUMN )
        w.m_scarf = w.m_scarf || extraR < 0.35f;
    if ( w.m_scarf && !( rival && ( rival->m_figure.m_accessories & ACC_SCARF ) ) )
        w.m_colors[ROLE_ACC] = scarf, w.m_colors[ROLE_ACC2] = Cream;
    if ( w.m_glasses && !w.m_scarf ) w.m_colors[ROLE_ACC] = { 70, 58, 60, 255 };
    if ( day.m_xmas && hatR < 0.55f && w.m_hair != CrowdHairE::BUNS )
        w.m_hat = CrowdHatE::POINTED,
        w.m_colors[ROLE_HAT] = hatR < 0.4f ? Color{ 208, 62, 58, 255 } : Color{ 70, 138, 96, 255 },
        w.m_colors[ROLE_HAT2] = Cream;
    if ( ( day.m_newYear && hatR > 0.45f ) || ( day.m_birthday && hatR < 0.6f ) )
        w.m_hat = CrowdHatE::PARTY, w.m_colors[ROLE_HAT] = paper, w.m_colors[ROLE_HAT2] = brolly;
    // In the hand: what the day needs first.
    w.m_prop = p.m_hold == CrowdHoldE::FLAG  ? CrowdPropE::FLAG
               : p.m_hold == CrowdHoldE::CUP ? CrowdPropE::CUP
                                             : CrowdPropE::NONE;
    w.m_colors[ROLE_PROP] = day.m_flag, w.m_colors[ROLE_PROP2] = day.m_flag2;
    if ( w.m_prop == CrowdPropE::CUP ) w.m_colors[ROLE_PROP] = brolly, w.m_colors[ROLE_PROP2] = { 150, 96, 58, 255 };
    if ( day.m_rain )
    {
        w.m_colors[ROLE_DATA2].g = 1;   // a rain jacket
        w.m_sleeves = true;
        if ( propR < 0.5f && !p.m_sits )
            w.m_prop = CrowdPropE::UMBRELLA, w.m_colors[ROLE_PROP] = brolly, w.m_colors[ROLE_PROP2] = Cream;
        else if ( w.m_hair != CrowdHairE::BUNS )
            w.m_hat = CrowdHatE::BUCKET, w.m_colors[ROLE_HAT] = shade( top, 0.92f );
    }
    else if ( day.m_lanterns && propR < 0.62f )
        w.m_prop = CrowdPropE::PAPER, w.m_colors[ROLE_PROP] = paper, w.m_colors[ROLE_PROP2] = { 120, 84, 52, 255 };
    else if ( day.m_dark && propR < 0.42f )
        w.m_prop = CrowdPropE::LANTERN, w.m_colors[ROLE_PROP] = { 255, 206, 116, 255 },
        w.m_colors[ROLE_PROP2] = { 74, 66, 62, 255 };
    if ( day.m_dark && ( w.m_prop == CrowdPropE::LANTERN || w.m_prop == CrowdPropE::PAPER ) )
        w.m_colors[ROLE_DATA2].a = 1;
    if ( p.m_sits ) w.m_legs = CrowdLegsE::SITTING;
    if ( w.m_legs == CrowdLegsE::SKIRT && cool ) w.m_colors[ROLE_SHIN] = shade( w.m_colors[ROLE_LEGS], 0.72f );
    return w;
}

CrowdWearS crowdDogWear( unsigned seed )
{
    static const Color Coats[][2] = { { { 176, 104, 58, 255 }, { 226, 170, 116, 255 } },
                                      { { 92, 66, 54, 255 }, { 206, 146, 92, 255 } },
                                      { { 240, 226, 200, 255 }, { 252, 246, 234, 255 } },
                                      { { 120, 118, 122, 255 }, { 226, 222, 216, 255 } } };
    CrowdWearS         w;
    const Color       *c = Coats[( seed >> 3 ) % 4u];
    w.m_colors[ROLE_SKIN] = c[0], w.m_colors[ROLE_HAIR] = c[0], w.m_colors[ROLE_TOP] = c[0],
    w.m_colors[ROLE_TOP2] = c[1];
    w.m_colors[ROLE_HAT] = Scarves[( seed >> 6 ) % 5u];
    w.m_colors[ROLE_SHOES] = shade( c[0], 0.6f ), w.m_colors[ROLE_IRIS] = { 38, 30, 32, 255 };
    w.m_colors[ROLE_PROP2] = Cream;
    return w;
}

}   // namespace evergreen
