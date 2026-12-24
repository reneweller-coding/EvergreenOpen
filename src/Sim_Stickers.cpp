/**
 * @file Sim_Stickers.cpp
 * @brief The stickers suite: the book's pages, finding and sticking, the moments, the full pages' rewards, the round
 *        trip through the settings file, the clubhouse's choices from the settings.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Album.h"
#include "Career.h"
#include "Clubhouse.h"
#include "Config.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Sim.h"
#include "Stickers.h"

#include <set>
#include <sstream>

namespace evergreen
{

namespace
{

void stickersSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    SettingsS s;
    achievementsBind( &s );
    setUnlockAll( s, false );

    // The pages: one per course with its landscape's animals, those of moments, the catches from the water; every sticker has a name and art.
    const int pages = stickerPageCount();
    int       coursePages = 0, momentPages = 0, extraPages = 0;   // extra: they do not count for the whole book (Christmas, the team)
    bool      named = true, rewardsMatch = true, idsOk = true;
    std::set<std::string> moments;
    for ( int p = 0; p < pages; ++p )
    {
        const StickerPageS &pg = stickerPage( p );
        if ( pg.m_kind == StickerPageKindE::COURSE )
        {
            ++coursePages;
            const ThemeE theme = course( pg.m_course ).m_look.m_theme;
            rewardsMatch = rewardsMatch && pg.m_reward == static_cast<int>( theme ) && pg.m_stickers.size() == themeCritters( theme ).size();
        }
        else
        {
            ++momentPages;
            extraPages += pg.m_extra ? 1 : 0;
            // the photo tasks earn nothing in the album; the book's own frame belongs to no page
            rewardsMatch = rewardsMatch && ( pg.m_id == "page:photos" ? pg.m_reward == -1
                                                                      : pg.m_reward > REWARD_GOLDEN_TRAIL && pg.m_reward < REWARD_COUNT && pg.m_reward != REWARD_STICKER_FRAME );
        }
        named = named && !pg.m_nameDe.empty() && !pg.m_nameEn.empty() && !pg.m_stickers.empty() && pg.m_stickers.size() <= 12;
        for ( const StickerS &st : pg.m_stickers )
        {
            named = named && !st.m_nameDe.empty() && !st.m_nameEn.empty() && !st.m_howDe.empty() && !st.m_howEn.empty();
            idsOk = idsOk && ( st.m_icon == StickerIconE::CRITTER && pg.m_kind == StickerPageKindE::COURSE ? st.m_kind >= 0 && st.m_id.rfind( "critter:", 0 ) == 0
                                                                  : st.m_id.rfind( pg.m_id == "page:fish" ? "fish:" : "moment:", 0 ) == 0 && moments.insert( st.m_id ).second );
        }
        log.check( stickerPageIndex( pg.m_id ) == p, "page %s found by its id", pg.m_id.c_str() );
    }
    log.check( coursePages == courseCount() && momentPages - extraPages == 4 && extraPages >= 2 && stickerBookPages( false ) == pages - extraPages,
               "the book: %d course pages, %d moment pages, %d of them extra", coursePages, momentPages, extraPages );
    log.check( named && idsOk, "every page and sticker is named in both languages, ids unique (%zu moments)", moments.size() );
    log.check( rewardsMatch, "a course page holds its landscape's animals and earns its album reward; the moment pages earn the new ones" );

    // Finding and sticking.
    const int lind = stickerPageIndex( "page:" + course( 0 ).m_id );
    const StickerPageS &lp = stickerPage( lind );
    log.check( stickerPageFound( lind ) == 0 && !stickerPageComplete( lind ) && stickerArrivalsWaiting() == 0, "a new book is empty" );
    for ( size_t i = 0; i + 1 < lp.m_stickers.size(); ++i ) s.m_discovered.insert( lp.m_stickers[i].m_id );
    log.check( stickerPageFound( lind ) == static_cast<int>( lp.m_stickers.size() ) - 1 && !stickerPageComplete( lind ) &&
                   static_cast<int>( stickerPageArrivals( lind ).size() ) == stickerPageFound( lind ),
               "found stickers wait to be stuck (%d)", stickerPageFound( lind ) );
    stickerMarkStuck( lp.m_stickers[0].m_id );
    log.check( stickerStuck( lp.m_stickers[0].m_id ) && !stickerStuck( lp.m_stickers[1].m_id ) &&
                   static_cast<int>( stickerPageArrivals( lind ).size() ) == stickerPageFound( lind ) - 1,
               "a stuck sticker no longer arrives" );
    s.m_discovered.insert( lp.m_stickers.back().m_id );
    log.check( stickerPageComplete( lind ) && stickerPageComplete( lp.m_id ) && albumRewardEarned( lp.m_reward ), "a full course page = its album reward earned" );

    // Moments: from achievements, from the round, once each; a full moment page earns its reward, told once.
    log.check( !stickerFound( "moment:ace" ), "no ace yet" );
    achievementUnlock( "hole_in_one" );
    log.check( stickerFound( "moment:ace" ) && !stickerMoment( "ace" ), "the ace's achievement finds its sticker, once" );
    log.check( stickerMoment( "rainbow" ) && stickerFound( "moment:rainbow" ) && !stickerMoment( "no_such_moment" ), "a rainbow seen is a sticker; unknown moments are none" );
    s.m_achieved.insert( "chip_in" );
    s.m_stats["putts_holed"] = 100.0f;
    stickersCheck();
    log.check( stickerFound( "moment:chip_in" ) && stickerFound( "moment:putts_100" ), "an older save's achievements and the putt counter find their stickers" );
    const int shots = stickerPageIndex( "page:shots" );
    for ( const StickerS &st : stickerPage( shots ).m_stickers ) s.m_discovered.insert( st.m_id );
    log.check( stickerPageComplete( shots ) && albumRewardEarned( REWARD_GOLD_FRAME ) && !albumRewardEarned( REWARD_BUNTING ) && !albumRewardEarned( REWARD_STICKER_FRAME ),
               "the full page of lovely shots earns the gilded frame, the others wait" );
    albumRewardsCheck();
    albumRewardsCheck();
    log.check( s.m_stats["reward:9"] > 0.5f && s.m_stats["reward:10"] < 0.5f && s.m_stats["reward:6"] < 0.5f, "the new reward is told once (reward:9), the golden trail's key untouched" );
    for ( int p = 0; p < pages; ++p )
        for ( const StickerS &st : stickerPage( p ).m_stickers ) s.m_discovered.insert( st.m_id );
    log.check( stickerPagesComplete() == pages && albumRewardEarned( REWARD_STICKER_FRAME ) && albumRewardEarned( REWARD_WEATHERVANE ), "every page full: the sticker frame" );

    // The round trip: found and stuck stickers, the moments' counters, the clubhouse's memory survive the file.
    clubhouseRemember( s, 3, 3 );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    achievementsBind( &back );
    log.check( stickerFound( "moment:rainbow" ) && stickerStuck( lp.m_stickers[0].m_id ) && !stickerStuck( lp.m_stickers[1].m_id ) &&
                   stickerPagesComplete() == pages && back.m_stats["reward:9"] > 0.5f,
               "found and stuck stickers and the told rewards survive the settings file" );
    int season = -1, mood = -1;
    clubhouseRecall( back, &season, &mood );
    log.check( season == 3 && mood == 3, "the clubhouse remembers the last season and tee time (%d, %d)", season, mood );
    SettingsS fresh;
    clubhouseRecall( fresh, &season, &mood );
    log.check( season == -1 && mood == -1, "a new player's clubhouse takes the course's own look" );

    // A full book of 0.6.0 (its stickers, as its file names them) stays full: what came later is extra.
    SettingsS         six;
    std::stringstream file;
    for ( const char *id : { "badger", "bee", "butterfly", "cat", "dachshund", "deer", "dragonfly", "duck", "firefly", "fish", "fox", "frog", "gull", "hedgehog", "heron", "marmot", "mole", "owl", "rabbit",
                             "sheep", "sparrow", "squirrel", "swan" } )
        file << "disc:critter:" << id << "=1\n";
    for ( const char *id : { "first_birdie", "eagle", "ace", "chip_in", "long_drive", "long_putt", "perfect", "putts_100", "rainbow", "snow_round", "starry_evening", "dry_round", "under_par", "foursome",
                             "full_round", "trophy", "daily", "practice", "streak", "own_golfer", "gimme", "second_chance", "course_tour", "champion", "photo_badger", "photo_squirrel", "photo_duck",
                             "photo_companion", "photo_pose", "photo_snow", "photo_autumn", "photo_evening", "photo_lantern", "photo_bridge", "photo_bench", "photo_flag" } )
        file << "disc:moment:" << id << "=1\n";
    readSettings( file, six );
    achievementsBind( &six );
    int earned = 0;
    for ( int r = 0; r <= REWARD_STICKER_FRAME; ++r ) earned += albumRewardEarned( r ) ? 1 : 0;
    log.check( stickerBookPages( true ) == stickerBookPages( false ) && earned == REWARD_STICKER_FRAME + 1, "a full book of 0.6.0 stays full, its %d rewards stay earned (%d)", REWARD_STICKER_FRAME + 1, earned );
    achievementsBind( nullptr );
}

const SimSuiteRegistrarS g_stickers( "stickers", &stickersSuite );

}   // namespace

}   // namespace evergreen
