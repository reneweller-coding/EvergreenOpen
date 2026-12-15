/**
 * @file CritterAlbum.cpp
 * @brief The album's entries, the discovery record in the settings and the toast "Entdeckt: Eichhörnchen".
 * @author Rene Weller
 */
#include "CritterAlbum.h"

#include "Achievements.h"
#include "Album.h"
#include "Critters.h"
#include "GameHud.h"
#include "Lang.h"
#include "Voice.h"
#include "Showcase.h"

#include <algorithm>

namespace evergreen
{

namespace
{

SettingsS  *g_settings = nullptr;   ///< the settings the layer saw last
std::string g_toast;                ///< the toast's text
double      g_toastAt = -100.0;     ///< when it came (raylib's clock)

/** @return the settings key of a kind */
std::string keyOf( CritterKindE k )
{
    return std::string( "critter:" ) + kindOps( k ).m_id;
}

/** @brief The toast, drawn as a HUD element. */
void drawToast( const HudContextS &h )
{
    const float age = static_cast<float>( GetTime() - g_toastAt );
    if ( age < 0.0f || age > 3.6f || !h.m_ui ) return;
    if ( hudQuiet() ) { g_toastAt += GetFrameTime(); return; }   // waits while a replay, banner or slow motion shows (Showcase.h)
    const float a = std::min( std::min( age / 0.3f, ( 3.6f - age ) / 0.5f ), 1.0f );
    const float w = Ui::viewW(), s = Ui::scale();
    const float width = h.m_ui->width( g_toast, 26.0f * s ) + 60.0f * s, y = ( h.m_toastY > 0.0f ? h.m_toastY : 86.0f * s ) - ( 1.0f - a ) * 14.0f * s;
    const float x = h.m_toastX >= 0.0f ? h.m_toastX : w * 0.5f - width * 0.5f;   // GameHud moves it aside while aiming
    h.m_ui->panel( { x, y, width, 46.0f * s }, { 40, 60, 48, static_cast<unsigned char>( 190.0f * a ) } );
    h.m_ui->text( g_toast, x + width * 0.5f, y + 8.0f * s, 26.0f * s, { 255, 244, 214, static_cast<unsigned char>( 255.0f * a ) }, AlignE::CENTER );
}

const HudRegistrarS g_hud( "critter_toast", 85, &drawToast );

/**
 * @param[in] i  a kind's index
 * @return its entry in the menu's album (source "critters"; found = the settings counter critter:<id>, see albumFound())
 */
AlbumEntryS critterEntry( int i )
{
    const CritterAlbumEntryS e = critterAlbumEntry( i );
    return { "critter:" + e.m_id, "Tiere", "Animals", e.m_nameDe, e.m_nameEn, e.m_descDe, e.m_descEn };
}

const AlbumRegistrarS g_critters( "critters", &critterAlbumCount, &critterEntry );   ///< the animals in Album -> Collection

}   // namespace

int critterAlbumCount()
{
    return static_cast<int>( CritterKindE::COUNT );
}

CritterAlbumEntryS critterAlbumEntry( int i )
{
    const CritterKindE k = static_cast<CritterKindE>( std::clamp( i, 0, critterAlbumCount() - 1 ) );
    const KindOpsS    &o = kindOps( k );
    bool               found = false;
    if ( g_settings )
    {
        const auto it = g_settings->m_stats.find( keyOf( k ) );
        found = it != g_settings->m_stats.end() && it->second > 0.0f;
    }
    return { o.m_id, o.m_nameDe, o.m_nameEn, o.m_descDe, o.m_descEn, found };
}

int critterAlbumFound()
{
    int n = 0;
    for ( int i = 0; i < critterAlbumCount(); ++i ) n += critterAlbumEntry( i ).m_discovered ? 1 : 0;
    return n;
}

void critterDiscover( CritterKindE k, SettingsS *s )
{
    if ( !s ) return;
    g_settings = s;
    float &v = s->m_stats[keyOf( k )];
    if ( v > 0.0f ) return;
    v = 1.0f;
    s->m_discovered.insert( keyOf( k ) );   // the menu's album; the toast below is the only announcement
    achievementsCheck();                     // all_animals
    const KindOpsS &o = kindOps( k );
    g_toast = std::string( L( "Entdeckt: ", "Discovered: " ) ) + L( o.m_nameDe, o.m_nameEn );
    g_toastAt = GetTime();
    voiceCritter( o.m_id );   // "Oh, ein Eichhörnchen!" (src/Voice.cpp; silent for kinds without a line)
}

void drawCritterAlbum( const Ui &ui, float x, float y, float w, float size )
{
    ui.text( std::string( L( "Tiere entdeckt: ", "Animals discovered: " ) ) + std::to_string( critterAlbumFound() ) + "/" +
                 std::to_string( critterAlbumCount() ),
             x, y, size * 1.2f, { 255, 244, 214, 255 } );
    for ( int i = 0; i < critterAlbumCount(); ++i )
    {
        const CritterAlbumEntryS e = critterAlbumEntry( i );
        const float              yy = y + size * ( 2.0f + 1.5f * static_cast<float>( i ) );
        ui.text( e.m_discovered ? L( e.m_nameDe.c_str(), e.m_nameEn.c_str() ) : "???", x, yy, size, e.m_discovered ? Color{ 255, 255, 255, 255 } : Color{ 160, 160, 160, 255 } );
        if ( e.m_discovered ) ui.text( L( e.m_descDe.c_str(), e.m_descEn.c_str() ), x + w * 0.28f, yy, size * 0.85f, { 220, 226, 214, 255 } );
    }
}

}   // namespace evergreen
