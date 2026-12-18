/**
 * @file PhotoFrames.cpp
 * @brief The photo mode's filters, frames and buttons.
 * @author Rene Weller
 */
#include "PhotoFrames.h"

#include "CritterAlbum.h"
#include "Lang.h"
#include "MathUtil.h"
#include "StickerArt.h"
#include "Stickers.h"
#include "Ui.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <vector>

namespace evergreen
{

namespace
{

/** @brief Soft dark edges. */
void vignette( float w, float h, unsigned char a )
{
    const int e = static_cast<int>( std::min( w, h ) * 0.22f );
    DrawRectangleGradientV( 0, 0, static_cast<int>( w ), e, { 0, 0, 0, a }, { 0, 0, 0, 0 } );
    DrawRectangleGradientV( 0, static_cast<int>( h ) - e, static_cast<int>( w ), e, { 0, 0, 0, 0 }, { 0, 0, 0, a } );
    DrawRectangleGradientH( 0, 0, e, static_cast<int>( h ), { 0, 0, 0, a }, { 0, 0, 0, 0 } );
    DrawRectangleGradientH( static_cast<int>( w ) - e, 0, e, static_cast<int>( h ), { 0, 0, 0, 0 }, { 0, 0, 0, a } );
}

/** @brief A text with an outline (the postcard's greeting). */
void outlined( const Ui &ui, const std::string &t, float x, float y, float size, Color fill, Color line )
{
    const float o = std::max( 1.5f, size * 0.045f );
    for ( int i = 0; i < 8; ++i )
    {
        const float a = i * Pi * 0.25f;
        ui.text( t, x + std::cos( a ) * o, y + std::sin( a ) * o, size, line, AlignE::LEFT, false );
    }
    ui.text( t, x + o * 0.6f, y + o * 1.6f, size, { 0, 0, 0, 70 }, AlignE::LEFT, false );
    ui.text( t, x, y, size, fill, AlignE::LEFT, false );
}

/** @return today as "18.12.2026" / "18 Dec 2026" */
std::string today()
{
    const std::time_t now = std::time( nullptr );
    std::tm           t{};
#ifdef _WIN32
    localtime_s( &t, &now );
#else
    localtime_r( &now, &t );
#endif
    static const char *months[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    return language() == LangE::DE ? TextFormat( "%d.%d.%d", t.tm_mday, t.tm_mon + 1, t.tm_year + 1900 ) : TextFormat( "%d %s %d", t.tm_mday, months[t.tm_mon], t.tm_year + 1900 );
}

}   // namespace

const char *photoFilterName( int f )
{
    switch ( static_cast<PhotoFilterE>( f ) )
    {
    case PhotoFilterE::WARM: return L( "Warm", "Warm" );
    case PhotoFilterE::PASTEL: return L( "Pastell", "Pastel" );
    case PhotoFilterE::EVENING: return L( "Abend", "Evening" );
    default: return L( "Ohne", "None" );
    }
}

const char *photoFrameName( int f )
{
    switch ( static_cast<PhotoFrameE>( f ) )
    {
    case PhotoFrameE::POLAROID: return L( "Polaroid", "Polaroid" );
    case PhotoFrameE::POSTCARD: return L( "Postkarte", "Postcard" );
    case PhotoFrameE::GILDED: return L( "Goldrahmen", "Gilded" );
    case PhotoFrameE::STICKERS: return L( "Sticker", "Stickers" );
    default: return L( "Ohne", "None" );
    }
}

bool photoFrameOpen( int f )
{
    if ( f == static_cast<int>( PhotoFrameE::GILDED ) ) return albumRewardOpen( REWARD_GOLD_FRAME );
    if ( f == static_cast<int>( PhotoFrameE::STICKERS ) ) return albumRewardOpen( REWARD_STICKER_FRAME );
    return f >= 0 && f < static_cast<int>( PhotoFrameE::COUNT );
}

int photoFrameNext( int f, int dir )
{
    const int n = static_cast<int>( PhotoFrameE::COUNT );
    for ( int k = 0; k < n; ++k )
    {
        f = ( ( f + dir ) % n + n ) % n;
        if ( photoFrameOpen( f ) ) return f;
    }
    return 0;
}

void drawPhotoLook( const Ui &ui, int filter, int frame, const std::string &courseId, const std::string &course, float time )
{
    const float w = static_cast<float>( GetScreenWidth() ), h = static_cast<float>( GetScreenHeight() );
    const int   wi = GetScreenWidth(), hi = GetScreenHeight();
    // The filter: a multiplied tint, a little light added, the edges.
    switch ( static_cast<PhotoFilterE>( filter ) )
    {
    case PhotoFilterE::WARM:
        BeginBlendMode( BLEND_MULTIPLIED );
        DrawRectangle( 0, 0, wi, hi, { 255, 230, 196, 255 } );
        EndBlendMode();
        BeginBlendMode( BLEND_ADDITIVE );
        DrawRectangleGradientV( 0, 0, wi, hi, { 36, 20, 0, 255 }, { 18, 8, 0, 255 } );
        EndBlendMode();
        vignette( w, h, 50 );
        break;
    case PhotoFilterE::PASTEL:
        DrawRectangle( 0, 0, wi, hi, { 255, 250, 252, 64 } );
        BeginBlendMode( BLEND_MULTIPLIED );
        DrawRectangleGradientV( 0, 0, wi, hi, { 246, 236, 250, 255 }, { 252, 240, 236, 255 } );
        EndBlendMode();
        BeginBlendMode( BLEND_ADDITIVE );
        DrawRectangle( 0, 0, wi, hi, { 18, 14, 22, 255 } );
        EndBlendMode();
        break;
    case PhotoFilterE::EVENING:
        BeginBlendMode( BLEND_MULTIPLIED );
        DrawRectangleGradientV( 0, 0, wi, hi, { 214, 176, 222, 255 }, { 255, 196, 150, 255 } );
        EndBlendMode();
        BeginBlendMode( BLEND_ADDITIVE );
        DrawRectangleGradientV( 0, hi / 2, wi, hi - hi / 2, { 0, 0, 0, 255 }, { 50, 22, 0, 255 } );
        EndBlendMode();
        vignette( w, h, 95 );
        break;
    default: break;
    }
    // The frame.
    const Color ink = { 60, 52, 66, 255 };
    switch ( static_cast<PhotoFrameE>( frame ) )
    {
    case PhotoFrameE::POLAROID:
    {
        const float side = h * 0.04f, bottom = h * 0.17f;
        const Color paper = { 250, 250, 244, 255 };
        DrawRectangle( 0, 0, wi, static_cast<int>( side ), paper );
        DrawRectangle( 0, hi - static_cast<int>( bottom ), wi, static_cast<int>( bottom ), paper );
        DrawRectangle( 0, 0, static_cast<int>( side ), hi, paper );
        DrawRectangle( wi - static_cast<int>( side ), 0, static_cast<int>( side ), hi, paper );
        DrawRectangleLinesEx( { side - 1.0f, side - 1.0f, w - side * 2.0f + 2.0f, h - side - bottom + 2.0f }, 2.0f, { 220, 218, 210, 255 } );
        const std::string cap = course + "  ·  " + today();
        ui.text( cap, side * 2.0f, h - bottom * 0.68f, bottom * 0.36f, ink, AlignE::LEFT, false );
        ui.text( L( "Evergreen Open", "Evergreen Open" ), w - side * 2.0f, h - bottom * 0.52f, bottom * 0.2f, { 150, 140, 150, 255 }, AlignE::RIGHT, false );
        break;
    }
    case PhotoFrameE::POSTCARD:
    {
        // A cream edge with airmail stripes, the greeting, a stamp with a postmark.
        const float edge = h * 0.035f;
        const Color cream = { 246, 238, 220, 255 };
        DrawRectangle( 0, 0, wi, static_cast<int>( edge ), cream );
        DrawRectangle( 0, hi - static_cast<int>( edge ), wi, static_cast<int>( edge ), cream );
        DrawRectangle( 0, 0, static_cast<int>( edge ), hi, cream );
        DrawRectangle( wi - static_cast<int>( edge ), 0, static_cast<int>( edge ), hi, cream );
        const float st = edge * 0.9f;
        int         k = 0;
        for ( float x = 0.0f; x < w; x += st, ++k )
        {
            const Color c = k % 2 ? Color{ 214, 70, 70, 255 } : Color{ 60, 100, 190, 255 };
            DrawTriangle( { x, 0 }, { x + st * 0.5f, edge * 0.35f }, { x + st, 0 }, c );
            DrawTriangle( { x, h }, { x + st, h }, { x + st * 0.5f, h - edge * 0.35f }, c );
        }
        DrawRectangleLinesEx( { edge, edge, w - edge * 2.0f, h - edge * 2.0f }, 3.0f, { 255, 255, 255, 200 } );
        const bool        der = courseId == "goldbuche" || courseId == "almwiese";
        const std::string greet = language() == LangE::DE ? std::string( der ? "Grüße von der " : "Grüße vom " ) + course : std::string( "Greetings from " ) + course;
        float             size = h * 0.11f;
        size = std::min( size, size * ( w * 0.66f ) / std::max( 1.0f, ui.width( greet, size ) ) );
        outlined( ui, greet, edge * 2.4f, edge * 1.6f, size, { 255, 214, 90, 255 }, { 110, 50, 40, 255 } );
        // The stamp: perforated, a little painting of a hill and a flag.
        const float sw = h * 0.13f, sh = h * 0.16f, sx = w - edge * 2.0f - sw, sy = edge * 1.8f;
        DrawRectangleRec( { sx + 3.0f, sy + 4.0f, sw, sh }, { 0, 0, 0, 60 } );
        DrawRectangleRec( { sx, sy, sw, sh }, { 252, 250, 244, 255 } );
        const float r = sw * 0.045f;
        for ( float t = 0.0f; t <= 1.0f; t += 0.1f )
        {
            for ( float yy : { sy, sy + sh } ) DrawCircleV( { sx + sw * t, yy }, r, cream );
            for ( float xx : { sx, sx + sw } ) DrawCircleV( { xx, sy + sh * t }, r, cream );
        }
        const Rectangle art = { sx + sw * 0.12f, sy + sh * 0.1f, sw * 0.76f, sh * 0.62f };
        DrawRectangleGradientV( static_cast<int>( art.x ), static_cast<int>( art.y ), static_cast<int>( art.width ), static_cast<int>( art.height ), { 150, 200, 236, 255 },
                                { 220, 236, 246, 255 } );
        DrawEllipse( static_cast<int>( art.x + art.width * 0.5f ), static_cast<int>( art.y + art.height ), art.width * 0.62f, art.height * 0.42f, { 110, 176, 90, 255 } );
        DrawLineEx( { art.x + art.width * 0.62f, art.y + art.height * 0.62f }, { art.x + art.width * 0.62f, art.y + art.height * 0.22f }, 2.0f, WHITE );
        DrawTriangle( { art.x + art.width * 0.62f, art.y + art.height * 0.22f }, { art.x + art.width * 0.62f, art.y + art.height * 0.38f },
                      { art.x + art.width * 0.82f, art.y + art.height * 0.3f }, { 220, 70, 70, 255 } );
        DrawCircleV( { art.x + art.width * 0.24f, art.y + art.height * 0.28f }, art.width * 0.1f, { 255, 220, 110, 255 } );
        ui.text( "50", sx + sw * 0.5f, sy + sh * 0.74f, sh * 0.2f, { 200, 70, 70, 255 }, AlignE::CENTER, false );
        // The postmark over its corner.
        const Vector2 pm = { sx - sw * 0.1f, sy + sh * 0.75f };
        DrawRing( pm, sw * 0.34f, sw * 0.36f, 0.0f, 360.0f, 40, { 60, 60, 70, 170 } );
        DrawRing( pm, sw * 0.25f, sw * 0.265f, 0.0f, 360.0f, 40, { 60, 60, 70, 170 } );
        for ( int l = 0; l < 3; ++l )
            for ( int i = 0; i < 10; ++i )
            {
                const float x0 = pm.x + sw * 0.4f + i * sw * 0.09f, y0 = pm.y - sw * 0.12f + l * sw * 0.12f;
                DrawLineEx( { x0, y0 + std::sin( i * 1.3f ) * sw * 0.03f }, { x0 + sw * 0.09f, y0 + std::sin( ( i + 1 ) * 1.3f ) * sw * 0.03f }, 2.0f, { 60, 60, 70, 150 } );
            }
        break;
    }
    case PhotoFrameE::GILDED:
    {
        const float t = h * 0.06f;
        const Color light = { 252, 222, 120, 255 }, mid = { 222, 170, 60, 255 }, dark = { 150, 100, 30, 255 };
        for ( int i = 0; i < 4; ++i )
        {
            const float o = t * i / 4.0f, ww = t / 4.0f;
            const Color c = i == 0 ? dark : i == 1 ? light : i == 2 ? mid : dark;
            DrawRectangleRec( { o, o, w - 2.0f * o, ww }, c );
            DrawRectangleRec( { o, h - o - ww, w - 2.0f * o, ww }, c );
            DrawRectangleRec( { o, o, ww, h - 2.0f * o }, c );
            DrawRectangleRec( { w - o - ww, o, ww, h - 2.0f * o }, c );
        }
        for ( Vector2 cc : { Vector2{ t * 0.5f, t * 0.5f }, Vector2{ w - t * 0.5f, t * 0.5f }, Vector2{ t * 0.5f, h - t * 0.5f }, Vector2{ w - t * 0.5f, h - t * 0.5f } } )
        {
            DrawCircleV( cc, t * 0.75f, mid );
            DrawCircleV( cc, t * 0.5f, light );
            DrawCircleV( cc, t * 0.22f, dark );
        }
        break;
    }
    case PhotoFrameE::STICKERS:
    {
        const float edge = h * 0.06f;
        const Color band = { 252, 226, 236, 255 };
        DrawRectangle( 0, 0, wi, static_cast<int>( edge ), band );
        DrawRectangle( 0, hi - static_cast<int>( edge ), wi, static_cast<int>( edge ), band );
        DrawRectangle( 0, 0, static_cast<int>( edge ), hi, band );
        DrawRectangle( wi - static_cast<int>( edge ), 0, static_cast<int>( edge ), hi, band );
        // The stickers of the book all round, each a little turned.
        std::vector<const StickerS *> all;
        for ( int p = 0; p < stickerPageCount(); ++p )
            for ( const StickerS &s : stickerPage( p ).m_stickers ) all.push_back( &s );
        if ( all.empty() ) break;
        const float r = edge * 0.85f;
        int         n = 0;
        auto        put = [&]( float x, float y )
        {
            StickerLookS l;
            l.m_centre = { x, y };
            l.m_radius = r;
            l.m_rot = std::sin( n * 2.3f ) * 0.3f;
            l.m_time = time + n;
            drawSticker( ui, *all[static_cast<size_t>( n * 7 ) % all.size()], l );
            ++n;
        };
        for ( float x = r * 1.2f; x < w - r; x += r * 2.6f ) put( x, edge * 0.5f ), put( x + r * 1.3f, h - edge * 0.5f );
        for ( float y = r * 3.6f; y < h - r * 3.0f; y += r * 2.6f ) put( edge * 0.5f, y ), put( w - edge * 0.5f, y + r * 1.3f );
        break;
    }
    default: break;
    }
}

Rectangle photoButton( PhotoButtonE b )
{
    // A column on the right, clear of the frames' captions and greetings.
    const float W = Ui::viewW(), H = Ui::viewH(), s = Ui::scale();
    const float bw = 176.0f * s, bh = 50.0f * s, gap = 10.0f * s;
    const int   n = static_cast<int>( PhotoButtonE::COUNT ), i = static_cast<int>( b );
    const float y0 = H * 0.52f - ( n * bh + ( n - 1 ) * gap ) * 0.5f;
    return { W - bw - 70.0f * s, y0 + i * ( bh + gap ), bw, bh };
}

void drawPhotoButtons( const Ui &ui, int filter, int frame, bool posing )
{
    const float s = Ui::scale();
    for ( int i = 0; i < static_cast<int>( PhotoButtonE::COUNT ); ++i )
    {
        const PhotoButtonE b = static_cast<PhotoButtonE>( i );
        const Rectangle    r = photoButton( b );
        const bool         hot = CheckCollisionPointRec( Ui::mouse(), r );
        ui.panel( r, b == PhotoButtonE::SHOOT ? Color{ 96, 168, 84, 230 } : hot ? Color{ 60, 72, 66, 220 } : Color{ 30, 36, 34, 180 } );
        std::string label;
        switch ( b )
        {
        case PhotoButtonE::FILTER: label = std::string( L( "Filter: ", "Filter: " ) ) + photoFilterName( filter ); break;
        case PhotoButtonE::FRAME: label = std::string( L( "Rahmen: ", "Frame: " ) ) + photoFrameName( frame ); break;
        case PhotoButtonE::POSE: label = posing ? L( "Pose: an", "Pose: on" ) : L( "Pose!", "Pose!" ); break;
        case PhotoButtonE::SHOOT: label = L( "Foto", "Photo" ); break;
        default: label = L( "Zurück", "Back" ); break;
        }
        float size = 19.0f * s;
        size = std::min( size, size * ( r.width - 14.0f * s ) / std::max( 1.0f, ui.width( label, size ) ) );
        ui.text( label, r.x + r.width * 0.5f, r.y + ( r.height - size ) * 0.5f, size, { 255, 250, 240, 255 }, AlignE::CENTER, false );
    }
}

}   // namespace evergreen
