/**
 * @file Achievements.cpp
 * @brief The achievements' list, their unlocking and the toasts.
 * @author Rene Weller
 */
#include "Achievements.h"

#include "Album.h"
#include "GameHud.h"
#include "HudStyle.h"
#include "Lang.h"
#include "Showcase.h"
#include "Steam.h"
#include "Stickers.h"

#include <algorithm>
#include <deque>

namespace evergreen
{

namespace
{

const AchievementS g_list[] = {
    { "first_round", "Erste Runde", "First Round", "Eine Runde zu Ende spielen.", "Finish a round." },
    { "first_birdie", "Erster Birdie", "First Birdie", "Ein Loch einen Schlag unter Par spielen.", "Play a hole one under par." },
    { "first_eagle", "Adlerauge", "Eagle Eye", "Ein Loch zwei Schläge unter Par spielen.", "Play a hole two under par." },
    { "hole_in_one", "Ass!", "Hole in One!", "Mit dem Abschlag einlochen.", "Hole out from the tee." },
    { "chip_in", "Eingechippt", "Chip-in", "Vom Vorgrün oder Rough direkt einlochen.", "Hole out from off the green." },
    { "dry_round", "Trockene Füße", "Dry Feet", "Eine Runde ohne einen Wasserball beenden.", "Finish a round without a splash." },
    { "under_par", "Unter Par", "Under Par", "Eine Runde unter Par beenden.", "Finish a round under par." },
    { "full_round", "Die ganze Runde", "The Full Round", "Alle 18 Löcher eines Platzes spielen.", "Play all 18 holes of a course." },
    { "long_drive", "Weitschuss", "Long Drive", "Einen Abschlag über 250 m schlagen.", "Hit a tee shot over 250 m." },
    { "long_putt", "Langer Atem", "Long Putt", "Einen Putt aus über 10 m einlochen.", "Hole a putt from over 10 m." },
    { "fairway_fan", "Fairway-Fan", "Fairway Fan", "25 Fairways treffen.", "Hit 25 fairways." },
    { "green_gardener", "Grün-Gärtner", "Green Gardener", "25 Grüns mit Par minus 2 Schlägen erreichen.",
      "Reach 25 greens in regulation." },
    { "all_animals", "Alle Tiere gefunden", "All Animals Found", "Jedes Tier im Album entdecken.", "Find every animal in the album." },
    { "album_reward", "Tierisch belohnt", "Rewarded by the Animals", "Alle Tiere eines Platzes entdecken und seine Album-Belohnung bekommen.",
      "Find every animal of a course and earn its album reward." },
    { "own_golfer", "Ganz nach meinem Geschmack", "Just My Style", "Eine eigene Figur gestalten und speichern.", "Design and save a golfer of your own." },
    { "explorer", "Entdecker", "Explorer", "10 Einträge im Album finden.", "Find 10 album entries." },
    { "course_tour", "Platzkenner", "Course Connoisseur", "Auf jedem Platz eine Runde spielen.", "Play a round on every course." },
    { "together", "Gemeinsam unterwegs", "Playing Together", "Eine Runde mit mehreren Spielern beenden.",
      "Finish a round with several players." },
    { "foursome", "Ein Vierer", "A Foursome", "Zu viert eine Runde spielen.", "Play a round with four players." },
    { "second_chance", "Zweite Chance", "Second Chance", "Einen Schlag zurücknehmen.", "Take a shot back." },
    { "gimme", "Geschenkt!", "Gimme!", "Einen Putt geschenkt bekommen.", "Be given a short putt." },
    { "pick_up", "Auch das gehört dazu", "It Happens", "Ein Loch aufnehmen – ganz ohne Schande.", "Pick up a hole – no shame in it." },
    { "perfect_touch", "Fingerspitzengefühl", "Fine Touch", "25 perfekte Schläge.", "Hit 25 perfect shots." },
    { "tough_nut", "Harte Nuss", "Tough Nut", "Eine Runde auf „schwer“ beenden.", "Finish a round on hard." },
    { "good_listener", "Gut zugehört", "Good Listener", "Die kurze Anleitung durchlesen.", "Read the short how-to." },
    { "evening_round", "Abendrunde", "Evening Round", "Eine Runde in der Abendsonne beenden.", "Finish a round in the evening sun." },
    { "record_hunter", "Rekordjäger", "Record Hunter", "5 persönliche Bestleistungen aufstellen.", "Set 5 personal bests." },
    { "tour_event", "Auf Tour", "On Tour", "Ein Turnier der Evergreen Tour beenden.", "Finish an event of the Evergreen Tour." },
    { "tour_win", "Pokal im Schrank", "Trophy Cabinet", "Ein Turnier gewinnen.", "Win a tournament." },
    { "match_win", "Kopf an Kopf", "Head to Head", "Ein Lochspiel gewinnen.", "Win a match." },
    { "tour_champion", "Evergreen-Champion", "Evergreen Champion", "Eine Saison der Evergreen Tour als Erster beenden.",
      "Finish a season of the Evergreen Tour on top." },
    { "practice", "Übung macht Spaß", "Practice Is Fun", "Eine Trainingseinheit beenden.", "Finish a practice session." },
    { "putting_streak", "Heißer Putter", "Hot Putter", "Auf dem Putting-Grün fünf Putts nacheinander lochen.",
      "Hole five putts in a row on the putting green." },
    { "daily_done", "Tagwerk", "Day's Work", "Eine Tagesrunde spielen.", "Play a daily round." } };

/** @brief A toast. */
struct ToastS
{
    std::string m_title, m_sub;
    Color       m_color;
    float       m_age = 0.0f;
    bool        m_first = false;   ///< goes before the others and is never dropped
};

SettingsS         *g_settings = nullptr;   ///< see achievementsBind()
std::deque<ToastS> g_toasts;               ///< the toasts, the first one shows

constexpr float ToastTime = 3.6f;   ///< how long one stays

}   // namespace

int achievementCount()
{
    return static_cast<int>( sizeof( g_list ) / sizeof( g_list[0] ) );
}

const AchievementS &achievement( int i )
{
    return g_list[std::clamp( i, 0, achievementCount() - 1 )];
}

void achievementsBind( SettingsS *settings )
{
    g_settings = settings;
}

SettingsS *achievementsSettings()
{
    return g_settings;
}

bool achievementDone( const std::string &id )
{
    return g_settings && g_settings->m_achieved.count( id ) > 0;
}

int achievementsUnlocked()
{
    int n = 0;
    for ( int i = 0; i < achievementCount(); ++i )
        if ( achievementDone( g_list[i].m_id ) ) ++n;
    return n;
}

bool achievementUnlock( const std::string &id )
{
    if ( !g_settings || g_settings->m_achieved.count( id ) ) return false;
    for ( const AchievementS &a : g_list )
        if ( id == a.m_id )
        {
            g_settings->m_achieved.insert( id );
            steamUnlock( a.m_id );
            toastShow( L( a.m_nameDe, a.m_nameEn ), L( "Neuer Erfolg!", "New achievement!" ), { 246, 186, 72, 255 } );
            stickerFromAchievement( id );   // its moment's sticker (Stickers.h)
            return true;
        }
    return false;
}

void achievementsCheck()
{
    if ( !g_settings ) return;
    const SettingsS &s = *g_settings;
    auto             stat = [&]( const char *k ) { auto it = s.m_stats.find( k ); return it == s.m_stats.end() ? 0.0f : it->second; };
    if ( stat( "fairways" ) >= 25.0f ) achievementUnlock( "fairway_fan" );
    if ( stat( "gir" ) >= 25.0f ) achievementUnlock( "green_gardener" );
    if ( stat( "perfects" ) >= 25.0f ) achievementUnlock( "perfect_touch" );
    if ( stat( "records_set" ) >= 5.0f ) achievementUnlock( "record_hunter" );
    if ( static_cast<int>( s.m_discovered.size() ) >= 10 ) achievementUnlock( "explorer" );
    if ( albumAllFound( "critters" ) ) achievementUnlock( "all_animals" );
    bool all = courseCount() > 0;
    for ( int i = 0; i < courseCount(); ++i )
        if ( stat( ( "played:" + course( i ).m_id ).c_str() ) < 1.0f ) all = false;
    if ( all ) achievementUnlock( "course_tour" );
    stickersCheck();   // the moments the counters earn (Stickers.h)
}

void toastShow( const std::string &title, const std::string &sub, Color color, bool first )
{
    auto at = g_toasts.end();
    if ( first )
    {
        // Before the ones that wait; one that is showing comes again after it.
        at = std::find_if( g_toasts.begin(), g_toasts.end(), []( const ToastS &t ) { return !t.m_first; } );
        if ( at != g_toasts.end() ) at->m_age = 0.0f;
    }
    g_toasts.insert( at, { title, sub, color, 0.0f, first } );
    if ( g_toasts.size() <= 6 ) return;
    // Full: the oldest of the others goes.
    const auto drop = std::find_if( g_toasts.begin(), g_toasts.end(), []( const ToastS &t ) { return !t.m_first; } );
    g_toasts.erase( drop != g_toasts.end() ? drop : g_toasts.begin() );
}

void toastsUpdate( float dt )
{
    if ( g_toasts.empty() || hudQuiet() ) return;   // a replay, a banner, slow motion: the toast waits (Showcase.h)
    g_toasts.front().m_age += dt;
    if ( g_toasts.front().m_age > ToastTime ) g_toasts.pop_front();
}

int toastsPending()
{
    return static_cast<int>( g_toasts.size() );
}

namespace
{

/** @brief The slim display's toast in a round: in the column under the hole's line (Game leaves toastsDraw() out then). */
void slimToast( const HudContextS &h )
{
    if ( h.m_slim && !hudQuiet() && !h.m_photo && !h.m_between ) toastsSlim( h );
}

const HudRegistrarS g_slimToast( "toasts", 86, &slimToast );   ///< registers it, under the discoveries

}   // namespace

void toastsSlim( const HudContextS &h )
{
    if ( g_toasts.empty() ) return;
    const ToastS &t = g_toasts.front();
    const float   a = std::max( 0.0f, std::min( std::min( 1.0f, t.m_age / 0.3f ), std::min( 1.0f, ( ToastTime - t.m_age ) / 0.4f ) ) );
    std::vector<hud::SlipRowS> rows = { { t.m_title, hud::Cream, 21.0f } };
    if ( !t.m_sub.empty() )
        for ( const hud::SlipRowS &row : hud::slipRows( *h.m_ui, t.m_sub, 18.0f, hud::px( 330 ), hud::Mist ) ) rows.push_back( row );
    const Rectangle r = hud::slip( h, rows, 34.0f, a );
    const Vector2   c = { r.x + hud::px( 28 ), r.y + std::min( r.height * 0.5f, hud::px( 28 ) ) };
    DrawCircleV( c, hud::px( 13 ), hud::faded( t.m_color, a ) );
    h.m_ui->text( "*", c.x, c.y - hud::px( 11 ), hud::px( 26 ), hud::faded( WHITE, a ), AlignE::CENTER, false );
}

void toastsDraw( const Ui &ui, bool bottom, const Rectangle *card )
{
    if ( g_toasts.empty() || hudQuiet() ) return;
    const ToastS &t = g_toasts.front();
    const float   W = Ui::viewW(), s = Ui::scale();
    const float   in = std::min( 1.0f, t.m_age / 0.3f ), out = std::min( 1.0f, ( ToastTime - t.m_age ) / 0.4f );
    const float   a = std::max( 0.0f, std::min( in, out ) );
    const float   w = std::max( 360.0f * s, std::max( ui.width( t.m_title, 28 * s ), ui.width( t.m_sub, 20 * s ) ) + 90 * s ), h = 74 * s;
    const float   H = Ui::viewH();
    // A menu: at the lower left, under the wide panels, over the hints and beside the button in the middle. (The main
    // menu's list stands on the right.)
    float         x = bottom ? 14 * s : W * 0.5f - w * 0.5f, y = bottom ? H - h - ( 38.0f - 30.0f * ( 1.0f - in ) ) * s : ( 126.0f - 30.0f * ( 1.0f - in ) ) * s;
    if ( card )
    {
        const bool above = card->y > h + 14 * s;
        y = above ? card->y - h - 8 * s : std::max( card->y + 6 * s, 6 * s );
        if ( !above ) x = W - w - 8 * s;
        y -= 14.0f * ( 1.0f - in ) * s;
    }
    ui.panel( { x, y, w, h }, { 252, 247, 236, static_cast<unsigned char>( 240 * a ) } );
    DrawCircleV( { x + 34 * s, y + h * 0.5f }, 14 * s, { t.m_color.r, t.m_color.g, t.m_color.b, static_cast<unsigned char>( 255 * a ) } );
    ui.text( "*", x + 34 * s, y + h * 0.5f - 12 * s, 28 * s, { 255, 255, 255, static_cast<unsigned char>( 255 * a ) }, AlignE::CENTER, false );
    ui.text( t.m_title, x + 64 * s, y + 8 * s, 28 * s, { 52, 46, 40, static_cast<unsigned char>( 255 * a ) }, AlignE::LEFT, false );
    if ( !t.m_sub.empty() )
        ui.text( t.m_sub, x + 64 * s, y + 42 * s, 20 * s, { 120, 108, 96, static_cast<unsigned char>( 255 * a ) }, AlignE::LEFT, false );
}

}   // namespace evergreen
