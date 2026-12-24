/**
 * @file CritterAlbum.cpp
 * @brief The album's entries, the discovery record in the settings and the toast "Entdeckt: Eichhörnchen".
 * @author Rene Weller
 */
#include "CritterAlbum.h"

#include "Achievements.h"
#include "Album.h"
#include "Career.h"
#include "Critters.h"
#include "GameHud.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Voice.h"
#include "Showcase.h"
#include "Stickers.h"

#include <algorithm>
#include <cmath>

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
    if ( h.m_slim )
    {
        // A small note at the side, a pawprint before it.
        const float     size = 17.0f * s, wide = h.m_ui->width( g_toast, size ) + 50.0f * s, high = 32.0f * s;
        const Rectangle r = { h.m_toastX >= 0.0f ? h.m_toastX - ( 1.0f - a ) * 14.0f * s : w * 0.5f - wide * 0.5f, h.m_toastY > 0.0f ? h.m_toastY : 66.0f * s, wide, high };
        hud::glass( r, a );
        const Vector2 c = { r.x + 21.0f * s, r.y + high * 0.56f };
        const Color   paw = hud::faded( hud::Amber, a );
        DrawEllipse( static_cast<int>( c.x ), static_cast<int>( c.y + 1.5f * s ), 4.6f * s, 3.8f * s, paw );
        for ( int k = 0; k < 4; ++k )
        {
            const float t = ( static_cast<float>( k ) - 1.5f ) * 0.55f;
            DrawCircleV( { c.x + std::sin( t ) * 8.0f * s, c.y + 1.0f * s - std::cos( t ) * 7.4f * s }, 1.9f * s, paw );
        }
        hud::textAt( *h.m_ui, g_toast, r.x + 36.0f * s, r.y + high * 0.5f, size, hud::faded( hud::Cream, a ) );
        return;
    }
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
    if ( const SettingsS *s = g_settings ? g_settings : achievementsSettings() )
    {
        const auto it = s->m_stats.find( keyOf( k ) );
        found = ( it != s->m_stats.end() && it->second > 0.0f ) || s->m_discovered.count( keyOf( k ) ) > 0;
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
    albumRewardsCheck();                     // a course's animals all found: its reward
    const KindOpsS &o = kindOps( k );
    g_toast = std::string( L( "Entdeckt: ", "Discovered: " ) ) + L( o.m_nameDe, o.m_nameEn );
    g_toastAt = GetTime();
    voiceCritter( o.m_id );   // "Oh, ein Eichhörnchen!" (src/Voice.cpp; silent for kinds without a line)
}

