/**
 * @file PhotoCard.cpp
 * @brief The photo tasks in the game: the scene handed to the logic (PhotoTasks.h), the stickers, the card.
 * @author Rene Weller
 */
#include "PhotoTasks.h"

#include "Lang.h"
#include "Night.h"
#include "Season.h"
#include "Stickers.h"
#include "Ui.h"
#include "Weather.h"

#include <algorithm>
#include <string>

namespace evergreen
{

namespace
{

int g_card = -1;   ///< the task on the card (-1: the first open one)

/** @return the task's sticker is found */
bool done( int i )
{
    return stickerFound( std::string( "moment:" ) + photoTask( i ).m_id );
}

/** @return the next open task from i on, -1 when all are done */
int openFrom( int i )
{
    for ( int k = 0; k < PhotoTaskCount; ++k )
    {
        const int j = ( i + k ) % PhotoTaskCount;
        if ( !done( j ) ) return j;
    }
    return -1;
}

/** @return where the card is: top middle, clear of the buttons on the right */
Rectangle cardRect()
{
    const float s = Ui::scale(), w = std::min( 520.0f * s, Ui::viewW() * 0.62f );
    return { ( Ui::viewW() - w ) * 0.5f, 46.0f * s, w, 74.0f * s };   // under the "saved" line
}

}   // namespace

void photoTasksFrame( const Terrain &terrain, const Camera3D &camera, Vector3 golfer, bool posing, bool shot )
{
    const bool next = IsKeyPressed( KEY_FOUR ) || ( IsGamepadAvailable( 0 ) && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_RIGHT_THUMB ) ) ||
                      ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) && CheckCollisionPointRec( Ui::mouse(), cardRect() ) );
    if ( g_card < 0 || done( g_card ) ) g_card = openFrom( 0 );
    if ( next && g_card >= 0 ) g_card = openFrom( g_card + 1 );
    if ( !shot ) return;

    PhotoShotS p;
    p.m_camera = camera.position, p.m_target = camera.target, p.m_fovy = camera.fovy;
    p.m_aspect = static_cast<float>( GetScreenWidth() ) / std::max( 1, GetScreenHeight() );
    p.m_winter = activeSeason() == SeasonE::WINTER, p.m_autumn = activeSeason() == SeasonE::AUTUMN;
    p.m_dusk = weatherNow().m_dusk;
    p.m_subjects = photoCritters();
    if ( posing ) p.m_subjects.push_back( { PhotoThingE::POSING, golfer, 1.3f } );
    p.m_subjects.push_back( { PhotoThingE::FLAG, terrain.pin(), 2.2f } );
    for ( const DecorSpotS &d : terrain.hole().m_decor )
    {
        if ( d.m_kind != "bridge" && d.m_kind != "bench" ) continue;
        const Vector3 at = { d.m_pos.x, terrain.heightAt( d.m_pos.x, d.m_pos.y ), d.m_pos.y };
        p.m_subjects.push_back( { d.m_kind == "bridge" ? PhotoThingE::BRIDGE : PhotoThingE::BENCH, at, d.m_kind == "bridge" ? 2.5f : 0.9f } );
    }
    if ( p.m_dusk > 0.5f )
        for ( const Vector3 &at : nightLanternSpots( terrain ) ) p.m_subjects.push_back( { PhotoThingE::LANTERN, at, 1.45f } );
    for ( int i = 0; i < PhotoTaskCount; ++i )
        if ( !done( i ) && photoTaskMet( i, p, terrain ) ) stickerMoment( photoTask( i ).m_id );
}

void photoCardDraw( const Ui &ui )
{
    const float     s = Ui::scale();
    const Rectangle r = cardRect();
    int             have = 0;
    for ( int i = 0; i < PhotoTaskCount; ++i ) have += done( i ) ? 1 : 0;
    const bool        all = have == PhotoTaskCount;
    const PhotoTaskS &t = photoTask( std::max( g_card, 0 ) );
    ui.panel( r, { 250, 244, 228, 235 } );
    auto line = [&]( const std::string &text, float y, float size, Color c )
    {
        const float k = std::min( size, size * ( r.width - 24.0f * s ) / std::max( 1.0f, ui.width( text, size ) ) );
        ui.text( text, r.x + r.width * 0.5f, r.y + y, k, c, AlignE::CENTER, false );
    };
    line( TextFormat( L( "Fotoaufgabe %d/%d", "Photo task %d/%d" ), have, PhotoTaskCount ), 6.0f * s, 18.0f * s, { 130, 116, 100, 255 } );
    line( all ? L( "Alle geschafft!", "All done!" ) : L( t.m_nameDe, t.m_nameEn ), 25.0f * s, 25.0f * s, { 60, 52, 44, 255 } );
    if ( !all ) line( L( t.m_hintDe, t.m_hintEn ), 52.0f * s, 18.0f * s, { 110, 98, 86, 255 } );
}

}   // namespace evergreen
