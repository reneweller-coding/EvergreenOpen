/**
 * @file GamePage.cpp
 * @brief `--page NAME`: one menu page, card or HUD state with sample data, for screenshots (see Menu.h pageFromName()).
 *
 * Names: the menu pages (title, main, setup, setup4, tournament, training, characters, album, achievements, records,
 * options, assists, display, sound, controls, pause, tutorial), the scorecards (card: 18 holes, 4 players, final;
 * card9: 9 holes, 1 player; interim: after a hole), hud (a hot-seat round at the first aim), note (a penalty note),
 * toast (the main menu with two toasts).
 *
 * @author Rene Weller
 */
#include "Game.h"

#include "Achievements.h"
#include "Album.h"
#include "CharacterEditor.h"
#include "CritterAlbum.h"
#include "Companion.h"
#include "Daily.h"
#include "Friends.h"
#include "Lang.h"
#include "Records.h"
#include "Rivals.h"
#include "Stickers.h"
#include "Story.h"
#include "WeekCup.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace evergreen
{

namespace
{

/**
 * @brief A round with made-up scores (a birdie, an eagle, a double bogey among them).
 * @param[in] mode     the game mode's id
 * @param[in] players  1..4
 * @param[in] course   the course
 * @param[in] done     how many holes are filled in (0: all)
 * @return the round
 */
RoundS sampleRound( const char *mode, int players, int courseIdx, int done )
{
    RoundS r = gameMode( std::max( 0, gameModeIndex( mode ) ) ).m_setup( courseIdx );
    r.m_players = players;
    for ( int p = 0; p < 4; ++p ) r.m_character[p] = p % std::max( 1, characterCount() );
    r.begin( 3 );
    const CourseSpecS &c = course( courseIdx );
    static const int   deltas[] = { 0, 1, 0, -1, 1, 0, 2, 0, 1, -1, 0, 0, 1, 3, 0, -1, 1, 0 };
    const int          n = done > 0 ? done : static_cast<int>( r.m_holes.size() );
    for ( int p = 0; p < players; ++p )
        for ( int i = 0; i < n; ++i )
        {
            HoleScoreS h;
            const int  par = c.m_holes[r.m_holes[i]].m_par;
            int        d = deltas[( i * 3 + p * 5 ) % 18];
            if ( p == 0 && i == 4 ) d = -2;
            if ( p == 0 && i == 1 ) d = -1;
            if ( p == 1 && i == 6 ) d = 3;
            h.m_strokes = std::max( 1, par + d );
            h.m_putts = 2;
            r.m_card[p].push_back( h );
        }
    return r;
}

}   // namespace

void Game::preparePage()
{
    const std::string &name = m_launch.m_page;
    SettingsS         &st = m_settings;
    // Sample data: a player who has played a while.
    st.m_stats["rounds"] = 14;
    st.m_stats["holes"] = 163;
    st.m_stats["strokes"] = 742;
    st.m_stats["putts"] = 290;
    st.m_stats["fairway_holes"] = 104;
    st.m_stats["fairways"] = 58;
    st.m_stats["gir_holes"] = 163;
    st.m_stats["gir"] = 71;
    st.m_stats["birdies"] = 9;
    st.m_stats["pars"] = 54;
    st.m_stats["aces"] = 1;
    st.m_stats["eagles"] = 1;
    for ( int i = 0; i < std::min( 2, courseCount() ); ++i )
    {
        const CourseSpecS &c = course( i );
        st.m_best[roundKey( c.m_id, "3" )] = 13 - i;
        st.m_best[roundKey( c.m_id, "9" )] = 38 + i * 2;
        st.m_best[roundKey( c.m_id, "18" )] = 79 + i * 3;
        st.m_best["ace:" + c.m_id] = i == 0 ? 1 : 0;
        st.m_best["drive:" + c.m_id] = 2480 - i * 110;
        st.m_best["putt:" + c.m_id] = 124 + i * 40;
        st.m_best["long:" + c.m_id] = 2510 - i * 60;
        st.m_best["medal:" + c.m_id] = 3 - i;
        const struct
        {
            const char *m_what;
            float       m_count;
        } counts[] = { { "holes", 81 }, { "strokes", 366 }, { "putts", 145 }, { "fwh", 52 }, { "fw", 31 }, { "gir", 37 }, { "birdies", 5 }, { "eagles", 1 } };
        for ( const auto &k : counts ) st.m_stats["cs:" + c.m_id + ":" + k.m_what] = k.m_count - i * std::floor( k.m_count * 0.2f );
        st.m_stats["played:" + c.m_id] = static_cast<float>( 8 - 2 * i );
        for ( size_t h = 0; h < c.m_holes.size(); ++h )
            st.m_best["hole:" + c.m_id + ":" + std::to_string( h + 1 )] = c.m_holes[h].m_par + ( ( h + i ) % 4 == 0 ? -1 : ( h % 3 == 0 ? 1 : 0 ) );
        st.m_discovered.insert( "course:" + c.m_id );
    }
    for ( int i : { 0, 1, 2, 3, 5, 8, 10 } ) st.m_achieved.insert( achievement( i ).m_id );
    st.m_tutorialSeen = true;
    // The clubhouse's shelf and notice board: a tournament and a match won, a daily round, the last round.
    for ( const char *a : { "tour_win", "match_win", "tour_event", "daily_done" } ) st.m_achieved.insert( a );
    st.m_stats["wins:tournament"] = 2;
    // The daily round: a streak of a few days, today played (the page), an earlier longer one.
    for ( int back : { 0, 1, 2, 3, 6, 7, 8, 9, 10, 11 } ) dailyRecord( st, dateOfDays( daysOfDate( todayDate() ) - back ), 3 + ( back * 5 ) % 4 );
    // The weekly cup: the two weeks before, whole with what was caught up (EVERGREEN_DAILY_PICK=n: the page n days back).
    for ( int back = 0; back < 14; ++back )
        if ( const int date = dateOfDays( daysOfDate( cupMonday( todayDate() ) ) - 1 - back ); cupBest( st, date ) == 0 || back < 5 )
            st.m_best[( cupBest( st, date ) == 0 ? "cup_late:" : "daily:" ) + std::to_string( date )] = std::max( 2, dailyPar( date ) - ( back < 7 ? back % 2 : back % 3 == 0 ) );
    if ( courseCount() > 3 ) st.m_best["medal:" + course( 3 ).m_id] = 1;
    st.m_stats["last:course"] = 1;
    st.m_stats["last:holes"] = 9;
    st.m_stats["last:total"] = 38;
    st.m_stats["last:par"] = 36;
    st.m_stats["last:day"] = 20805;
    // The sticker book: Lindenhain's animals all found (its reward), a few elsewhere, the moments of the achievements
    // above; all stuck but three of Lindenhain's, which arrive when its page opens (EVERGREEN_STICKER_PAGE=n opens
    // another page, EVERGREEN_STICKERS=full fills every page).
    for ( int k : themeCritters( ThemeE::PARKLAND ) ) st.m_discovered.insert( "critter:" + critterAlbumEntry( k ).m_id );
    for ( const char *id : { "gull", "fox", "bee", "swan", "marmot", "cat", "owl" } ) st.m_discovered.insert( std::string( "critter:" ) + id );
    for ( const char *m : { "rainbow", "snow_round", "starry_evening", "practice" } ) st.m_discovered.insert( std::string( "moment:" ) + m );
    if ( std::getenv( "EVERGREEN_STICKERS" ) )
        for ( int p = 0; p < stickerPageCount(); ++p )
            for ( const StickerS &sk : stickerPage( p ).m_stickers ) st.m_discovered.insert( sk.m_id );
    stickersCheck();
    for ( int p = 0; p < stickerPageCount(); ++p )
        for ( const StickerS &sk : stickerPage( p ).m_stickers ) stickerMarkStuck( sk.m_id );
    {
        const StickerPageS &first = stickerPage( 0 );
        for ( size_t i = 0; i < first.m_stickers.size() && i < 3; ++i ) st.m_stats.erase( "stuck:" + first.m_stickers[first.m_stickers.size() - 1 - i].m_id );
    }
    albumRewardsCheck();
    while ( toastsPending() > 0 ) toastsUpdate( 10.0f );   // the sample's toasts are not news

    // The terrace and the companions: some acorns, a few pieces, some friends (EVERGREEN_TERRACE="place item turn" looks at a
    // piece, EVERGREEN_MATE="companion trick" at a trick).
    for ( TerraceItemE own : { TerraceItemE::ROCKER, TerraceItemE::GNOME, TerraceItemE::BED_FOX, TerraceItemE::LEMON } ) st.m_stats[std::string( "terrace_own:" ) + terraceItem( static_cast<int>( own ) ).m_id] = 1.0f;
    for ( int i = 0; i < companionCount(); ++i ) st.m_stats[std::string( "friend:" ) + companionInfo( i ).m_id] = static_cast<float>( i == 0 ? 74 : 5 + ( i * 23 ) % 60 );
    if ( const char *env = std::getenv( "EVERGREEN_TERRACE" ) )
    {
        int place = 0, item = -1, turn = 0;
        if ( std::sscanf( env, "%d %d %d", &place, &item, &turn ) > 0 ) m_menuUi.openTerrace( place, item, turn );
    }
    if ( const char *env = std::getenv( "EVERGREEN_MATE" ) )
    {
        int mate = 0, trick = -1;
        if ( std::sscanf( env, "%d %d", &mate, &trick ) > 0 )
        {
            m_menuUi.openCompanion( mate, trick );
            if ( trick >= 0 ) st.m_stats[std::string( "friend:" ) + companionInfo( mate ).m_id] = static_cast<float>( friendNeeds( FriendHearts ) );
        }
    }
    // The rivals' stories: some begun, one just told, one through (EVERGREEN_STORY="rival chapter" opens a card; "none": nobody met).
    {
        const char *env = std::getenv( "EVERGREEN_STORY" );
        for ( int i = 0; i < rivalCount() && !( env && std::string( env ) == "none" ); ++i )
        {
            const std::string &id = rival( i ).m_id;
            const int          told = env ? StorySteps : i == 0 ? 3 : ( i * 7 + 2 ) % ( StorySteps + 1 );
            st.m_stats["story:" + id] = static_cast<float>( told );
            st.m_stats["story:read:" + id] = static_cast<float>( i == 0 || i == 3 ? std::max( 0, told - 1 ) : told );
            st.m_stats["story:met:" + id] = static_cast<float>( told + ( told >= StorySteps ? 2 : 0 ) );
            st.m_stats["story:won:" + id] = static_cast<float>( ( told + 1 ) / 2 );
        }
        int who = 0, chapter = -1;
        if ( env && std::sscanf( env, "%d %d", &who, &chapter ) > 0 ) m_menuUi.openFriends( who, chapter );
    }
    if ( teamSamplePage( name ) ) return;   // the team pages (GameTeam.cpp)

    int        tab = 0;
    const PageE pg = pageFromName( name, &tab );
    st.m_players = name == "setup4" ? 4 : name == "hud" || name == "note" ? 3 : 2;
    auto backdrop = [&]()
    {
        m_round = gameMode( st.m_mode ).m_setup( st.m_course );
        loadHole();
        m_screen = ScreenE::TITLE;
    };
    if ( name == "album" || name == "stickers" || name == "rewards" )
    {
        // The sticker book at a page (its new stickers arrive), or the rewards' page.
        backdrop();
        m_menuUi.open( PageE::MAIN );
        m_menuUi.openStack( { PageE::MAIN, PageE::ALBUM } );
        const char *pageEnv = std::getenv( "EVERGREEN_STICKER_PAGE" );
        m_menuUi.openStickerBook( st, name == "rewards" ? stickerPageCount() : pageEnv ? std::atoi( pageEnv ) : 0 );
        return;
    }
    if ( name == "editor" || name == "editorname" || name == "lineup" )
    {
        // The editor with a random golfer (EVERGREEN_EDITOR_SEED, EVERGREEN_EDITOR_ROW selects a row,
        // EVERGREEN_EDITOR_ACT 0..3 a preview move); the lineup: three random golfers side by side (EVERGREEN_LINEUP_ALL=1:
        // the eight and two random ones).
        const char    *e = std::getenv( "EVERGREEN_EDITOR_SEED" );
        const unsigned seed = e ? static_cast<unsigned>( std::max( 1, std::atoi( e ) ) ) : 3u;
        backdrop();
        if ( name == "lineup" )
        {
            for ( int k = 0; k < 3; ++k ) st.m_custom[k] = customToText( randomCustom( seed + static_cast<unsigned>( k ) * 11u ) );
            customLoadAll( st );
            m_lineup = { builtinCharacterCount(), builtinCharacterCount() + 1, builtinCharacterCount() + 2 };
            if ( const char *all = std::getenv( "EVERGREEN_LINEUP_ALL" ); all && std::atoi( all ) > 0 )
            {
                // Every built-in golfer and two custom ones (to judge them side by side from afar, with
                // EVERGREEN_LINEUP_DIST).
                m_lineup.clear();
                for ( int c = 0; c < builtinCharacterCount(); ++c ) m_lineup.push_back( c );
                m_lineup.push_back( builtinCharacterCount() ), m_lineup.push_back( builtinCharacterCount() + 1 );
            }
            m_menuUi.close();
            return;
        }
        m_menuUi.open( PageE::CHARACTERS );
        m_menuUi.openEditor( st, -1, seed, name == "editorname" );
        if ( const char *row = std::getenv( "EVERGREEN_EDITOR_ROW" ) ) m_menuUi.select( PageE::EDITOR, std::atoi( row ) );
        if ( const char *act = std::getenv( "EVERGREEN_EDITOR_ACT" ) ) m_menuUi.setPreviewAction( std::clamp( std::atoi( act ), 0, 3 ) );
        return;
    }
    if ( const char *row = std::getenv( "EVERGREEN_SETUP_ROW" ); row && pg == PageE::SETUP ) m_menuUi.select( PageE::SETUP, std::atoi( row ) );   // a row far down the list
    if ( pg != PageE::COUNT && pg != PageE::TUTORIAL && pg != PageE::PAUSE && pg != PageE::CARD )
    {
        backdrop();
        m_menuUi.open( pg );
        m_menuUi.setAlbumTab( tab );
        if ( name == "statscourse" ) m_menuUi.select( PageE::STATS, 1 );
        if ( name == "daily" || name == "training" ) dailyPageFinish();   // the picture is made in the background
        return;
    }
    if ( name == "toast" )
    {
        backdrop();
        m_menuUi.open( PageE::MAIN );
        toastShow( L( "Erster Birdie", "First Birdie" ), L( "Neuer Erfolg!", "New achievement!" ), { 246, 186, 72, 255 } );
        toastsUpdate( 0.5f );
        return;
    }
    if ( name == "card" || name == "card9" || name == "interim" )
    {
        backdrop();
        m_round = name == "card9" ? sampleRound( "front9", 1, st.m_course, 0 )
                  : name == "card" ? sampleRound( "full18", 4, st.m_course, 0 )
                                   : sampleRound( "front9", 3, st.m_course, 4 );
        m_round.m_current = name == "interim" ? 4 : static_cast<int>( m_round.m_holes.size() );
        m_screen = name == "interim" ? ScreenE::HOLE_DONE : ScreenE::SCORECARD;
        m_screenTime = 0.0f;
        return;
    }
    // The rest needs a round on the first tee.
    m_launch.m_noIntro = true;
    if ( name == "tutorial" )
    {
        m_tutorialRun = true;
        st.m_tutorialSeen = false;
    }
    startRound();
    if ( name == "note" ) m_note = L( "Wasser: 1 Strafschlag, Drop hier", "Water: 1 penalty stroke, drop here" );
    if ( name == "pause" ) openMenuOver( PageE::PAUSE );
}

}   // namespace evergreen