const AlbumRewardS &albumReward( int r )
{
    static const AlbumRewardS scarf = { "Tour-Schal", "Tour scarf", "Ein warmer Strickschal in den Farben der Evergreen Tour. Für alle, die dort Freunde gefunden haben.",
                                        "A warm knitted scarf in the colours of the Evergreen Tour. For everyone who has made friends there." };
    if ( r == REWARD_TOUR_SCARF ) return scarf;
    static const AlbumRewardS list[REWARD_COUNT] = {
        { "Eichhörnchenmütze", "Squirrel-ear hat", "Eine Bommelmütze mit zwei Pinselohren, wie die Eichhörnchen im Lindenhain.",
          "A bobble hat with two tufted ears, like the squirrels of Lindenhain." },
        { "Entengelber Regenhut", "Duck-yellow rain hat", "Ein Südwester so gelb wie die Entenküken am Silbersee – Regen kann kommen.",
          "A sou'wester as yellow as the ducklings on the Silbersee – let it rain." },
        { "Möwenweiße Kappe", "Gull-white cap", "Eine Schiffermütze, weiß wie die Möwen am Dünenkamm, mit einer kleinen Möwe vorn.",
          "A skipper's cap, white as the gulls of Dünenkamm, with a little gull on the front." },
        { "Eichelpulli", "Acorn jumper", "Ein warmer Strickpulli voller Eicheln, für den goldenen Herbst in der Goldbuche.",
          "A warm knitted jumper full of acorns, for the golden autumn of Goldbuche." },
        { "Edelweiß-Anstecker", "Edelweiss pin", "Ein kleines Edelweiß an der Brust, ein Gruß von der Almwiese.",
          "A little edelweiss on the chest, a greeting from the Almwiese." },
        { "Kirschblüten-Spange", "Cherry-blossom clip", "Eine rosa Blüte im Haar, frisch aus dem Kirschgarten.",
          "A pink blossom in the hair, fresh from the Kirschgarten." },
        { "Schafwollmütze", "Sheep-wool beanie", "Eine weiche Mütze aus der Wolle der Heidschnucken, ein Heidezweig steckt daran.",
          "A soft beanie of heath-sheep wool, with a sprig of heather pinned on." },
        { "Weinblatt-Strohhut", "Grape-leaf straw hat", "Ein Strohhut mit einem Band aus Weinlaub und einer kleinen Traube, von den Rebenhängen.",
          "A straw hat with a band of vine leaves and a little bunch of grapes, from the Rebenhang." },
        { "Goldene Ballspur", "Golden ball trail", "Dein Ball zieht eine goldene Spur durch die Luft. Für alle, die jedes Tier gefunden haben.",
          "Your ball draws a golden trail through the air. For everyone who found every animal." },
        { "Goldrahmen", "Gilded frame", "Ein goldener Bilderrahmen für den Fotomodus – und ein kleines gerahmtes Bild im Pokalregal.",
          "A gilded picture frame for the photo mode – and a little framed picture on the trophy shelf." },
        { "Wimpelkette", "Bunting", "Bunte Wimpel flattern an der Veranda des Clubhauses.", "Colourful bunting flutters along the clubhouse's veranda." },
        { "Wetterhahn", "Weathervane", "Ein kupferner Wetterhahn dreht sich auf dem Dach des Clubhauses.", "A copper cockerel turns with the wind on the clubhouse's roof." },
        { "Stickerrahmen", "Sticker frame", "Ein Fotorahmen voller Sticker – für alle, die das ganze Heft gefüllt haben.",
          "A photo frame full of stickers – for everyone who filled the whole book." },
        { "Schneekugel", "Snow globe", "Das Clubhaus im Schnee, unter Glas fürs Pokalregal – dazu der Ball „Christbaumkugel“ und die Spur „Schneeflocken“.",
          "The clubhouse in the snow, under glass for the trophy shelf – with the \"Christmas bauble\" ball and the \"Snowflakes\" trail." },
        { "Teamwimpel", "Team pennant", "Ein bestickter Wimpel für alle, die zusammen spielen. Er hängt neben dem Pokalregal.",
          "An embroidered pennant for everyone who plays together. It hangs beside the trophy shelf." },
        { "Festkörbchen", "Feast basket", "Ein Körbchen fürs Pokalregal, mit Osterei, Kleeblatt und Laterne – von jedem Fest des Jahres etwas.",
          "A little basket for the trophy shelf, with an Easter egg, a clover and a lantern – something from every feast of the year." },
        { "Anglerhut", "Angler's hat", "Ein weicher Hut mit bunten Fliegen und einer Feder am Band – und dazu der Ball „Koi“. Für alle, die am Wasser alles gefunden haben.",
          "A soft hat with bright flies and a feather in its band – and the \"Koi\" ball with it. For everyone who found everything by the water." },
        { "Meisterplakette", "Master's plaque", "Eine goldene Plakette auf dunklem Holz fürs Pokalregal – und dazu der Ball „Meistergold“. Für alle, die sich auf jedem Platz etwas getraut haben.",
          "A golden plaque on dark wood for the trophy shelf – and the \"Master gold\" ball with it. For everyone who dared something on every course." } };
    return list[std::clamp( r, 0, static_cast<int>( REWARD_COUNT ) - 1 )];
}

