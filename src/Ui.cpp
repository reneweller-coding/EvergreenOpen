/**
 * @file Ui.cpp
 * @brief Text and panels.
 * @author Rene Weller
 */
#include "Ui.h"

#include "Assets.h"
#include "Lang.h"
#include "Palette.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>

namespace evergreen
{

Color goodColor()
{
    return paletteColor( PaletteE::GOOD );
}

Color warnColor()
{
    return paletteColor( PaletteE::WARN );
}

Color badColor()
{
    return paletteColor( PaletteE::BAD );
}

void Ui::init()
{
    int                  size = 0;
    const unsigned char *data = embeddedAsset( "Barlow-Regular.ttf", &size );
    std::vector<int>     cps;
    for ( int c = 32; c < 127; ++c ) cps.push_back( c );
    for ( int c = 0xA0; c <= 0xFF; ++c ) cps.push_back( c );     // Latin-1: umlauts and the names of the field
    for ( int c = 0x100; c <= 0x17F; ++c ) cps.push_back( c );   // Latin Extended-A: the Czech, Polish, Slovene names
    for ( int c : { 0x2013, 0x2212, 0x2026, 0x2039, 0x203A, 0x2018, 0x2019, 0x201C, 0x201D, 0x201E, 0x2022 } ) cps.push_back( c );
    if ( data && size > 0 )
    {
        m_font = LoadFontFromMemory( ".ttf", data, size, 72, cps.data(), static_cast<int>( cps.size() ) );
        GenTextureMipmaps( &m_font.texture );
        SetTextureFilter( m_font.texture, TEXTURE_FILTER_TRILINEAR );
        m_loaded = m_font.texture.id > 0;
    }
    if ( !m_loaded ) m_font = GetFontDefault();
}

void Ui::shutdown()
{
    if ( m_loaded ) UnloadFont( m_font );
    m_loaded = false;
}

namespace
{
InsetS g_inset;
float  g_userScale = 1.0f;
float  g_textScale = 1.0f;
}   // namespace

float Ui::scale()
{
    return viewH() / 800.0f * g_userScale * g_textScale;
}

void Ui::setInset( const InsetS &inset )
{
    g_inset = inset;
}

InsetS Ui::inset()
{
    return g_inset;
}

void Ui::setUserScale( float k )
{
    g_userScale = k > 0.2f ? k : 1.0f;
}

float Ui::userScale()
{
    return g_userScale;
}

void Ui::setTextScale( float k )
{
    g_textScale = k > 0.5f ? k : 1.0f;
}

float Ui::textScale()
{
    return g_textScale;
}

float Ui::textSizeFactor( int size )
{
    return size >= 2 ? 1.25f : size == 1 ? 1.12f : 1.0f;
}

namespace
{
bool g_touch = false;
}   // namespace

void Ui::setTouch( bool on )
{
    g_touch = on;
}

bool Ui::touch()
{
    return g_touch;
}

Vector2 Ui::mouse()
{
    const Vector2 m = GetMousePosition();
    return { m.x - g_inset.m_left, m.y - g_inset.m_top };
}

float Ui::viewW()
{
    return std::max( 1.0f, static_cast<float>( GetScreenWidth() ) - g_inset.m_left - g_inset.m_right );
}

float Ui::viewH()
{
    return std::max( 1.0f, static_cast<float>( GetScreenHeight() ) - g_inset.m_top - g_inset.m_bottom );
}

float Ui::width( const std::string &text, float size ) const
{
    return MeasureTextEx( m_font, text.c_str(), size, 0.0f ).x;
}

/** @brief To look for: EVERGREEN_TEXTS=1 prints every text drawn smaller than LeastText once (numbers as #). */
static void noteSmall( const std::string &text, float size )
{
    static const bool on = std::getenv( "EVERGREEN_TEXTS" ) != nullptr;
    if ( !on || size >= ( Ui::LeastText - 0.05f ) * Ui::scale() ) return;
    static std::set<std::string> seen;
    std::string                  key = text;
    for ( char &c : key )
        if ( c >= '0' && c <= '9' ) c = '#';
    if ( seen.insert( key ).second ) std::printf( "small text %.1f: %s\n", size / Ui::scale(), key.c_str() );
}

void Ui::text( const std::string &text, float x, float y, float size, Color color, AlignE align, bool shadow ) const
{
    noteSmall( text, size );
    if ( align != AlignE::LEFT )
    {
        const float w = width( text, size );
        x -= align == AlignE::CENTER ? w * 0.5f : w;
    }
    if ( shadow )
    {
        const float o = std::max( 1.0f, size * 0.05f );
        DrawTextEx( m_font, text.c_str(), { x + o, y + o }, size, 0.0f,
                    { 0, 0, 0, static_cast<unsigned char>( color.a * 0.55f ) } );
    }
    DrawTextEx( m_font, text.c_str(), { x, y }, size, 0.0f, color );
}

void Ui::panel( Rectangle r, Color fill ) const
{
    DrawRectangleRounded( r, 0.18f, 8, fill );
}

std::string number( float v, int decimals, bool sign )
{
    char buf[64];
    // What rounds to zero is zero (no "-0,0").
    if ( std::fabs( v ) < 0.5f * std::pow( 10.0f, static_cast<float>( -decimals ) ) ) v = 0.0f;
    std::snprintf( buf, sizeof( buf ), sign ? "%+.*f" : "%.*f", decimals, v );
    std::string s = buf;
    if ( language() == LangE::DE )
        for ( char &c : s )
            if ( c == '.' ) c = ',';
    // A real minus sign.
    if ( !s.empty() && s[0] == '-' ) s = "\xE2\x88\x92" + s.substr( 1 );
    return s;
}

}   // namespace evergreen
