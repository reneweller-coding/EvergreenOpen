/**
 * @file StoryStickers.cpp
 * @brief The stickers of the page "On the tour": what they are, how they are found, their art (StoryStickers.h).
 * @author Rene Weller
 */
#include "StoryStickers.h"

#include "Achievements.h"
#include "Album.h"
#include "CritterAlbum.h"
#include "Lang.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace evergreen
{

namespace
{

/** @brief One of them. */
struct TourS
{
    const char *m_id;                  ///< without "moment:"
    const char *m_nameDe, *m_nameEn;   ///< its name
    const char *m_howDe, *m_howEn;     ///< how it is found
    Color       m_badge;               ///< the badge's colour
};

const TourS Tour[] = {
    { "tour_story",
      "Erzähl mal!",
      "Do tell!",
      "Nach einem Turnier oder Lochspiel das erste Kapitel einer Geschichte gehört.",
      "Heard the first chapter of a story after a tournament or a match.",
      { 214, 236, 250, 255 } },
    { "tour_pair",
      "Beste Freunde",
      "Best friends",
      "Zwei von der Tour kennengelernt, die sich besonders mögen.",
      "Met two people from the tour who are especially fond of each other.",
      { 252, 226, 220, 255 } },
    { "tour_eight",
      "Die halbe Tour",
      "Half the tour",
      "Mit acht verschiedenen Leuten der Tour gespielt.",
      "Played with eight different people from the tour.",
      { 230, 242, 214, 255 } },
    { "tour_friend",
      "Das ganze Buch",
      "The whole book",
      "Eine Geschichte bis zum fünften Kapitel gehört.",
      "Heard a story through to its fifth chapter.",
      { 238, 226, 250, 255 } },
    { "tour_last_green",
      "Am letzten Grün",
      "At the last green",
      "Ein Turnier beendet, während der engste Rivale zuschaute.",
      "Finished a tournament with the closest rival watching.",
      { 212, 238, 226, 255 } },
    { "tour_applause",
      "Schlussapplaus",
      "Closing applause",
      "Das letzte Loch eines Wettspiels unter Par gespielt.",
      "Played the last hole of a competition under par.",
      { 252, 240, 204, 255 } },
    { "tour_distance",
      "Bis zum Schluss",
      "All the way",
      "Ein Lochspiel, das erst am letzten Loch entschieden war.",
      "A match that was only decided on the last hole.",
      { 226, 234, 246, 255 } },
    { "tour_comeback",
      "Aufgeholt!",
      "What a comeback!",
      "Ein Lochspiel gewonnen, nachdem du zwei Löcher zurücklagst.",
      "Won a match after being two holes behind.",
      { 252, 230, 206, 255 } },
};
constexpr int TourCount = static_cast<int>( sizeof( Tour ) / sizeof( Tour[0] ) );
static_assert( TourCount == static_cast<int>( TourStickerE::COUNT ), "a sticker for each" );

/** @return a sticker's album id */
std::string idOf( int k )
{
    return std::string( "moment:" ) + Tour[std::clamp( k, 0, TourCount - 1 )].m_id;
}

/** @return how many entries they have in the album */
int tourEntries()
{
    return TourCount;
}

/**
 * @param[in] i  one of them
 * @return its album entry
 */
AlbumEntryS tourEntry( int i )
{
    const TourS &t = Tour[std::clamp( i, 0, TourCount - 1 )];
    return { idOf( i ), "Momente", "Moments", t.m_nameDe, t.m_nameEn, t.m_howDe, t.m_howEn };
}

const AlbumRegistrarS g_tourMoments( "tour", &tourEntries, &tourEntry );   ///< the page's stickers in the album

const Color Ink = { 60, 46, 40, 255 };        ///< lines
const Color White = { 255, 253, 246, 255 };   ///< paper, a glint
const Color Gold = { 246, 190, 66, 255 };     ///< rays, stars
const Color Skin = { 250, 214, 186, 255 };    ///< faces, mittens

/** @brief A small round face with a smile. */
void face( const PenS &p, float x, float y, float r, Color skin, Color hat, float blink )
{
    p.circ( x, y, r, skin );
    p.ell( x, y - r * 0.52f, r * 1.02f, r * 0.56f, hat );
    p.ell( x, y - r * 0.18f, r * 1.12f, r * 0.17f,
           { static_cast<unsigned char>( hat.r * 0.84f ), static_cast<unsigned char>( hat.g * 0.84f ),
             static_cast<unsigned char>( hat.b * 0.84f ), 255 } );
    for ( float s : { -1.0f, 1.0f } ) p.ell( x + s * r * 0.36f, y + r * 0.18f, r * 0.12f, r * 0.17f * blink, Ink );
    p.arc( x, y + r * 0.32f, r * 0.34f, 0.5f, Pi - 0.5f, r * 0.11f, { 186, 84, 74, 255 }, 7 );
}

/** @brief A heart. */
void heart( const PenS &p, float x, float y, float r, Color c )
{
    p.circ( x - r * 0.46f, y - r * 0.22f, r * 0.54f, c );
    p.circ( x + r * 0.46f, y - r * 0.22f, r * 0.54f, c );
    p.tri( x - r * 0.97f, y + r * 0.02f, x + r * 0.97f, y + r * 0.02f, x, y + r * 1.02f, c );
}

/** @brief The flag in its hole. */
void flag( const PenS &p, float x, float y, float h, Color cloth, float wave )
{
    p.ell( x, y, h * 0.20f, h * 0.06f, { 64, 104, 60, 255 } );
    p.line( x, y, x, y - h, 0.045f, White );
    p.tri( x + 0.02f, y - h, x + h * 0.56f, y - h * ( 0.80f + 0.04f * wave ), x + 0.02f, y - h * 0.60f, cloth );
}

}   // namespace

void tourStickers( std::vector<StickerS> &out )
{
    for ( int k = 0; k < TourCount; ++k )
    {
        const TourS &t = Tour[k];
        StickerS     s;
        s.m_id = idOf( k );
        s.m_nameDe = t.m_nameDe, s.m_nameEn = t.m_nameEn;
        s.m_howDe = t.m_howDe, s.m_howEn = t.m_howEn;
        s.m_icon = StickerIconE::TOUR;
        s.m_kind = k;
        out.push_back( s );
    }
}

bool tourMoment( TourStickerE k )
{
    SettingsS *s = achievementsSettings();
    if ( !s ) return false;
    const int i = std::clamp( static_cast<int>( k ), 0, TourCount - 1 );
    if ( !s->m_discovered.insert( idOf( i ) ).second ) return false;
    toastShow( L( Tour[i].m_nameDe, Tour[i].m_nameEn ), L( "Neuer Sticker fürs Heft!", "A new sticker for the book!" ),
               { 232, 128, 150, 255 } );
    albumRewardsCheck();   // a full page earns its reward
    return true;
}

void tourSticker( const PenS &p, int kind, float time )
{
    const float blink = std::fmod( time + 1.3f * static_cast<float>( kind ), 4.3f ) < 0.13f ? 0.15f : 1.0f;
    const float wave = std::sin( time * 2.2f + static_cast<float>( kind ) );
    switch ( static_cast<TourStickerE>( std::clamp( kind, 0, TourCount - 1 ) ) )
    {
    case TourStickerE::STORY:
        // A speech bubble with a heart, whoever tells it below.
        p.ell( 0.10f, -0.22f, 0.54f, 0.38f, { 176, 204, 224, 255 } );
        p.ell( 0.10f, -0.24f, 0.51f, 0.35f, White );
        p.tri( -0.24f, 0.02f, -0.02f, 0.06f, -0.30f, 0.26f, White );
        heart( p, 0.10f, -0.24f, 0.19f + 0.012f * wave, { 236, 98, 104, 255 } );
        face( p, -0.40f, 0.44f, 0.24f, Skin, { 84, 152, 208, 255 }, blink );
        break;
    case TourStickerE::PAIR:
        // Two heads leaning together, one scarf round both.
        face( p, -0.29f, -0.06f, 0.32f, Skin, { 236, 126, 116, 255 }, blink );
        face( p, 0.29f, -0.06f, 0.32f, { 206, 150, 110, 255 }, { 92, 160, 120, 255 }, 1.0f );
        p.arc( 0.0f, -0.12f, 0.62f, Pi * 0.17f, Pi * 0.83f, 0.17f, { 246, 190, 66, 255 }, 12 );
        for ( int i = 0; i < 5; ++i )
        {
            const float a = Pi * ( 0.24f + 0.13f * static_cast<float>( i ) );
            p.line( std::cos( a ) * 0.54f, -0.12f + std::sin( a ) * 0.54f, std::cos( a ) * 0.70f,
                    -0.12f + std::sin( a ) * 0.70f, 0.05f, { 214, 92, 80, 255 } );
        }
        heart( p, 0.0f, -0.56f, 0.12f, { 236, 98, 104, 255 } );
        break;
    case TourStickerE::EIGHT:
    {
        // Eight heads round the flag.
        static const Color hats[8] = { { 236, 126, 116, 255 }, { 250, 196, 84, 255 },  { 120, 184, 104, 255 },
                                       { 88, 156, 214, 255 },  { 186, 132, 206, 255 }, { 244, 156, 88, 255 },
                                       { 92, 170, 160, 255 },  { 226, 110, 160, 255 } };
        p.circ( 0.0f, 0.02f, 0.40f, { 142, 200, 112, 255 } );
        flag( p, -0.04f, 0.20f, 0.44f, { 226, 74, 66, 255 }, wave );
        for ( int i = 0; i < 8; ++i )
        {
            const float a = 2.0f * Pi * ( static_cast<float>( i ) + 0.5f ) / 8.0f;
            face( p, std::cos( a ) * 0.60f, 0.02f + std::sin( a ) * 0.60f, 0.165f,
                  i % 3 == 1 ? Color{ 190, 134, 96, 255 } : Skin, hats[i], i == 3 ? blink : 1.0f );
        }
        break;
    }
    case TourStickerE::FRIEND:
        // An open book, five ribbons, a heart over it.
        p.quad( -0.62f, -0.10f, 0.0f, 0.02f, 0.0f, 0.50f, -0.62f, 0.38f, { 150, 92, 120, 255 } );
        p.quad( 0.62f, -0.10f, 0.0f, 0.02f, 0.0f, 0.50f, 0.62f, 0.38f, { 150, 92, 120, 255 } );
        p.quad( -0.56f, -0.16f, 0.0f, -0.03f, 0.0f, 0.42f, -0.56f, 0.30f, White );
        p.quad( 0.56f, -0.16f, 0.0f, -0.03f, 0.0f, 0.42f, 0.56f, 0.30f, { 246, 240, 226, 255 } );
        for ( int i = 0; i < 3; ++i )
        {
            const float y = 0.00f + 0.11f * static_cast<float>( i );
            p.line( -0.46f, y - 0.03f, -0.10f, y + 0.05f, 0.03f, { 190, 176, 164, 255 } );
            p.line( 0.46f, y - 0.03f, 0.10f, y + 0.05f, 0.03f, { 190, 176, 164, 255 } );
        }
        p.line( 0.0f, -0.03f, 0.0f, 0.44f, 0.03f, { 200, 188, 174, 255 } );
        heart( p, 0.0f, -0.44f + 0.02f * wave, 0.20f, { 236, 98, 104, 255 } );
        for ( float s : { -1.0f, 1.0f } )
            p.circ( s * 0.34f, -0.44f - 0.03f * s * wave, 0.05f, Gold ), p.circ( s * 0.50f, -0.30f, 0.035f, Gold );
        break;
    case TourStickerE::LAST_GREEN:
        // The green behind its rope, two who watch.
        p.ell( 0.0f, 0.34f, 0.70f, 0.30f, { 142, 200, 112, 255 } );
        p.ell( 0.06f, 0.36f, 0.50f, 0.18f, { 170, 220, 136, 255 } );
        flag( p, 0.16f, 0.36f, 0.86f, { 226, 74, 66, 255 }, wave );
        face( p, -0.46f, -0.10f, 0.19f, Skin, { 88, 156, 214, 255 }, blink );
        face( p, -0.12f, -0.16f, 0.17f, { 190, 134, 96, 255 }, { 250, 196, 84, 255 }, 1.0f );
        p.arc( -0.34f, -0.02f, 0.36f, Pi * 0.12f, Pi * 0.88f, 0.045f, { 240, 226, 196, 255 }, 10 );
        for ( float x : { -0.68f, 0.0f } ) p.line( x, 0.06f, x, 0.36f, 0.06f, { 186, 124, 76, 255 } );
        p.circ( 0.40f, 0.42f, 0.06f, White );
        break;
    case TourStickerE::APPLAUSE:
        // Mittens clapping, rays.
        for ( int i = 0; i < 7; ++i )
        {
            const float a = Pi * ( 1.10f + 0.80f * static_cast<float>( i ) / 6.0f ),
                        r = 0.60f + 0.03f * wave * ( i % 2 ? 1.0f : -1.0f );
            p.line( std::cos( a ) * r, 0.04f + std::sin( a ) * r, std::cos( a ) * ( r + 0.16f ),
                    0.04f + std::sin( a ) * ( r + 0.16f ), 0.055f, Gold );
        }
        for ( float s : { -1.0f, 1.0f } )
        {
            const float gap = 0.03f + 0.03f * ( 0.5f + 0.5f * wave );
            p.line( s * 0.52f, 0.60f, s * 0.26f, 0.26f, 0.20f,
                    s < 0.0f ? Color{ 92, 160, 120, 255 } : Color{ 236, 126, 116, 255 } );
            p.ell( s * ( 0.12f + gap ), -0.02f, 0.14f, 0.32f, Skin, s * -0.18f );
            p.ell( s * ( 0.28f + gap ), 0.10f, 0.07f, 0.15f, Skin, s * 0.62f );
            p.line( s * 0.19f, 0.31f, s * 0.35f, 0.20f, 0.07f, White );
        }
        break;
    case TourStickerE::DISTANCE:
    {
        // A path of eighteen dots to the flag.
        flag( p, 0.38f, -0.16f, 0.46f, { 226, 74, 66, 255 }, wave );
        for ( int i = 0; i < 18; ++i )
        {
            const float t = static_cast<float>( i ) / 17.0f;
            const float x = -0.58f + 0.96f * t, y = 0.46f - 0.60f * t + 0.20f * std::sin( t * 2.0f * Pi );
            p.circ( x, y, 0.050f,
                    i % 3 == 2   ? Color{ 236, 126, 116, 255 }
                    : i % 3 == 1 ? Color{ 250, 196, 84, 255 }
                                 : Color{ 92, 160, 120, 255 } );
        }
        p.circ( -0.62f, 0.50f, 0.10f, White );
        p.arc( -0.62f, 0.50f, 0.10f, 0.0f, 2.0f * Pi, 0.02f, { 170, 172, 178, 255 }, 14 );
        break;
    }
    default:
        // Three steps up, a ball on the highest, a star.
        for ( int i = 0; i < 3; ++i )
        {
            const float x = -0.58f + 0.38f * static_cast<float>( i ), y = 0.34f - 0.24f * static_cast<float>( i );
            p.box( x, y, 0.40f, 0.56f - y,
                   i == 2   ? Color{ 246, 190, 66, 255 }
                   : i == 1 ? Color{ 250, 212, 124, 255 }
                            : Color{ 252, 232, 176, 255 } );
            p.box( x, y, 0.40f, 0.045f, White );
        }
        p.arc( -0.02f, 0.32f, 0.66f, Pi * 1.04f, Pi * 1.44f, 0.05f, { 214, 92, 80, 255 }, 10 );
        p.tri( 0.02f, -0.36f, -0.16f, -0.42f, -0.10f, -0.18f, { 214, 92, 80, 255 } );
        p.circ( 0.38f, -0.29f + 0.03f * wave, 0.15f, White );
        p.arc( 0.38f, -0.29f + 0.03f * wave, 0.15f, 0.0f, 2.0f * Pi, 0.022f, { 170, 172, 178, 255 }, 16 );
        for ( float s : { -1.0f, 1.0f } ) p.circ( 0.38f + s * 0.05f, -0.31f + 0.03f * wave, 0.020f, Ink );
        p.arc( 0.38f, -0.28f + 0.03f * wave, 0.05f, 0.4f, Pi - 0.4f, 0.02f, Ink, 6 );
        break;
    }
}

Color tourStickerColor( int kind )
{
    return Tour[std::clamp( kind, 0, TourCount - 1 )].m_badge;
}

}   // namespace evergreen