std::vector<int> themeCritters( ThemeE theme )
{
    using K = CritterKindE;
    std::vector<K> k;
    switch ( theme )
    {
    case ThemeE::PARKLAND: k = { K::SQUIRREL, K::SPARROW, K::DUCK, K::HERON, K::RABBIT, K::HEDGEHOG, K::MOLE, K::DEER, K::BUTTERFLY }; break;
    case ThemeE::LAKES: k = { K::SQUIRREL, K::SPARROW, K::DUCK, K::SWAN, K::FROG, K::FISH, K::DRAGONFLY, K::HERON, K::BUTTERFLY }; break;
    case ThemeE::LINKS: k = { K::GULL, K::FOX, K::RABBIT, K::DUCK, K::FISH }; break;
    case ThemeE::AUTUMN: k = { K::SQUIRREL, K::SPARROW, K::HEDGEHOG, K::RABBIT, K::DEER, K::MOLE, K::BUTTERFLY, K::DUCK }; break;
    case ThemeE::ALPINE: k = { K::MARMOT, K::SHEEP, K::RABBIT, K::SPARROW, K::MOLE, K::BUTTERFLY, K::DUCK, K::HERON }; break;
    case ThemeE::ORCHARD: k = { K::BEE, K::CAT, K::HEDGEHOG, K::SPARROW, K::SQUIRREL, K::BUTTERFLY, K::DUCK, K::FROG, K::DRAGONFLY }; break;
    case ThemeE::HEATH: k = { K::SHEEP, K::RABBIT, K::FOX, K::SPARROW, K::BEE, K::HERON, K::BUTTERFLY }; break;
    case ThemeE::VINEYARD: k = { K::SPARROW, K::SQUIRREL, K::DUCK, K::SWAN, K::HERON, K::CAT, K::DEER, K::HEDGEHOG, K::BUTTERFLY }; break;
    }
    std::vector<int> out;
    for ( K x : k ) out.push_back( static_cast<int>( x ) );
    return out;
}

int themeCrittersFound( ThemeE theme )
{
    int n = 0;
    for ( int k : themeCritters( theme ) ) n += albumFound( keyOf( static_cast<CritterKindE>( k ) ) ) ? 1 : 0;
    return n;
}

bool albumRewardEarned( int r )
{
    if ( r == REWARD_GOLDEN_TRAIL ) return albumAllFound( "critters" );
    if ( r == REWARD_STICKER_FRAME )
    {
        // Once earned it stays, though the book may grow new pages; the seasonal ones are never needed for it.
        const SettingsS *s = achievementsSettings();
        if ( s && s->m_stats.count( "reward:12" ) && s->m_stats.at( "reward:12" ) > 0.5f ) return true;
        return stickerBookPages( false ) > 0 && stickerBookPages( true ) == stickerBookPages( false );
    }
    if ( r > REWARD_GOLDEN_TRAIL && r < REWARD_COUNT )
        for ( int p = 0; p < stickerPageCount(); ++p )
            if ( stickerPage( p ).m_reward == r ) return stickerPageComplete( p );
    if ( r < 0 || r >= REWARD_GOLDEN_TRAIL ) return false;
    const ThemeE theme = static_cast<ThemeE>( r );
    return themeCrittersFound( theme ) == static_cast<int>( themeCritters( theme ).size() );
}

bool albumRewardOpen( int r )
{
    const SettingsS *s = achievementsSettings();
    return albumRewardEarned( r ) || !s || unlockAll( *s );
}

void albumRewardsCheck()
{
    SettingsS *s = achievementsSettings();
    if ( !s ) return;
    for ( int r = 0; r < REWARD_COUNT; ++r )
    {
        // The stats keep their numbers from before the heath and the vineyard: the golden trail stays "reward:6"; the
        // sticker book's rewards are their own values (9 ..).
        const int key = r == REWARD_GOLDEN_TRAIL ? 6 : r > REWARD_GOLDEN_TRAIL ? r : r >= 6 ? r + 1 : r;
        float    &told = s->m_stats["reward:" + std::to_string( key )];
        if ( told > 0.0f || !albumRewardEarned( r ) ) continue;
        told = 1.0f;
        const AlbumRewardS &w = albumReward( r );
        toastShow( L( w.m_nameDe, w.m_nameEn ), L( "Album-Belohnung freigeschaltet!", "Album reward unlocked!" ), { 214, 168, 60, 255 } );
        if ( r == REWARD_GOLDEN_TRAIL ) s->m_goldenTrail = true;   // switched on the moment it is earned
        achievementUnlock( "album_reward" );
    }
}

bool goldenTrailOn()
{
    const SettingsS *s = achievementsSettings();
    return s && s->m_goldenTrail && albumRewardOpen( REWARD_GOLDEN_TRAIL );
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
