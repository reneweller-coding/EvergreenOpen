/**
 * @file Stickers.cpp
 * @brief The sticker book's pages, the moments and their finding, the stuck marks.
 * @author Rene Weller
 */
#include "Stickers.h"

#include "Achievements.h"
#include "Album.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Critters.h"
#include "Fishing.h"
#include "Lang.h"
#include "StoryStickers.h"

#include <algorithm>

namespace evergreen
{

namespace
{

/** @brief A moment: its sticker, where it is kept, what finds it. */
struct MomentS
{
    const char  *m_id;            ///< without "moment:"
    int          m_page;          ///< 0 lovely shots, 1 special rounds, 2 days out, 3 photo tasks, 4 Christmas, 5 feasts, TeamPage, MasterPage
    StickerIconE m_icon;          ///< its art
    const char  *m_achievement;   ///< the achievement that finds it ("" none: stickerMoment())
    const char  *m_nameDe, *m_nameEn, *m_howDe, *m_howEn;
    int          m_kind = -1;     ///< CRITTER art: the animal; MASTER: the course
};

constexpr int TeamPage = 6;     ///< the place of "page:team" in MomentPages
constexpr int MasterPage = 8;   ///< ... and of "page:master"

const MomentS Moments[] = {
    { "first_birdie", 0, StickerIconE::BIRDIE, "first_birdie", "Erstes Birdie", "First birdie", "Ein Loch einen Schlag unter Par.", "A hole one under par." },
    { "eagle", 0, StickerIconE::EAGLE, "first_eagle", "Adler", "Eagle", "Ein Loch zwei Schläge unter Par.", "A hole two under par." },
    { "ace", 0, StickerIconE::ACE, "hole_in_one", "Ass", "Ace", "Mit dem Abschlag eingelocht.", "Holed from the tee." },
    { "chip_in", 0, StickerIconE::CHIP_IN, "chip_in", "Eingechippt", "Chip-in", "Von außerhalb des Grüns direkt ins Loch.", "Straight in from off the green." },
    { "long_drive", 0, StickerIconE::LONG_DRIVE, "long_drive", "Weitschuss", "Long drive", "Ein Abschlag über 250 m.", "A tee shot over 250 m." },
    { "long_putt", 0, StickerIconE::LONG_PUTT, "long_putt", "Langer Putt", "Long putt", "Ein Putt aus über 10 m versenkt.", "A putt holed from over 10 m." },
    { "perfect", 0, StickerIconE::PERFECT, "perfect_touch", "Fingerspitzengefühl", "Fine touch", "25 perfekte Schläge.", "25 perfect shots." },
    { "putts_100", 0, StickerIconE::PUTTS_100, "", "100 Putts versenkt", "100 putts holed", "Hundert Löcher mit dem Putter beendet.", "A hundred holes finished with the putter." },
    { "rainbow", 1, StickerIconE::RAINBOW, "", "Regenbogen", "Rainbow", "Nach dem Schauer einen Regenbogen gesehen.", "Saw a rainbow after the shower." },
    { "snow_round", 1, StickerIconE::SNOW, "", "Schneerunde", "Snow round", "Eine Runde im Winter zu Ende gespielt.", "Finished a round in winter." },
    { "starry_evening", 1, StickerIconE::STARS, "", "Unter den Sternen", "Under the stars", "Eine Abendrunde gespielt, bis die Sterne kamen.", "Played an evening round until the stars came out." },
    { "dry_round", 1, StickerIconE::DRY, "dry_round", "Trockene Füße", "Dry feet", "Eine Runde ohne Wasserball.", "A round without a splash." },
    { "under_par", 1, StickerIconE::UNDER_PAR, "under_par", "Unter Par", "Under par", "Eine Runde unter Par beendet.", "Finished a round under par." },
    { "foursome", 1, StickerIconE::FOURSOME, "foursome", "Zu viert", "Foursome", "Eine Runde zu viert gespielt.", "Played a round as four." },
    { "full_round", 1, StickerIconE::FULL_18, "full_round", "Alle 18", "All 18", "Alle 18 Löcher eines Platzes gespielt.", "Played all 18 holes of a course." },
    { "trophy", 1, StickerIconE::CUP, "tour_win", "Pokal", "Trophy", "Ein Turnier gewonnen.", "Won a tournament." },
    { "daily", 2, StickerIconE::DAILY, "daily_done", "Tagwerk", "Day's work", "Eine Tagesrunde gespielt.", "Played a daily round." },
    { "practice", 2, StickerIconE::PRACTICE, "practice", "Übungseimer", "Practice bucket", "Eine Trainingseinheit beendet.", "Finished a practice session." },
    { "streak", 2, StickerIconE::STREAK, "putting_streak", "Heißer Putter", "Hot putter", "Fünf Putts nacheinander auf dem Putting-Grün.", "Five putts in a row on the putting green." },
    { "own_golfer", 2, StickerIconE::OWN_GOLFER, "own_golfer", "Eigene Figur", "Own golfer", "Eine eigene Figur gestaltet.", "Designed a golfer of your own." },
    { "gimme", 2, StickerIconE::GIMME, "gimme", "Geschenkt", "Gimme", "Einen Putt geschenkt bekommen.", "Was given a short putt." },
    { "second_chance", 2, StickerIconE::SECOND_CHANCE, "second_chance", "Zweite Chance", "Second chance", "Einen Schlag zurückgenommen.", "Took a shot back." },
    { "course_tour", 2, StickerIconE::COURSE_TOUR, "course_tour", "Platzkenner", "Course connoisseur", "Auf jedem Platz eine Runde gespielt.", "Played a round on every course." },
    { "champion", 2, StickerIconE::CHAMPION, "tour_champion", "Champion", "Champion", "Eine Saison der Evergreen Tour gewonnen.", "Won a season of the Evergreen Tour." },
    { "photo_badger", 3, StickerIconE::CRITTER, "", "Dachsfoto", "Badger photo", "Den Dachs fotografiert.", "Photographed the badger.", static_cast<int>( CritterKindE::BADGER ) },
    { "photo_squirrel", 3, StickerIconE::CRITTER, "", "Nussknacker", "Nutcracker", "Ein Eichhörnchen fotografiert.", "Photographed a squirrel.", static_cast<int>( CritterKindE::SQUIRREL ) },
    { "photo_duck", 3, StickerIconE::CRITTER, "", "Entenfoto", "Duck photo", "Eine Ente fotografiert.", "Photographed a duck.", static_cast<int>( CritterKindE::DUCK ) },
    { "photo_companion", 3, StickerIconE::CRITTER, "", "Bester Freund", "Best friend", "Den Begleiter fotografiert.", "Photographed your companion.", static_cast<int>( CritterKindE::DACHSHUND ) },
    { "photo_pose", 3, StickerIconE::PHOTO_POSE, "", "Jubelfoto", "Cheer", "Ein Foto mit Jubelpose.", "A photo with a cheer." },
    { "photo_snow", 3, StickerIconE::SNOW, "", "Wintergruß", "Winter greetings", "Ein Foto im Schnee.", "A photo in the snow." },
    { "photo_autumn", 3, StickerIconE::PHOTO_LEAF, "", "Buntes Laub", "Autumn colours", "Ein Foto im Herbst.", "A photo in autumn." },
    { "photo_evening", 3, StickerIconE::PHOTO_SUNSET, "", "Abendrot", "Evening glow", "Ein Foto am Abend.", "A photo in the evening." },
    { "photo_lantern", 3, StickerIconE::PHOTO_LANTERN, "", "Lichtblick", "A little light", "Eine Laterne im Dunkeln.", "A lantern in the dark." },
    { "photo_bridge", 3, StickerIconE::PHOTO_BRIDGE, "", "Brückenblick", "Bridge view", "Ein Foto mit Brücke.", "A photo with a bridge." },
    { "photo_bench", 3, StickerIconE::PHOTO_BENCH, "", "Ruheplatz", "Resting place", "Ein Foto mit Bank.", "A photo with a bench." },
    { "photo_flag", 3, StickerIconE::PHOTO_FLAG, "", "Fahnenfoto", "Flag photo", "Die Fahne ganz nah.", "The flag up close." },
    { "xmas_round", 4, StickerIconE::XMAS_GIFT, "", "Weihnachtsrunde", "Christmas round", "Zur Weihnachtszeit eine Runde beendet.", "Finished a round at Christmas time." },
    { "xmas_snowman", 4, StickerIconE::XMAS_SNOWMAN, "", "Schneemann am Tee", "Snowman at the tee", "Ein geschmücktes Loch im Schnee gespielt.", "Played a decorated hole in the snow." },
    { "xmas_lights", 4, StickerIconE::XMAS_LIGHTS, "", "Lichterglanz", "Fairy lights", "Zur Weihnachtszeit ein Loch in der Dämmerung gespielt.", "Played a hole at dusk at Christmas time." },
    { "xmas_birdie", 4, StickerIconE::XMAS_TREE, "", "Birdie am Christbaum", "Christmas birdie", "Zur Weihnachtszeit ein Loch unter Par gespielt.", "Played a hole under par at Christmas time." },
    { "xmas_candy", 4, StickerIconE::XMAS_CANDY, "", "Süßer Schlag", "Sweet stroke", "Zur Weihnachtszeit mit dem Ball „Zuckerstange“ gespielt.", "Played the \"Candy cane\" ball at Christmas time." },
    { "xmas_cap", 4, StickerIconE::XMAS_CAP, "", "Zipfelmütze", "Pointed cap", "Den Begleiter in seiner Zipfelmütze gestreichelt.", "Petted the companion in its pointed cap." },
    { "feast_fireworks", 5, StickerIconE::FEAST_FIREWORK, "", "Prosit Neujahr", "Happy New Year", "An Silvester das Feuerwerk nach dem letzten Loch gesehen.", "Watched the fireworks after the last hole on New Year's Eve." },
    { "feast_pig", 5, StickerIconE::FEAST_PIG, "", "Schwein gehabt", "Lucky pig", "An Silvester ein Loch unter Par gespielt.", "Played a hole under par on New Year's Eve." },
    { "feast_egg", 5, StickerIconE::FEAST_EGG, "", "Erstes Osterei", "First Easter egg", "Zu Ostern ein bemaltes Ei gefunden.", "Found a painted egg at Easter." },
    { "feast_hare", 5, StickerIconE::FEAST_HARE, "", "Dem Hasen auf der Spur", "On the hare's trail", "Alle Eier eines Lochs gefunden – zu Fuß geht es am besten.", "Found every egg of a hole – it is easiest on foot." },
    { "feast_basket", 5, StickerIconE::FEAST_BASKET, "", "Volles Körbchen", "Full basket", "Dreißig Ostereier gesammelt.", "Collected thirty Easter eggs." },
    { "feast_lantern", 5, StickerIconE::FEAST_LANTERN, "", "Laternenlicht", "Lantern light", "Zum Laternenfest ein Loch in der Dämmerung gespielt.", "Played a hole at dusk at the lantern festival." },
    { "feast_walk", 5, StickerIconE::FEAST_WALK, "", "Ich geh mit meiner Laterne", "Walking with my lantern", "Den Begleiter mit seiner Laterne gestreichelt.", "Petted the companion with its lantern." },
    { "feast_birthday", 5, StickerIconE::FEAST_CAKE, "", "Geburtstagsrunde", "Birthday round", "Am Geburtstag ein Loch gespielt.", "Played a hole on the birthday." },
    { "team_five", TeamPage, StickerIconE::TEAM_FIVE, "", "Schlag ein!", "High five!", "Mit dem Partner abgeklatscht.", "Clapped hands with your partner." },
    { "team_alternate", TeamPage, StickerIconE::TEAM_ALTERNATE, "", "Ein Ball für zwei", "One ball for two", "Eine Runde „Abwechselnd“ beendet.", "Finished a round of alternate shot." },
    { "team_best", TeamPage, StickerIconE::TEAM_BEST, "", "Der beste zählt", "The best one counts", "Eine Runde „Bester Ball“ beendet.", "Finished a best ball round." },
    { "team_birdie", TeamPage, StickerIconE::TEAM_BIRDIE, "", "Birdie zu zweit", "A shared birdie", "Als Team ein Loch unter Par gespielt.", "Played a hole under par as a team." },
    { "team_both", TeamPage, StickerIconE::TEAM_BOTH, "", "Hand in Hand", "Hand in hand", "Auf einem Loch zählte von jedem ein Ball.", "On one hole everyone had a ball that counted." },
    { "team_rescue", TeamPage, StickerIconE::TEAM_RESCUE, "", "Gerettet!", "Rescued!", "Ein Ball ging verloren, der des Partners lag gut.", "One ball was lost, the partner's lay well." },
    { "master_lindenhain", MasterPage, StickerIconE::MASTER, "", "Tempelteich", "Temple Pond", "Lindenhain, Loch 11: über den Teich.", "Lindenhain, hole 11: over the pond.", 0 },
    { "master_silbersee", MasterPage, StickerIconE::MASTER, "", "Silberkap", "Silver Cape", "Silbersee, Loch 10: den See abgekürzt.", "Silbersee, hole 10: cut across the lake.", 1 },
    { "master_duenenkamm", MasterPage, StickerIconE::MASTER, "", "Kuttertal", "Cutter Valley", "Dünenkamm, Loch 4: durch das Tal am Strand.", "Dünenkamm, hole 4: through the valley by the beach.", 2 },
    { "master_goldbuche", MasterPage, StickerIconE::MASTER, "", "Burgblick", "Castle View", "Goldbuche, Loch 10: über die goldenen Wipfel.", "Goldbuche, hole 10: over the golden treetops.", 3 },
    { "master_almwiese", MasterPage, StickerIconE::MASTER, "", "Kapellenbach", "Chapel Brook", "Almwiese, Loch 8: über den Bach gleich aufs Grün.", "Almwiese, hole 8: over the brook straight to the green.", 4 },
    { "master_kirschgarten", MasterPage, StickerIconE::MASTER, "", "Schwanenhals", "Swan's Neck", "Kirschgarten, Loch 16: über den Schwanenteich.", "Kirschgarten, hole 16: across the swan pond.", 5 },
    { "master_heidekamp", MasterPage, StickerIconE::MASTER, "", "Mühlengabel", "Windmill Fork", "Heidekamp, Loch 13: links über das Moorwasser.", "Heidekamp, hole 13: left over the moor water.", 6 },
    { "master_rebenhang", MasterPage, StickerIconE::MASTER, "", "Drei Terrassen", "Three Terraces", "Rebenhang, Loch 9: hinauf auf die mittlere Terrasse.", "Rebenhang, hole 9: up to the middle terrace.", 7 },
};
constexpr int MomentCount = static_cast<int>( sizeof( Moments ) / sizeof( Moments[0] ) );

/** @brief The moment pages. */
const struct
{
    const char *m_id, *m_nameDe, *m_nameEn;
    int         m_reward;
    Color       m_paper;
    bool        m_extra = false;   ///< seasonal, or added later: not needed for the whole book
} MomentPages[] = { { "page:shots", "Schöne Schläge", "Lovely shots", REWARD_GOLD_FRAME, { 248, 240, 222, 255 } },
                    { "page:rounds", "Besondere Runden", "Special rounds", REWARD_BUNTING, { 238, 244, 236, 255 } },
                    { "page:days", "Schöne Tage", "Lovely days", REWARD_WEATHERVANE, { 246, 238, 242, 255 } },
                    { "page:photos", "Fotoaufgaben", "Photo tasks", -1, { 236, 240, 248, 255 } },
                    { "page:xmas", "Weihnachten", "Christmas", REWARD_SNOW_GLOBE, { 240, 246, 250, 255 }, true },
                    { "page:feasts", "Feste", "Feasts", REWARD_FEAST_BASKET, { 250, 244, 232, 255 }, true },
                    { "page:team", "Gemeinsam", "Together", REWARD_TEAM_PENNANT, { 246, 240, 228, 255 }, true },
                    { "page:fish", "Am Wasser", "By the water", REWARD_ANGLER_HAT, { 230, 242, 244, 255 }, true },
                    { "page:master", "Meisterlöcher", "Master holes", REWARD_MASTER_PLATE, { 250, 244, 222, 255 }, true },
                    { "page:tour", "Auf der Tour", "On the tour", REWARD_TOUR_SCARF, { 234, 244, 232, 255 }, true } };
constexpr int MomentPageCount = static_cast<int>( sizeof( MomentPages ) / sizeof( MomentPages[0] ) );

/** @return a landscape's page tint */
Color paperOf( ThemeE t )
{
    switch ( t )
    {
    case ThemeE::PARKLAND: return { 242, 246, 230, 255 };
    case ThemeE::LAKES: return { 232, 242, 246, 255 };
    case ThemeE::LINKS: return { 246, 242, 226, 255 };
    case ThemeE::AUTUMN: return { 250, 238, 222, 255 };
    case ThemeE::ALPINE: return { 238, 244, 240, 255 };
    case ThemeE::ORCHARD: return { 250, 238, 240, 255 };
    case ThemeE::HEATH: return { 244, 236, 246, 255 };
    case ThemeE::VINEYARD: return { 244, 240, 228, 255 };
    }
    return { 250, 244, 228, 255 };
}

/** @return the book's pages (made once, after the courses' registry) */
const std::vector<StickerPageS> &pages()
{
    static std::vector<StickerPageS> book;
    static int                       madeFor = -1;
    if ( madeFor == courseCount() ) return book;
    madeFor = courseCount();
    book.clear();
    for ( int c = 0; c < courseCount(); ++c )
    {
        const CourseSpecS &cs = course( c );
        StickerPageS       p;
        p.m_id = "page:" + cs.m_id;
        p.m_nameDe = cs.m_nameDe;
        p.m_nameEn = cs.m_nameEn;
        p.m_kind = StickerPageKindE::COURSE;
        p.m_course = c;
        const ThemeE theme = cs.m_look.m_theme;
        p.m_reward = static_cast<int>( theme ) < REWARD_GOLDEN_TRAIL ? static_cast<int>( theme ) : -1;
        p.m_paper = paperOf( theme );
        for ( int k : themeCritters( theme ) )
        {
            const CritterAlbumEntryS e = critterAlbumEntry( k );
            StickerS                 s;
            s.m_id = "critter:" + e.m_id;
            s.m_nameDe = e.m_nameDe, s.m_nameEn = e.m_nameEn;
            s.m_howDe = e.m_descDe, s.m_howEn = e.m_descEn;
            s.m_icon = StickerIconE::CRITTER;
            s.m_kind = k;
            p.m_stickers.push_back( s );
        }
        book.push_back( p );
    }
    for ( int mp = 0; mp < MomentPageCount; ++mp )
    {
        StickerPageS p;
        p.m_id = MomentPages[mp].m_id;
        p.m_nameDe = MomentPages[mp].m_nameDe;
        p.m_nameEn = MomentPages[mp].m_nameEn;
        p.m_kind = StickerPageKindE::MOMENTS;
        p.m_reward = MomentPages[mp].m_reward;
        p.m_paper = MomentPages[mp].m_paper;
        p.m_extra = MomentPages[mp].m_extra;
        for ( const MomentS &m : Moments )
        {
            if ( m.m_page != mp ) continue;
            StickerS s;
            s.m_id = std::string( "moment:" ) + m.m_id;
            s.m_nameDe = m.m_nameDe, s.m_nameEn = m.m_nameEn;
            s.m_howDe = m.m_howDe, s.m_howEn = m.m_howEn;
            s.m_icon = m.m_icon;
            s.m_kind = m.m_kind;
            p.m_stickers.push_back( s );
        }
        if ( p.m_id == "page:fish" ) fishStickers( p.m_stickers );   // Fishing.cpp
        if ( p.m_id == "page:tour" ) tourStickers( p.m_stickers );   // StoryStickers.cpp
        book.push_back( p );
    }
    return book;
}

/** @return the moments as album entries (source "moments": found ones are kept like the animals) */
int momentEntries()
{
    return MomentCount;
}

/**
 * @param[in] i  a moment
 * @return its album entry
 */
AlbumEntryS momentEntry( int i )
{
    const MomentS &m = Moments[std::clamp( i, 0, MomentCount - 1 )];
    return { std::string( "moment:" ) + m.m_id, "Momente", "Moments", m.m_nameDe, m.m_nameEn, m.m_howDe, m.m_howEn };
}

const AlbumRegistrarS g_moments( "moments", &momentEntries, &momentEntry );   ///< the moments' stickers in the album

/** @return a counter of the bound settings */
float statOf( const std::string &key )
{
    const SettingsS *s = achievementsSettings();
    if ( !s ) return 0.0f;
    const auto it = s->m_stats.find( key );
    return it == s->m_stats.end() ? 0.0f : it->second;
}

}   // namespace

int stickerPageCount()
{
    return static_cast<int>( pages().size() );
}

std::string stickerRewardPage( int reward )
{
    for ( const StickerPageS &p : pages() )
        if ( reward >= 0 && p.m_reward == reward && p.m_kind != StickerPageKindE::COURSE ) return L( p.m_nameDe.c_str(), p.m_nameEn.c_str() );
    return "";
}

const StickerPageS &stickerPage( int page )
{
    const auto &b = pages();
    static const StickerPageS none;
    return b.empty() ? none : b[std::clamp( page, 0, static_cast<int>( b.size() ) - 1 )];
}

int stickerPageIndex( const std::string &id )
{
    const auto &b = pages();
    for ( size_t i = 0; i < b.size(); ++i )
        if ( b[i].m_id == id ) return static_cast<int>( i );
    return -1;
}

int stickerPageFound( int page )
{
    if ( page < 0 || page >= stickerPageCount() ) return 0;
    int n = 0;
    for ( const StickerS &s : stickerPage( page ).m_stickers ) n += stickerFound( s.m_id ) ? 1 : 0;
    return n;
}

bool stickerPageComplete( int page )
{
    if ( page < 0 || page >= stickerPageCount() ) return false;
    const StickerPageS &p = stickerPage( page );
    return !p.m_stickers.empty() && stickerPageFound( page ) == static_cast<int>( p.m_stickers.size() );
}

bool stickerPageComplete( const std::string &pageId )
{
    return stickerPageComplete( stickerPageIndex( pageId ) );
}

int stickerPagesComplete()
{
    int n = 0;
    for ( int p = 0; p < stickerPageCount(); ++p ) n += stickerPageComplete( p ) ? 1 : 0;
    return n;
}

int stickerBookPages( bool full )
{
    int n = 0;
    for ( int p = 0; p < stickerPageCount(); ++p ) n += !stickerPage( p ).m_extra && ( !full || stickerPageComplete( p ) ) ? 1 : 0;
    return n;
}

bool stickerFound( const std::string &id )
{
    return albumFound( id );
}

bool stickerStuck( const std::string &id )
{
    return stickerFound( id ) && statOf( "stuck:" + id ) > 0.0f;
}

void stickerMarkStuck( const std::string &id )
{
    if ( SettingsS *s = achievementsSettings() ) s->m_stats["stuck:" + id] = 1.0f;
}

std::vector<int> stickerPageArrivals( int page )
{
    std::vector<int> out;
    if ( page < 0 || page >= stickerPageCount() ) return out;
    const StickerPageS &p = stickerPage( page );
    for ( size_t i = 0; i < p.m_stickers.size(); ++i )
        if ( stickerFound( p.m_stickers[i].m_id ) && !stickerStuck( p.m_stickers[i].m_id ) ) out.push_back( static_cast<int>( i ) );
    return out;
}

int stickerArrivalsWaiting()
{
    // An animal on several pages arrives once.
    std::vector<std::string> ids;
    for ( int p = 0; p < stickerPageCount(); ++p )
        for ( int i : stickerPageArrivals( p ) )
        {
            const std::string &id = stickerPage( p ).m_stickers[static_cast<size_t>( i )].m_id;
            if ( std::find( ids.begin(), ids.end(), id ) == ids.end() ) ids.push_back( id );
        }
    return static_cast<int>( ids.size() );
}

bool stickerMoment( const std::string &id )
{
    SettingsS *s = achievementsSettings();
    if ( !s ) return false;
    const std::string key = "moment:" + id;
    if ( s->m_discovered.count( key ) ) return false;
    for ( const MomentS &m : Moments )
    {
        if ( id != m.m_id ) continue;
        s->m_discovered.insert( key );
        toastShow( L( m.m_nameDe, m.m_nameEn ), L( "Neuer Sticker fürs Heft!", "A new sticker for the book!" ), { 232, 128, 150, 255 } );
        albumRewardsCheck();   // a full page earns its reward
        return true;
    }
    return false;
}

void stickerFromAchievement( const std::string &id )
{
    for ( const MomentS &m : Moments )
        if ( m.m_achievement[0] != '\0' && id == m.m_achievement ) stickerMoment( m.m_id );
    if ( id == "match_win" ) stickerMoment( "trophy" );   // a match cup is a trophy too
}

void stickersCheck()
{
    if ( !achievementsSettings() ) return;
    for ( const MomentS &m : Moments )
        if ( m.m_achievement[0] != '\0' && achievementDone( m.m_achievement ) ) stickerMoment( m.m_id );
    if ( statOf( "putts_holed" ) >= 100.0f ) stickerMoment( "putts_100" );
    if ( achievementDone( "match_win" ) ) stickerMoment( "trophy" );   // a match cup is a trophy too
}

bool stickerWhere( const std::string &id, int *page, int *slot )
{
    for ( int p = 0; p < stickerPageCount(); ++p )
    {
        const StickerPageS &pg = stickerPage( p );
        for ( size_t i = 0; i < pg.m_stickers.size(); ++i )
            if ( pg.m_stickers[i].m_id == id )
            {
                if ( page ) *page = p;
                if ( slot ) *slot = static_cast<int>( i );
                return true;
            }
    }
    return false;
}

}   // namespace evergreen
