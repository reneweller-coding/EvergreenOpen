/**
 * @file Menu.cpp
 * @brief The menu's pages as rows (what each row shows and does), the list widget's input, the page stack.
 * @author Rene Weller
 */
#include "Menu.h"
#include "GraphicsAuto.h"

#include "Achievements.h"
#include "Album.h"
#include "Audio.h"
#include "BallLook.h"
#include "CharacterEditor.h"
#include "Characters.h"
#include "Companion.h"
#include "Career.h"
#include "Course.h"
#include "Events.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "Platform.h"
#include "Stickers.h"
#include "Touch.h"
#include "Weather.h"
#include "Xmas.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{
constexpr int   MainRows = 11;         ///< the main menu's rows
constexpr float TouchSlopMm = 2.5f;   ///< a finger on a list moves this far before it scrolls instead of tapping
}   // namespace

PageE pageFromName( const std::string &n, int *tab )
{
    if ( tab ) *tab = 0;
    static const struct
    {
        const char *m_name;
        PageE       m_page;
        int         m_tab;
    } names[] = { { "title", PageE::TITLE, 0 },           { "main", PageE::MAIN, 0 },
                  { "setup", PageE::SETUP, 0 },           { "setup4", PageE::SETUP, 0 },
                  { "tournament", PageE::TOURNAMENT, 0 }, { "training", PageE::TRAINING, 0 },
                  { "characters", PageE::CHARACTERS, 0 }, { "album", PageE::ALBUM, 0 },
                  { "achievements", PageE::ALBUM, 1 },    { "records", PageE::ALBUM, 2 },
                  { "options", PageE::OPTIONS, 0 },       { "assists", PageE::OPT_ASSISTS, 0 },
                  { "display", PageE::OPT_DISPLAY, 0 },   { "sound", PageE::OPT_SOUND, 0 },
                  { "controls", PageE::OPT_CONTROLS, 0 }, { "pause", PageE::PAUSE, 0 },
                  { "card", PageE::CARD, 0 },             { "tutorial", PageE::TUTORIAL, 0 },
                  { "career", PageE::CAREER, 0 },         { "tourney", PageE::TOURNEY_SETUP, 0 },
                  { "match", PageE::MATCH_SETUP, 0 },     { "standings", PageE::STANDINGS, 0 },
                  { "prizes", PageE::PRIZES, 0 },         { "prizesmatch", PageE::PRIZES, 1 },
                  { "trainingdone", PageE::TRAINING_DONE, 0 }, { "editor", PageE::EDITOR, 0 },
                  { "editorname", PageE::EDITOR_NAME, 0 },   { "stickers", PageE::ALBUM, 0 },
                  { "rewards", PageE::ALBUM, 0 },         { "clubhouse", PageE::CLUBHOUSE, 0 }, { "cosy", PageE::COSY, 0 },
                  { "daily", PageE::DAILY, 0 },           { "stats", PageE::STATS, 0 },     { "friends", PageE::TOUR_FRIENDS, 0 },     { "statscourse", PageE::STATS, 0 },
                  { "access", PageE::OPT_ACCESS, 0 },     { "save", PageE::OPT_SAVE, 0 },
                  { "restore", PageE::OPT_RESTORE, 0 },   { "ghosts", PageE::GHOSTS, 0 },
                  { "feasts", PageE::OPT_FEASTS, 0 },      { "terrace", PageE::TERRACE, 0 },
                  { "companions", PageE::COMPANIONS, 0 },
                  { "about", PageE::ABOUT, 0 },          { "licence", PageE::LICENCE, 0 } };
    for ( const auto &e : names )
        if ( n == e.m_name )
        {
            if ( e.m_page == PageE::PRIZES ) eventSampleResults( e.m_tab == 1 ? EventKindE::MATCH : EventKindE::TOURNAMENT );
            if ( e.m_page == PageE::TRAINING_DONE ) eventSampleResults( EventKindE::TRAINING );
            if ( e.m_page == PageE::PRIZES ) return e.m_page;
            if ( tab ) *tab = e.m_tab;
            return e.m_page;
        }
    return PageE::COUNT;
}

void Menu::open( PageE page )
{
    m_stack.clear();
    m_stack.push_back( page );
    m_pageTime = 0.0f;
    m_confirmQuit = false;
    if ( page == PageE::TUTORIAL ) m_tutorial = 0;
}

void Menu::openStack( const std::vector<PageE> &pages )
{
    m_stack.clear();
    for ( PageE p : pages ) push( p );
    if ( m_stack.empty() ) m_stack.push_back( PageE::MAIN );
}

void Menu::startTutorial()
{
    m_tutorial = 0;
}

void Menu::push( PageE p )
{
    m_stack.push_back( p );
    m_pageTime = 0.0f;
    m_confirmQuit = false;
    m_sel[static_cast<int>( p )] = 0;
    m_scroll[static_cast<int>( p )] = 0;
    if ( p == PageE::TUTORIAL ) m_tutorial = 0;
    if ( p == PageE::TOUR_FRIENDS ) m_friendOf = -1;   // read anew: something may have been told since
}

void Menu::pop()
{
    if ( !m_stack.empty() ) m_stack.pop_back();
    m_pageTime = 0.0f;
    m_confirmQuit = false;
}

int Menu::previewCharacter() const
{
    if ( page() != PageE::CHARACTERS ) return -1;
    // The rows: the built-in golfers, a heading, the own golfers, "+ design", back.
    const int sel = m_sel[static_cast<int>( PageE::CHARACTERS )], builtin = builtinCharacterCount();
    const int c = sel <= builtin ? sel : sel - 1;
    return std::clamp( c, 0, std::max( 0, characterCount() - 1 ) );
}

std::vector<Menu::RowS> Menu::albumRows( const MenuEnvS &env )
{
    std::vector<RowS> r;
    if ( m_tab == 0 )
    {
        // The sticker book (MenuStickers.cpp): its pages draw themselves; the last page lists the rewards (MenuEditor.cpp).
        if ( m_book >= stickerPageCount() && env.m_settings ) rewardRows( r, *env.m_settings );
        return r;
    }
    else if ( m_tab == 1 )
    {
        for ( int i = 0; i < achievementCount(); ++i )
        {
            RowS       row;
            const bool done = achievementDone( achievement( i ).m_id );
            row.m_label = L( achievement( i ).m_nameDe, achievement( i ).m_nameEn );
            row.m_value = done ? L( "geschafft", "done" ) : "";
            row.m_chip = done ? Sun : Color{ 210, 200, 184, 255 };
            row.m_id = i;
            r.push_back( row );
        }
    }
    RowS back;
    back.m_label = L( "Zurück", "Back" );
    back.m_center = true;
    back.m_act = [this]( int ) { pop(); };
    r.push_back( back );
    return r;
}

std::vector<Menu::RowS> Menu::rows( const MenuEnvS &env, MenuOutS &out )
{
    std::vector<RowS> r;
    SettingsS        &st = *env.m_settings;
    auto              add = [&]( const std::string &label, const std::string &value, std::function<void( int )> act, bool arrows = false,
                    const std::string &hint = "" )
    {
        RowS row;
        row.m_label = label;
        row.m_value = value;
        row.m_act = std::move( act );
        row.m_arrows = arrows;
        row.m_hint = hint;
        r.push_back( row );
        return static_cast<int>( r.size() ) - 1;
    };
    auto head = [&]( const std::string &label )
    {
        RowS row;
        row.m_label = label;
        row.m_header = true;
        row.m_selectable = false;
        r.push_back( row );
    };
    auto back = [&]()
    {
        const int i = add( L( "Zurück", "Back" ), "", [this]( int ) { pop(); } );
        r[i].m_center = true;
    };
    auto        onOff = []( bool v ) { return std::string( v ? L( "an", "on" ) : L( "aus", "off" ) ); };
    const char *diffName[3] = { L( "leicht", "easy" ), L( "mittel", "medium" ), L( "schwer", "hard" ) };
    AssistsS   &a = st.m_assists;

    switch ( page() )
    {
    case PageE::MAIN:
    {
        add( L( "Spielen", "Play" ), "", [this]( int ) { push( PageE::SETUP ); } );
        add( L( "Turnier", "Tournament" ), "", [this]( int ) { push( PageE::TOURNAMENT ); } );
        add( L( "Training", "Training" ), "", [this]( int ) { push( PageE::TRAINING ); } );
        add( L( "Gemütlich spielen", "Cosy play" ), "", [this]( int ) { push( PageE::COSY ); } );   // minigolf, the walk, target games
        add( L( "Figuren", "Characters" ), "", [this]( int ) { push( PageE::CHARACTERS ); } );
        const int waiting = stickerArrivalsWaiting();
        add( L( "Stickerheft & Statistik", "Sticker book & statistics" ), waiting > 0 ? TextFormat( L( "%d neu", "%d new" ), waiting ) : "",
             [this, &st]( int )
             {
                 push( PageE::ALBUM );
                 openStickerBook( st );
             } );
        add( L( "Pinnwand", "Notice board" ), "", [this]( int ) { push( PageE::CLUBHOUSE ); } );
        add( L( "Terrasse einrichten", "Furnish the terrace" ), "",
             [this]( int )
             {
                 m_trItem = -1;
                 push( PageE::TERRACE );
             } );
        add( L( "So wird gespielt", "How to play" ), "", [&]( int ) { out.m_event = MenuEventE::START_TUTORIAL; } );
        add( L( "Optionen", "Options" ), "", [this]( int ) { push( PageE::OPTIONS ); } );
        add( L( "Beenden", "Quit" ), "", [&]( int ) { out.m_event = MenuEventE::QUIT_GAME; } );
        for ( RowS &row : r ) row.m_center = true;
        break;
    }
    case PageE::SETUP:
    {
        const int courses = std::max( 1, courseCount() ), chars = std::max( 1, characterCount() );
        st.m_course = std::clamp( st.m_course, 0, courses - 1 );
        if ( !courseUnlocked( st, st.m_course ) ) st.m_course = 0;   // locked courses wait for the tour (or the option below)
        st.m_mode = std::clamp( st.m_mode, 0, std::max( 0, gameModeCount() - 1 ) );
        add( L( "Platz", "Course" ), courseName( course( st.m_course ) ),
             [&]( int d )
             {
                 for ( int k = 0; k < courses; ++k )
                 {
                     st.m_course = cyc( st.m_course, d, courses );
                     if ( courseUnlocked( st, st.m_course ) ) break;
                 }
                 out.m_changed |= CH_COURSE;
             },
             true, L( "Jeder Platz hat seine eigene Stimmung.", "Every course has a mood of its own." ) );
        const GameModeS &m = gameMode( st.m_mode );
        add( L( "Runde", "Round" ), L( m.m_nameDe.c_str(), m.m_nameEn.c_str() ),
             [&]( int d )
             {
                 st.m_mode = cyc( st.m_mode, d, gameModeCount() );
                 out.m_changed |= CH_COURSE;
             },
             true, L( "3 Loch, 9 vorne, 9 hinten oder alle 18.", "3 holes, front 9, back 9 or all 18." ) );
        add( L( "Spieler", "Players" ), TextFormat( "%d", st.m_players ), [&]( int d ) { st.m_players = 1 + cyc( st.m_players - 1, d, 4 ); }, true,
             L( "Bis zu vier Spieler an einem Gerät, reihum.", "Up to four players on one device, taking turns." ) );
        teamRows( r, st );   // how it is played: each for themselves or as a team (MenuTeam.cpp)
        for ( int p = 0; p < st.m_players; ++p )
        {
            if ( !characterUnlocked( st, st.m_playerChar[p] ) ) st.m_playerChar[p] = p;
            const int c = std::clamp( st.m_playerChar[p], 0, chars - 1 );
            const int i = add( TextFormat( L( "Spieler %d", "Player %d" ), p + 1 ), character( c ).m_name,
                               [&st, p, chars]( int d )
                               {
                                   for ( int k = 0; k < chars; ++k )
                                   {
                                       st.m_playerChar[p] = cyc( st.m_playerChar[p], d, chars );
                                       if ( characterUnlocked( st, st.m_playerChar[p] ) ) break;
                                   }
                                   for ( int q = std::max( 1, p ); q < 4; ++q ) st.m_playerOutfit[q] = -1;   // automatic again
                               },
                               true,
                               L( character( c ).m_blurbDe.c_str(), character( c ).m_blurbEn.c_str() ) );
            r[i].m_chip = character( c ).m_shirt;
            const int o = playerOutfit( st.m_playerChar, st.m_playerOutfit, p ), n = outfitCount( c );
            if ( n > 1 )
            {
                const bool album = outfitReward( c, o ) >= 0;
                const int  k = add( std::string( "      " ) + L( "Outfit", "Outfit" ), outfitName( c, o, language() == LangE::DE ) + ( album ? L( " · Album", " · album" ) : "" ),
                                   [&st, p, c, o]( int d )
                                   {
                                       const int next = nextOutfit( c, o, d );
                                       if ( p == 0 )
                                       {
                                           setCharacterOutfit( c, next );
                                           st.m_outfits[character( c ).m_id] = next;
                                       }
                                       else st.m_playerOutfit[p] = next;
                                   },
                                   true, album ? L( "Album-Belohnung: entdecke alle Tiere eines Platzes (mit „Alles freigeschaltet“ schon jetzt tragbar).",
                                                    "Album reward: find every animal of a course (wearable now with everything unlocked)." )
                                               : L( "Zwei Spieler mit derselben Figur tragen verschiedene Outfits.", "Two players with the same character wear different outfits." ) );
                r[k].m_chip = dressed( character( c ), o ).m_shirt;
            }
            {
                // the caddie companion, kept per character (Companion.h)
                const std::string     cid = character( c ).m_id;
                const int             mate = companionOf( st, cid );
                const bool            viaAll = companionFromUnlockAll( st, mate );
                const CompanionInfoS &ci = companionInfo( mate );
                add( std::string( "      " ) + L( "Begleiter", "Companion" ), std::string( L( ci.m_nameDe, ci.m_nameEn ) ) + ( viaAll ? L( " · Album", " · album" ) : "" ),
                     [&st, cid, mate]( int d ) { setCompanionOf( st, cid, nextCompanion( st, mate, d < 0 ? -1 : 1 ) ); }, true,
                     viaAll ? L( "Album-Begleiter: entdecke dieses Tier auf den Plätzen (mit „Alles freigeschaltet“ schon jetzt dabei).",
                                 "Album companion: find this animal on the courses (with everything unlocked it comes along now)." )
                            : L( ci.m_descDe, ci.m_descEn ) );
            }
            // the ball's look and its trail (BallLook.h): only looks, a few free, the rest from the album's pages
            const int look = ballLookOf( st, p ), trail = ballTrailOf( st, p );
            const int b = add( std::string( "      " ) + L( "Ball", "Ball" ), ballLookName( look ),
                               [&st, p]( int d )
                               {
                                   ballCycleLook( st, p, d );
                                   ballPickNote();
                               },
                               true, L( "Nur zum Anschauen: Farbe und Muster. Weitere Bälle schenken die Album-Seiten der Plätze.",
                                        "Just for looks: colour and pattern. More balls come from the courses' album pages." ) );
            r[b].m_chip = ballLookColours( look ).front();
            add( std::string( "      " ) + L( "Spur", "Trail" ), ballTrailName( trail ),
                 [&st, p]( int d )
                 {
                     ballCycleTrail( st, p, d );
                     ballPickNote();
                 },
                 true, L( "Was der Ball im Flug hinter sich lässt. Weitere Spuren schenken die Album-Seiten.",
                          "What the ball leaves behind in flight. More trails come from the album pages." ) );
            add( std::string( "      " ) + L( "Händigkeit", "Handedness" ), st.m_leftHanded[p] ? L( "links", "left" ) : L( "rechts", "right" ),
                 [&st, p]( int ) { st.m_leftHanded[p] = !st.m_leftHanded[p]; }, true,
                 L( "Linkshänder stehen auf der anderen Seite und schwingen andersherum.", "A left-hander stands on the other side and swings the other way." ) );
        }
        add( L( "Schwierigkeit", "Difficulty" ), diffName[std::clamp( st.m_difficulty, 0, 2 )],
             [&]( int d )
             {
                 st.m_difficulty = cyc( st.m_difficulty, d, 3 );
                 st.m_assists = assistsFor( st.m_difficulty );
             },
             true, L( "Stellt die Hilfen ein – einzeln änderbar unter Optionen.", "Sets the assists – each can be changed in the options." ) );
        const char *tee[6] = { L( "Standard", "Default" ), L( "Morgen", "Morning" ), L( "Mittag", "Midday" ), L( "Nachmittag", "Afternoon" ),
                               L( "Abend", "Evening" ), L( "Nacht", "Night" ) };
        add( L( "Tageszeit", "Tee time" ), tee[std::clamp( st.m_teeMood + 1, 0, 5 )],
             [&]( int d )
             {
                 st.m_teeMood = cyc( st.m_teeMood + 1, d, 6 ) - 1;
                 out.m_changed |= CH_COURSE;
             },
             true, L( "Das Licht auf dem Platz.", "The light on the course." ) );
        add( L( "Jahreszeit", "Season" ), seasonName( st.m_season ),
             [&]( int d )
             {
                 st.m_season = cyc( st.m_season + 1, d, seasonCount() + 1 ) - 1;
                 out.m_changed |= CH_COURSE;
             },
             true, L( "Frühlingsblüte, Sommergrün, Herbstlaub oder Schnee – im Winter rollen die Fairways etwas weiter.",
                      "Spring blossom, summer green, autumn leaves or snow – in winter the fairways roll a little further." ) );
        add( L( "Weihnachtszeit", "Christmas time" ), xmasWishName( st.m_xmas ),
             [&]( int d )
             {
                 st.m_xmas = cyc( st.m_xmas, d, static_cast<int>( XmasWishE::COUNT ) );
                 out.m_changed |= CH_COURSE;
             },
             true, L( "Lichterketten, Schneemänner und Zipfelmützen. Automatisch: vom 20. Dezember bis 6. Januar, dann ist „Wie der Platz“ Winter.",
                      "Fairy lights, snowmen and pointed caps. Automatic: from 20 December to 6 January, when \"As the course\" means winter." ) );
        add( L( "Wetter", "Weather" ), weatherName( st.m_weather ),
             [&]( int d ) { st.m_weather = cyc( st.m_weather + 1, d, weatherCount() + 1 ) - 1; }, true,
             L( "Regen macht die Grüns langsamer, eine steife Brise die Böen stärker.", "Rain slows the greens, a stiff breeze makes the gusts stronger." ) );
        add( L( "Übungsrunde", "Practice round" ), onOff( st.m_practice ), [&]( int ) { st.m_practice = !st.m_practice; }, true,
             L( "Zählt nicht für Rekorde; ein Loch darf neu begonnen werden.", "Does not count for records; a hole may be restarted." ) );
        add( L( "Kleine Überraschungen", "Little surprises" ), onOff( st.m_surprises ), [&]( int ) { st.m_surprises = !st.m_surprises; }, true,
             L( "Selten und kurz: ein Eichhörnchen, eine Ente, ein Maulwurf, ein Schmetterling. Ball und Zählung bleiben unberührt.",
                "Rare and short: a squirrel, a duck, a mole, a butterfly. The ball and the score are never touched." ) );
        add( L( "Geist", "Ghost" ), onOff( st.m_ghost ), [&]( int ) { st.m_ghost = !st.m_ghost; }, true,
             L( "Allein gespielt: der Ball deiner besten Runde auf diesem Platz fliegt durchscheinend mit. Nur zum Anschauen.",
                "Playing alone: the ball of your best round on this course flies along, translucent. Just to look at." ) );
        add( L( "Freischalten durch Spielen", "Unlock by playing" ), onOff( !unlockAll( st ) ), [&]( int ) { setUnlockAll( st, !unlockAll( st ) ); }, true,
             L( "An: Plätze 3–6 und Figuren 5–8 schaltet die Evergreen Tour frei. Aus: alles sofort.",
                "On: the Evergreen Tour unlocks courses 3–6 and characters 5–8. Off: everything right away." ) );
        const int s = add( L( "Los geht's!", "Let's go!" ), "", [&]( int ) { out.m_event = MenuEventE::START_ROUND; } );
        r[s].m_center = true;
        r[s].m_primary = true;
        back();
        break;
    }
    case PageE::CHARACTERS:
    {
        const int builtin = builtinCharacterCount();
        for ( int i = 0; i < characterCount(); ++i )
        {
            const CharacterS &c = character( i );
            const bool        open = characterUnlocked( st, i );
            const bool        own = i >= builtin;
            if ( i == builtin ) head( L( "Eigene Figuren", "Your own golfers" ) );
            const int         n = outfitCount( i ), o = characterOutfit( i );
            const bool        album = outfitReward( i, o ) >= 0;
            std::string       value = own ? L( "bearbeiten", "edit" )
                                      : !open ? L( "gesperrt", "locked" )
                                      : n > 1 ? outfitName( i, o, language() == LangE::DE )   // an album reward is marked beside (drawCharacterSide())
                                              : "";
            if ( open && st.m_playerChar[0] == i ) value = std::string( L( "gewählt", "chosen" ) ) + ( value.empty() ? "" : " · " + value );
            const int k = add( c.m_name, value,
                               [this, &st, i, open, n, o, own, builtin]( int d )
                               {
                                   if ( !open ) return;
                                   if ( d != 0 && own )   // left/right on an own golfer: the editor
                                   {
                                       openEditor( st, i - builtin );
                                       return;
                                   }
                                   if ( d != 0 && n > 1 )   // left/right: the outfit
                                   {
                                       const int next = nextOutfit( i, o, d );
                                       setCharacterOutfit( i, next );
                                       st.m_outfits[character( i ).m_id] = next;
                                       return;
                                   }
                                   st.m_playerChar[0] = i;
                                   st.m_character = i;
                               },
                               open && ( n > 1 || own ),
                               own ? L( "Links/Rechts: bearbeiten · Bestätigen: diese Figur spielen", "Left/right: edit · Confirm: play this golfer" )
                               : album
                                   ? L( "Album-Belohnung – Links/Rechts: Outfit wechseln · Bestätigen: diese Figur spielen",
                                        "Album reward – Left/right: change outfit · Confirm: play this character" )
                               : open && n > 1 ? L( "Links/Rechts: Outfit wechseln · Bestätigen: diese Figur spielen", "Left/right: change outfit · Confirm: play this character" )
                                               : "" );
            r[k].m_chip = c.m_shirt;
            r[k].m_id = i;
        }
        if ( customCount( st ) < CustomSlots )
        {
            if ( characterCount() == builtin ) head( L( "Eigene Figuren", "Your own golfers" ) );
            const int k = add( L( "+ Eigene Figur gestalten", "+ Design your own golfer" ), "", [this, &st]( int ) { openEditor( st, -1 ); } );
            r[k].m_center = true;
            r[k].m_hint = TextFormat( L( "Körper, Gesicht, Frisur, Kleidung und Werte – bis zu %d eigene Figuren.",
                                         "Body, face, hair, clothes and stats – up to %d golfers of your own." ),
                                      CustomSlots );
        }
        back();
        break;
    }
    case PageE::ALBUM: r = albumRows( env ); break;
    case PageE::EDITOR: r = editorRows( env, out ); break;
    case PageE::TOURNAMENT:
    case PageE::TRAINING:
    case PageE::CAREER:
    case PageE::TOURNEY_SETUP:
    case PageE::MATCH_SETUP:
    case PageE::STANDINGS:
    case PageE::PRIZES:
    case PageE::TRAINING_DONE: r = eventRows( env, out ); break;
    case PageE::COSY: r = cosyRows( env, out ); break;
    case PageE::DAILY: r = dailyRows( env, out ); break;
    case PageE::GHOSTS: r = ghostRows( env, out ); break;
    case PageE::STATS: r = statsRows( env ); break;
    case PageE::TOUR_FRIENDS: r = friendRows( env ); break;   // StoryPage.cpp
    case PageE::TERRACE: r = terraceRows( env, out ); break;
    case PageE::COMPANIONS: r = companionRows( env ); break;
    case PageE::OPT_ACCESS:
    case PageE::OPT_SAVE:
    case PageE::OPT_RESTORE: r = accessRows( env, out ); break;
    case PageE::OPT_FEASTS: r = feastRows( env, out ); break;
    case PageE::ABOUT:
    case PageE::LICENCE: r = aboutRows( env ); break;
    case PageE::OPTIONS:
    {
        add( L( "Hilfen & Regeln", "Assists & rules" ), "", [this]( int ) { push( PageE::OPT_ASSISTS ); } );
        add( L( "Anzeige & Sprache", "Display & language" ), "", [this]( int ) { push( PageE::OPT_DISPLAY ); } );
        add( L( "Ton", "Sound" ), "", [this]( int ) { push( PageE::OPT_SOUND ); } );
        add( L( "Steuerung", "Controls" ), "", [this]( int ) { push( PageE::OPT_CONTROLS ); } );
        add( L( "Barrierefreiheit", "Accessibility" ), "", [this]( int ) { push( PageE::OPT_ACCESS ); } );
        add( L( "Feste & Geburtstag", "Feasts & birthday" ), "", [this]( int ) { push( PageE::OPT_FEASTS ); } );
        if ( !env.m_inRound )   // restoring in the middle of a round would pull the ground from under it
            add( L( "Spielstand sichern", "Back up your game" ), "",
                 [this]( int )
                 {
                     m_savesStale = true;
                     m_saveNote.clear();
                     push( PageE::OPT_SAVE );
                 } );
        add( L( "Über das Spiel", "About the game" ), "", [this]( int ) { push( PageE::ABOUT ); } );
        for ( RowS &row : r ) row.m_center = true;
        back();
        break;
    }
    case PageE::OPT_ASSISTS:
    {
        add( L( "Schwierigkeit", "Difficulty" ), diffName[std::clamp( st.m_difficulty, 0, 2 )],
             [&]( int d )
             {
                 st.m_difficulty = cyc( st.m_difficulty, d, 3 );
                 st.m_assists = assistsFor( st.m_difficulty );
             },
             true,
             L( "Breite des Treffer-Fensters, Wind, Tempo – und die Hilfen darunter als Voreinstellung.",
                "Width of the accuracy window, wind, speed – and the assists below as a preset." ) );
        head( L( "Hilfen", "Assists" ) );
        add( L( "Schlägerwahl", "Club choice" ), onOff( a.m_autoClub ), [&]( int ) { a.m_autoClub = !a.m_autoClub; }, true,
             L( "Das Spiel schlägt den passenden Schläger vor.", "The game suggests the right club." ) );
        add( L( "Schlagart", "Shot type" ), onOff( a.m_autoShotType ), [&]( int ) { a.m_autoShotType = !a.m_autoShotType; }, true,
             L( "Chip, Putt und Co. je nach Lage.", "Chip, putt and so on, by the lie." ) );
        const char *pv[3] = { L( "aus", "off" ), L( "Landekreis", "landing circle" ), L( "voll", "full" ) };
        add( L( "Flugbahn-Vorschau", "Trajectory preview" ), pv[static_cast<int>( a.m_preview )],
             [&]( int d ) { a.m_preview = static_cast<PreviewE>( cyc( static_cast<int>( a.m_preview ), d, 3 ) ); }, true,
             L( "Zeigt, wo der Ball landet und ausrollt.", "Shows where the ball lands and rolls." ) );
        add( L( "Wind in der Vorschau", "Wind in the preview" ), onOff( a.m_windAim ), [&]( int ) { a.m_windAim = !a.m_windAim; }, true,
             L( "Die Vorschau rechnet den Wind mit ein.", "The preview takes the wind into account." ) );
        add( L( "Putt-Linie", "Putt line" ), onOff( a.m_puttLine ), [&]( int ) { a.m_puttLine = !a.m_puttLine; }, true,
             L( "Eine Hilfslinie für die ersten Meter des Putts.", "A guide for the first metres of a putt." ) );
        add( L( "Gefälle auf dem Grün", "Slope on the green" ), onOff( a.m_slopeGrid ), [&]( int ) { a.m_slopeGrid = !a.m_slopeGrid; }, true,
             L( "Pfeile zeigen bergab. Orange liegt höher als das Loch, Blau tiefer.", "Arrows point downhill. Orange lies higher than the hole, blue lower." ) );
        add( L( "Kraft-Marke", "Power mark" ), onOff( a.m_powerMark ), [&]( int ) { a.m_powerMark = !a.m_powerMark; }, true,
             L( "Eine Marke auf dem Balken für die passende Kraft, Wind und Gefälle eingerechnet.",
                "A mark on the meter for the right power, wind and slopes included." ) );
        add( L( "Zielpunkt beim Putten", "Putt aim point" ), onOff( a.m_puttAim ), [&]( int ) { a.m_puttAim = !a.m_puttAim; }, true,
             L( "Ein Ring mit Fähnchen auf dem Grün: dorthin zielen, und das Gefälle bringt den Ball bei der Kraft-Marke ins Loch. Die Fahnen-Taste zielt darauf.",
                "A ring with a pennant on the green: aim there and the slope takes the ball into the hole at the power mark. The pin key aims at it." ) );
        add( L( "Fahnen-Leuchtturm", "Pin beacon" ), onOff( a.m_pinBeacon ), [&]( int ) { a.m_pinBeacon = !a.m_pinBeacon; }, true,
             L( "Ein Lichtstrahl mit Fahne und Entfernung über dem Loch, auch hinter Bäumen und Hügeln.",
                "A light column with a flag and the distance over the hole, even behind trees and hills." ) );
        add( L( "Fahnen-Pfeil am Rand", "Pin edge arrow" ), onOff( a.m_edgeArrow ), [&]( int ) { a.m_edgeArrow = !a.m_edgeArrow; }, true,
             L( "Ein Pfeil am Bildrand zeigt, wohin du drehen musst, wenn die Fahne nicht im Bild ist.",
                "An arrow at the screen's edge shows where to turn when the pin is out of view." ) );
        add( L( "Hilfslinie zur Fahne", "Guide line to the pin" ), onOff( a.m_guideLine ), [&]( int ) { a.m_guideLine = !a.m_guideLine; }, true,
             L( "Eine gestrichelte Linie auf dem Boden vom Ball zur Fahne.", "A dashed line on the ground from the ball to the pin." ) );
        add( L( "Zielabweichung", "Aim offset" ), onOff( a.m_aimOffset ), [&]( int ) { a.m_aimOffset = !a.m_aimOffset; }, true,
             L( "Zeigt, wie weit dein Ziel links oder rechts an der Fahne vorbeigeht.", "Shows how far your aim passes left or right of the pin." ) );
        add( L( "Automatisch zielen", "Auto aim" ), onOff( a.m_autoAim ), [&]( int ) { a.m_autoAim = !a.m_autoAim; }, true,
             L( "Zielt zu Beginn auf die beste Linie, mit passendem Schläger.", "Starts aimed along the best line, with a fitting club." ) );
        add( L( "Zwei-Klick-Schwung", "Two-click swing" ), onOff( a.m_twoClick ), [&]( int ) { a.m_twoClick = !a.m_twoClick; }, true,
             L( "Nur die Kraft zählt; die Präzision läuft von selbst.", "Only the power counts; accuracy takes care of itself." ) );
        head( L( "Regeln", "Rules" ) );
        add( L( "Zurücknahmen (Mulligans)", "Mulligans" ), TextFormat( "%d", a.m_mulligans ), [&]( int d ) { a.m_mulligans = cyc( a.m_mulligans, d, 10 ); },
             true,
             L( "Wie oft pro Runde und Spieler der letzte Schlag zurückgenommen werden darf.",
                "How often per round and player the last shot may be taken back." ) );
        add( L( "Geschenkte Putts", "Gimmies" ), onOff( a.m_gimmies ), [&]( int ) { a.m_gimmies = !a.m_gimmies; }, true,
             L( "Putts innerhalb von 0,5 m werden gegeben, auch vom Gegner im Lochspiel. Aus: du lochst immer selbst ein.",
                "Putts inside 0.5 m are given, also by the rival in match play. Off: you always hole out yourself." ) );
        add( L( "Aufnehmen bei dreifachem Par", "Pick up at triple par" ), onOff( a.m_strokeLimit ), [&]( int ) { a.m_strokeLimit = !a.m_strokeLimit; },
             true, L( "Dann ist das Loch beendet – ganz ohne Schande.", "Then the hole is over – no shame in it." ) );
        back();
        break;
    }
    case PageE::OPT_DISPLAY:
    {
        add( L( "Sprache", "Language" ), L( "Deutsch", "English" ),
             [&]( int )
             {
                 st.m_language = 1 - st.m_language;
                 setLanguage( st.m_language == 1 ? LangE::EN : LangE::DE );
                 out.m_changed |= CH_LANGUAGE;
             },
             true );
        add( L( "Anzeige", "Display" ), st.m_hudStyle == 1 ? L( "Ausführlich", "Detailed" ) : L( "Schlank", "Slim" ), [&]( int ) { st.m_hudStyle = 1 - st.m_hudStyle; }, true,
             L( "Schlank: freie Sicht auf Figur und Landschaft. Ausführlich: die großen Tafeln.", "Slim: a free view of golfer and landscape. Detailed: the large panels." ) );
        add( L( "Vollbild", "Fullscreen" ), onOff( st.m_fullscreen ),
             [&]( int )
             {
                 st.m_fullscreen = !st.m_fullscreen;
                 out.m_changed |= CH_FULLSCREEN;
             },
             true, L( "Auch mit F11.", "Also with F11." ) );
        const char *gfx[3] = { L( "niedrig", "low" ), L( "mittel", "medium" ), L( "hoch", "high" ) };
        const std::string level = gfx[std::clamp( st.m_graphics, 0, 2 )];
        add( L( "Grafik", "Graphics" ), st.m_graphicsAuto ? std::string( L( "automatisch: ", "automatic: " ) ) + level : level,
             [&]( int d )
             {
                 const int at = cyc( st.m_graphicsAuto ? 0 : st.m_graphics + 1, d, 4 );   // automatic, low, medium, high
                 st.m_graphicsAuto = at == 0;
                 st.m_graphics = at == 0 ? graphicsGuess( glRendererName() ) : at - 1;
                 out.m_changed |= CH_GRAPHICS;
             },
             true,
             L( "Niedriger ist flüssiger. Automatisch: passend zum Gerät; ruckelt es, stellt sich das Spiel zum nächsten Loch zurück.",
                "Lower is smoother. Automatic: what suits the device; if it stutters, the game steps down at the next hole." ) );
        add( L( "Überflug am Lochbeginn", "Flyover at each hole" ), onOff( st.m_flyover ), [&]( int ) { st.m_flyover = !st.m_flyover; }, true,
             L( "Die Kamera fliegt vom Grün zurück zum Abschlag.", "The camera flies from the green back to the tee." ) );
        add( L( "Schönste Schläge", "Best shots" ), onOff( st.m_bestShots ), [&]( int ) { st.m_bestShots = !st.m_bestShots; }, true,
             L( "Nach der Runde zeigt die Scorekarte auf Wunsch ihre drei schönsten Schläge.", "After a round the scorecard offers its three best shots to watch." ) );
        {
            const char *const shows[] = { L( "Turniere", "Tournaments" ), L( "Immer", "Always" ), L( "Aus", "Off" ) };
            add( L( "Zuschauer", "Spectators" ), shows[std::clamp( st.m_crowd, 0, 2 )], [&]( int d ) { st.m_crowd = cyc( st.m_crowd, d, 3 ); }, true,
                 L( "Turniere: an den letzten Löchern von Turnieren und Lochspielen. Ein Ball bei ihnen bekommt einen freien Drop.",
                    "Tournaments: along the last holes of tournaments and matches. A ball among them gets a free drop." ) );
        }
        add( L( "Bildrate", "Frame rate" ), st.m_fpsCap == 30 ? "30" : st.m_fpsCap == 60 ? "60" : L( "automatisch", "automatic" ),
             [&]( int d )
             {
                 static const int caps[3] = { 0, 30, 60 };
                 const int        at = st.m_fpsCap == 30 ? 1 : st.m_fpsCap == 60 ? 2 : 0;
                 st.m_fpsCap = caps[cyc( at, d, 3 )];
                 out.m_changed |= CH_GRAPHICS;
             },
             true, L( "30 schont den Akku auf Telefonen; automatisch: was das Gerät gut schafft.",
                      "30 saves a phone's battery; automatic: what the device manages well." ) );
        add( L( "FPS anzeigen", "Show FPS" ), onOff( st.m_showFps ), [&]( int ) { st.m_showFps = !st.m_showFps; }, true );
        add( L( "Controller-Vibration", "Gamepad rumble" ), onOff( st.m_vibration ), [&]( int ) { st.m_vibration = !st.m_vibration; }, true,
             L( "Nur mit einem angeschlossenen Controller.", "Only with a connected gamepad." ) );
        back();
        break;
    }
    case PageE::OPT_SOUND:
    {
        const int v = add( L( "Lautstärke", "Volume" ), TextFormat( "%d %%", static_cast<int>( std::round( st.m_volume * 100.0f ) ) ),
                           [&]( int d )
                           {
                               st.m_volume = std::clamp( st.m_volume + 0.1f * ( d == 0 ? 1 : d ), 0.0f, 1.0f );
                               out.m_changed |= CH_VOLUME;
                           },
                           true );
        r[v].m_bar = st.m_volume;
        add( L( "Musik", "Music" ), onOff( st.m_music ),
             [&]( int )
             {
                 st.m_music = !st.m_music;
                 out.m_changed |= CH_VOLUME;
             },
             true );
        auto level = [&]( const char *label, float &vol, const char *hint )
        {
            const int k = add( label, TextFormat( "%d %%", static_cast<int>( std::round( vol * 100.0f ) ) ),
                               [&vol, &out]( int d )
                               {
                                   vol = std::clamp( vol + 0.1f * ( d == 0 ? 1 : d ), 0.0f, 1.0f );
                                   out.m_changed |= CH_VOLUME;
                               },
                               true, hint );
            r[k].m_bar = vol;
        };
        level( L( "Musik-Lautstärke", "Music volume" ), st.m_musicVolume, L( "Die Melodien auf dem Platz und im Menü.", "The tunes on the course and in the menu." ) );
        level( L( "Effekte", "Effects" ), st.m_effectsVolume, L( "Schläge, Aufsetzer, Applaus und Menü.", "Shots, bounces, applause and the menu." ) );
        level( L( "Umgebung", "Ambience" ), st.m_ambienceVolume, L( "Vögel, Wind und Wasser.", "Birds, wind and water." ) );
        add( L( "Stimmen", "Voices" ), onOff( st.m_voices ),
             [&]( int )
             {
                 st.m_voices = !st.m_voices;
                 out.m_changed |= CH_VOLUME;
             },
             true, L( "Die Ansagerin und die Golfer sprechen.", "The announcer and the golfers speak." ) );
        level( L( "Stimmen-Lautstärke", "Voice volume" ), st.m_voiceVolume, L( "Ansagerin und Golfer.", "The announcer and the golfers." ) );
        add( L( "Musik-Quelle", "Music source" ), st.m_musicSynth ? L( "Synthese", "Synthesized" ) : L( "Komponiert", "Composed" ),
             [&]( int )
             {
                 st.m_musicSynth = !st.m_musicSynth;
                 out.m_changed |= CH_VOLUME;
             },
             true, L( "Komponierte Stücke oder die Klangsynthese des Spiels.", "Composed pieces or the game's own synthesized score." ) );
        back();
        break;
    }
    case PageE::OPT_CONTROLS:
    {
        const char *modes[3] = { L( "drei Klicks", "three clicks" ), L( "Ziehen", "drag" ), L( "Ziehen mit links", "drag, left stick" ) };
        const char *modeHints[3] = { L( "Klicken für Start, Kraft und Treffpunkt.", "Click for the start, the power and the impact." ),
                                     L( "Rechter Stick, linke Maustaste oder Finger auf „Ziehen“: zurückziehen, ruhig durchschwingen. Langsam zurück bricht ab.",
                                        "Right stick, left mouse button or a finger on \"Drag\": pull it back, swing through calmly. Slowly back cancels." ),
                                     L( "Der linke Stick schwingt, der rechte zielt. Finger und Maus wie bei „Ziehen“.", "The left stick swings, the right one aims. Finger and mouse as with \"drag\"." ) };
        const int   mode = std::clamp( st.m_swingMode, 0, 2 );
        add( L( "Schwung", "Swing" ), modes[mode], [&st]( int d ) { st.m_swingMode = cyc( st.m_swingMode, d, 3 ); }, true, modeHints[mode] );
        const char *feels[3] = { L( "voll", "full" ), L( "sanft", "gentle" ), L( "aus", "off" ) };
        const char *feelHints[3] = { L( "Der Treffer: ein Wimpernschlag Innehalten, Funken, satter Klang, Vibration.", "The strike: a split-second pause, sparks, a full sound, rumble." ),
                                     L( "Klang und ein paar Funken; das Bild hält nicht an und wackelt nicht.", "Sound and a few sparks; the picture neither pauses nor shakes." ),
                                     L( "Nur der einfache Schlagklang.", "Just the plain sound of the shot." ) };
        const int   feel = std::clamp( st.m_swingImpact, 0, 2 );
        add( L( "Schlagwirkung", "Impact feel" ), feels[feel], [&st]( int d ) { st.m_swingImpact = cyc( st.m_swingImpact, d, 3 ); }, true, feelHints[feel] );
        head( L( "Tasten", "Buttons" ) );
        for ( int i = 0; i < static_cast<int>( ActionE::COUNT ); ++i )
        {
            const ActionE act = static_cast<ActionE>( i );
            std::string   val = m_capture == i ? L( "Taste drücken …", "Press a key …" ) : keyName( st.m_bind.m_key[i] );
            if ( m_capture != i && st.m_bind.m_pad[i] > 0 ) val += "  ·  " + padName( st.m_bind.m_pad[i] );
            const int row = add( actionName( act ), val,
                                 [this, i]( int )
                                 {
                                     m_capture = i;
                                     m_notice.clear();
                                     while ( GetKeyPressed() != 0 ) {}   // the Enter that opened it
                                 } );
            r[row].m_hint = m_capture == i ? L( "Taste oder Pad-Knopf drücken · Esc bricht ab", "Press a key or a pad button · Esc cancels" )
                            : !m_notice.empty() ? m_notice
                                                : L( "Eingabe: neu belegen (Tastatur oder Gamepad, je nachdem was du drückst).", "Enter: rebind (keyboard or gamepad, whatever you press)." );
        }
        const int rd = add( L( "Standard wiederherstellen", "Restore defaults" ), "",
                            [this, &st]( int )
                            {
                                st.m_bind = defaultBindings();
                                m_notice = L( "Standard-Belegung wiederhergestellt.", "Default bindings restored." );
                            } );
        r[rd].m_center = true;
        r[rd].m_hint = st.m_swingMode == 0 ? L( "Fest: W A S D Treffpunkt, F11 Vollbild, F12 Foto, Esc/Eingabe im Menü, Maus.", "Fixed: W A S D impact point, F11 fullscreen, F12 photo, Esc/Enter in menus, mouse." )
                                            : L( "Fest: W A S D oder „Überspringen“ + Stick Treffpunkt, F11 Vollbild, F12 Foto.", "Fixed: W A S D or \"Skip\" + stick impact point, F11 fullscreen, F12 photo." );
        back();
        break;
    }
    case PageE::PAUSE:
    {
        add( L( "Weiterspielen", "Resume" ), "", [&]( int ) { out.m_event = MenuEventE::RESUME; } );
        add( L( "Scorekarte", "Scorecard" ), "", [this]( int ) { push( PageE::CARD ); } );
        const int t = add( TextFormat( L( "Schlag zurücknehmen (%d)", "Take the shot back (%d)" ), env.m_mulligansLeft ), "",
                           [&]( int )
                           {
                               if ( env.m_canTakeBack ) out.m_event = MenuEventE::TAKE_BACK;
                           } );
        r[t].m_selectable = env.m_canTakeBack;
        r[t].m_hint = L( "Der Ball liegt wieder, wo er vor dem Schlag lag.", "The ball goes back to where it lay before the shot." );
        const int ph = add( L( "Fotomodus", "Photo mode" ), "", [&]( int ) { out.m_event = MenuEventE::PHOTO_MODE; } );
        r[ph].m_hint = L( "Filter, Rahmen, eine Pose – die Fotos hängen danach an der Pinnwand im Clubhaus.",
                          "Filters, frames, a pose – the photos go up on the clubhouse's notice board." );
        add( L( "So wird gespielt", "How to play" ), "", [this]( int ) { push( PageE::TUTORIAL ); } );
        add( L( "Optionen", "Options" ), "", [this]( int ) { push( PageE::OPTIONS ); } );
        if ( st.m_practice ) add( L( "Loch neu beginnen", "Restart the hole" ), "", [&]( int ) { out.m_event = MenuEventE::RESTART_HOLE; } );
        add( m_confirmQuit ? L( "Wirklich? Nochmal wählen", "Really? Choose again" ) : L( "Zum Hauptmenü", "Back to the main menu" ), "",
             [&]( int )
             {
                 if ( m_confirmQuit ) out.m_event = MenuEventE::QUIT_TO_MENU;
                 else m_confirmQuit = true;
             } );
        for ( RowS &row : r ) row.m_center = true;
        break;
    }
    default: break;
    }
    return r;
}

std::vector<std::string> Menu::rowTexts( const MenuEnvS &env )
{
    std::vector<std::string> out;
    MenuOutS                 none;
    if ( isOpen() )
        for ( const RowS &r : rows( env, none ) ) out.push_back( r.m_label + ( r.m_value.empty() ? "" : ": " + r.m_value ) );
    return out;
}

Rectangle Menu::listArea( const MenuEnvS &env ) const
{
    (void)env;
    const float W = Ui::viewW(), H = Ui::viewH();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    switch ( page() )
    {
    case PageE::MAIN: return touchFit( { W - S( 36 ) - S( 450 ), S( 140 ), S( 450 ), std::min( S( MainRows * 48 + 28 ), H - S( 168 ) ) } );   // right: the clubhouse on the left
    case PageE::COSY: return cosyListArea();
    case PageE::DAILY: return dailyListArea();
    case PageE::GHOSTS: return ghostListArea();
    case PageE::STATS: return statsListArea();
    case PageE::TOUR_FRIENDS: return friendListArea();
    case PageE::TERRACE:
    case PageE::COMPANIONS: return terraceListArea();
    case PageE::SETUP: return touchFit( { x0, S( 40 ), S( 560 ), H - S( 120 ) } );
    case PageE::CHARACTERS: return touchFit( { x0, S( 40 ), S( 420 ), H - S( 120 ) } );
    case PageE::EDITOR: return touchFit( { x0 + cw - S( 540 ), S( 30 ), S( 540 ), H - S( 100 ) } );   // on the right: the golfer on the left
    case PageE::ALBUM: return touchFit( { x0, S( 100 ), S( 470 ), H - S( 180 ) } );
    case PageE::OPTIONS: return touchFit( { W * 0.5f - S( 260 ), S( 150 ), S( 520 ), std::min( S( 9 * 52 + 28 ), H - S( 170 ) ) } );
    case PageE::OPT_ACCESS:
    case PageE::OPT_SAVE:
    case PageE::OPT_RESTORE: return accessListArea();
    case PageE::OPT_FEASTS: return feastListArea();
    case PageE::ABOUT:
    case PageE::LICENCE: return aboutListArea();
    case PageE::OPT_ASSISTS: return touchFit( { W * 0.5f - S( 410 ), S( 30 ), S( 820 ), H - S( 120 ) } );
    case PageE::OPT_DISPLAY: return touchFit( { W * 0.5f - S( 340 ), S( 120 ), S( 680 ), std::min( S( 10 * 52 + 28 ), H - S( 120 + 48 ) ) } );
    case PageE::OPT_SOUND: return touchFit( { W * 0.5f - S( 340 ), S( 140 ), S( 680 ), S( 6 * 52 + 28 ) } );
    case PageE::OPT_CONTROLS:
    {
        const float x = std::max( W * 0.5f - S( 460 ), touchGutter() );   // beside the back button: the first row is one to tap
        return touchFit( { x, S( 50 ), std::min( S( 920 ), W - S( 20 ) - x ), std::min( S( 14 * 44 + 28 ), H - S( 140 ) ) } );
    }
    case PageE::PAUSE: return touchFit( { W * 0.5f - S( 300 ), S( 182 ), S( 600 ), std::min( S( 8 * 52 + 28 ), H - S( 230 ) ) } );   // the heading above stands clear of the wind panel
    default: return isEventPage( page() ) ? eventListArea() : Rectangle{ 0, 0, 0, 0 };
    }
}

bool Menu::rowsTappable() const
{
    return page() == PageE::EDITOR_NAME || listArea( MenuEnvS{} ).width > 0.0f;   // the name page's keys take taps too
}

float Menu::rowHeight() const
{
    const float base = rowBase();
    return m_touchUi ? touchRowHeight( base, Ui::viewH(), screenDpi() ) : base;   // a finger wants about 8 mm
}

void Menu::touchBegin( const MenuEnvS &env )
{
    m_touchUi = env.m_touch;
    touchGutter() = env.m_touch ? Touch::menuGutter( screenDpi() ) : 0.0f;
}

Rectangle Menu::touchFit( Rectangle r ) const
{
    // Bigger rows on a touch screen: the page's list grows with them (down; a list at the bottom of the screen up), as far as
    // the screen allows; what does not fit scrolls under the finger.
    if ( !m_touchUi || r.width <= 0.0f ) return r;
    const float base = rowBase(), now = rowHeight();
    if ( now <= base ) return r;
    const float H = Ui::viewH();
    const float want = ( r.height - S( 28 ) ) * now / base + S( 28 );
    if ( r.y + r.height > H - S( 100 ) && r.height < S( 200 ) )   // anchored at the bottom: the prize-giving's and the drill result's buttons
    {
        const float bottom = std::max( r.y + r.height, H - S( 16 ) );
        r.height = want;
        r.y = bottom - want;
        return r;
    }
    const float room = std::max( now + S( 28 ), H - ( page() == PageE::MAIN ? S( 16 ) : S( 80 ) ) - r.y );
    r.height = std::max( r.height, std::min( want, room ) );
    return r;
}

float Menu::rowBase() const
{
    const PageE pg = page();
    if ( pg == PageE::OPT_DISPLAY ) return std::min( S( 52 ), ( Ui::viewH() - S( 120 + 28 + 48 ) ) / 10.0f );   // ten rows above the foot's line
    return pg == PageE::OPT_ASSISTS || pg == PageE::OPT_CONTROLS || pg == PageE::ALBUM || pg == PageE::CAREER || pg == PageE::STANDINGS ||
                   pg == PageE::TRAINING || pg == PageE::EDITOR || pg == PageE::COSY || pg == PageE::STATS || pg == PageE::TERRACE || pg == PageE::COMPANIONS || pg == PageE::GHOSTS || pg == PageE::TOUR_FRIENDS || pg == PageE::ABOUT
               ? S( 44 )
               : pg == PageE::MAIN ? std::min( S( 48 ), ( Ui::viewH() - S( 196 ) ) / MainRows ) : S( 52 );   // the main menu's rows fit
}

bool Menu::listUpdate( const MenuEnvS &env, std::vector<RowS> &rs, Rectangle area, float rowH, MenuOutS &out )
{
    const int pg = static_cast<int>( page() );
    const int n = static_cast<int>( rs.size() );
    if ( n == 0 ) return false;
    int &sel = m_sel[pg];
    int &scroll = m_scroll[pg];
    const int visible = std::max( 1, static_cast<int>( ( area.height - S( 28 ) ) / rowH + 0.02f ) );
    sel = std::clamp( sel, 0, n - 1 );
    auto ok = [&]( int i ) { return i >= 0 && i < n && rs[i].m_selectable; };
    if ( !ok( sel ) )
        for ( int i = 0; i < n; ++i )
            if ( ok( i ) )
            {
                sel = i;
                break;
            }
    auto move = [&]( int dir )
    {
        for ( int k = 1; k <= n; ++k )
        {
            const int i = ( ( sel + dir * k ) % n + n ) % n;
            if ( ok( i ) )
            {
                sel = i;
                out.m_moved = true;
                return;
            }
        }
    };
    const InputS &in = *env.m_in;
    if ( in.pressed( ActionE::CLUB_UP ) ) move( -1 );
    if ( in.pressed( ActionE::CLUB_DOWN ) ) move( 1 );
    const Vector2 mp = Ui::mouse();
    // The finger (touch layer on: the mouse is a finger): a drag past a threshold scrolls the list a row for each row's height
    // it moves, and the selection follows the view; a touch that stays put is a tap and acts when the finger lifts.
    const bool touch = env.m_touch;
    const bool down = IsMouseButtonPressed( MOUSE_BUTTON_LEFT );
    bool       tap = false;
    if ( touch )
    {
        tap = m_finger.step( down, IsMouseButtonDown( MOUSE_BUTTON_LEFT ), IsMouseButtonReleased( MOUSE_BUTTON_LEFT ), mp.y, CheckCollisionPointRec( mp, area ),
                             TouchSlopMm * screenDpi() / 25.4f, rowH, n, visible, scroll );
        if ( m_finger.m_drag && ( sel < scroll || sel >= scroll + visible ) )   // the selection follows the view
        {
            const int dir = sel < scroll ? 1 : -1;
            for ( int i = sel < scroll ? scroll : scroll + visible - 1; i >= scroll && i < scroll + visible; i += dir )
                if ( ok( i ) )
                {
                    sel = i;
                    break;
                }
        }
    }
    if ( scroll > sel ) scroll = sel;
    if ( sel >= scroll + visible ) scroll = sel - visible + 1;
    scroll = std::clamp( scroll, 0, std::max( 0, n - visible ) );
    // The mouse: hovering selects, a click acts; the arrows' halves step.
    const bool moved = std::fabs( mp.x - m_mouse.x ) + std::fabs( mp.y - m_mouse.y ) > 1.0f;
    m_mouse = mp;
    const bool click = touch ? tap : down;
    int        hovered = -1;
    for ( int i = scroll; i < std::min( n, scroll + visible ); ++i )
    {
        const Rectangle rr = { area.x + S( 12 ), area.y + S( 14 ) + ( i - scroll ) * rowH, area.width - S( 24 ), rowH - S( 4 ) };
        if ( CheckCollisionPointRec( mp, rr ) && rs[i].m_selectable ) hovered = i;
    }
    if ( hovered >= 0 && ( touch ? ( down || tap ) : ( moved || click ) ) )
    {
        if ( sel != hovered ) out.m_moved = true;
        sel = hovered;
    }
    int act = -2, idx = sel;
    if ( click )
    {
        if ( hovered >= 0 )
        {
            idx = hovered;
            act = 0;
            if ( rs[idx].m_arrows )
            {
                const float vw = env.m_ui->width( rs[idx].m_value, S( 24 ) );
                const float right = area.x + area.width - S( 24 );
                if ( mp.x < right - vw - S( 4 ) && mp.x > right - vw - S( touch ? 100 : 60 ) ) act = -1;
                else if ( mp.x >= right - vw * 0.5f ) act = 1;
            }
        }
    }
    else if ( in.pressed( ActionE::AIM_LEFT ) && rs[sel].m_arrows ) act = -1;
    else if ( in.pressed( ActionE::AIM_RIGHT ) && rs[sel].m_arrows ) act = 1;
    else if ( in.pressed( ActionE::SWING ) ) act = 0;
    if ( act != -2 && ok( idx ) && rs[idx].m_act )
    {
        rs[idx].m_act( act );
        out.m_chosen = true;
        return true;
    }
    return false;
}

bool Menu::captureUpdate( const MenuEnvS &env, MenuOutS &out )
{
    SettingsS &st = *env.m_settings;
    auto       done = [&]( const std::string &what )
    {
        m_notice = what;
        m_capture = -1;
        out.m_chosen = true;
    };
    if ( IsKeyPressed( KEY_ESCAPE ) )
    {
        while ( GetKeyPressed() != 0 ) {}
        done( L( "Abgebrochen.", "Cancelled." ) );
        return true;
    }
    const ActionE act = static_cast<ActionE>( m_capture );
    for ( int k = GetKeyPressed(); k != 0; k = GetKeyPressed() )
    {
        const int old = st.m_bind.m_key[m_capture];
        int       other = -1;
        for ( int i = 0; i < static_cast<int>( ActionE::COUNT ); ++i )
            if ( i != m_capture && st.m_bind.m_key[i] == k ) other = i;
        if ( !bindKey( st.m_bind, act, k ) )
        {
            m_notice = L( "Diese Taste ist fest vergeben.", "That key is reserved." );
            continue;
        }
        done( other >= 0 ? std::string( L( "Getauscht mit: ", "Swapped with: " ) ) + actionName( static_cast<ActionE>( other ) ) + " (" + keyName( old ) + ")"
                         : std::string( L( "Belegt: ", "Bound: " ) ) + keyName( k ) );
        return true;
    }
    for ( int p = 0; p < 4; ++p )
    {
        if ( !IsGamepadAvailable( p ) ) continue;
        for ( int b = 1; b <= GAMEPAD_BUTTON_RIGHT_THUMB; ++b )
            if ( IsGamepadButtonPressed( p, b ) )
            {
                int other = -1;
                for ( int i = 0; i < static_cast<int>( ActionE::COUNT ); ++i )
                    if ( i != m_capture && st.m_bind.m_pad[i] == b ) other = i;
                bindPad( st.m_bind, act, b );
                done( other >= 0 ? std::string( L( "Getauscht mit: ", "Swapped with: " ) ) + actionName( static_cast<ActionE>( other ) )
                                 : std::string( L( "Belegt: ", "Bound: " ) ) + padName( b ) );
                return true;
            }
    }
    return true;
}

MenuOutS Menu::update( const MenuEnvS &env )
{
    MenuOutS out;
    touchBegin( env );
    if ( m_stack.empty() ) return out;
    if ( m_capture >= 0 && page() == PageE::OPT_CONTROLS && captureUpdate( env, out ) ) return out;
    m_capture = -1;
    m_pageTime += 1.0f / 60.0f;
    const InputS &in = *env.m_in;
    const PageE   pg = page();
    if ( pg == PageE::TITLE )
    {
        if ( m_pageTime > 0.4f && in.pressed( ActionE::SWING ) )
        {
            open( PageE::MAIN );
            out.m_chosen = true;
        }
        return out;
    }
    if ( pg == PageE::TUTORIAL )
    {
        if ( in.pressed( ActionE::SWING ) && m_pageTime > 0.2f )
        {
            out.m_chosen = true;
            if ( ++m_tutorial >= 4 )
            {
                env.m_settings->m_tutorialSeen = true;
                achievementUnlock( "good_listener" );
                pop();
            }
            m_pageTime = 0.0f;
        }
        else if ( in.pressed( ActionE::BACK ) || in.pressed( ActionE::PAUSE ) )
        {
            env.m_settings->m_tutorialSeen = true;
            pop();
        }
        if ( m_stack.empty() ) out.m_event = MenuEventE::RESUME;
        return out;
    }
    if ( pg == PageE::EDITOR )
    {
        editorUpdate( env, out );
        return out;
    }
    if ( pg == PageE::EDITOR_NAME )
    {
        nameUpdate( env, out );
        return out;
    }
    if ( pg == PageE::CLUBHOUSE )
    {
        if ( m_pageTime > 0.2f && ( in.pressed( ActionE::SWING ) || in.pressed( ActionE::BACK ) || IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) ) )
        {
            pop();
            out.m_chosen = true;
        }
        return out;
    }
    if ( pg == PageE::CARD )
    {
        if ( m_pageTime > 0.2f && ( in.pressed( ActionE::SWING ) || in.pressed( ActionE::BACK ) ) )
        {
            pop();
            out.m_chosen = true;
        }
        return out;
    }
    if ( pg == PageE::ALBUM )
    {
        // Left and right turn the sticker book's pages; past its last page the achievements, before its first the
        // records (and back into the book from there). Tab (shot type) goes to the next tab at once.
        int tab = m_tab;
        if ( in.pressed( ActionE::SHOT_TYPE ) ) tab = ( m_tab + 1 ) % 3;
        else if ( m_tab != 0 && in.pressed( ActionE::AIM_LEFT ) ) tab = m_tab - 1;
        else if ( m_tab != 0 && in.pressed( ActionE::AIM_RIGHT ) ) tab = ( m_tab + 1 ) % 3;
        if ( tab == 0 && m_tab != 0 ) openStickerBook( *env.m_settings, m_tab == 1 && !in.pressed( ActionE::SHOT_TYPE ) ? stickerPageCount() : 0 );
        if ( m_tab == 0 && tab != 0 && m_book < stickerPageCount() )
            for ( int s : stickerPageArrivals( m_book ) ) stickerMarkStuck( stickerPage( m_book ).m_stickers[static_cast<size_t>( s )].m_id );
        if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
        {
            const float W = Ui::viewW();
            for ( int t = 0; t < 3; ++t )
            {
                const Rectangle tr = { W * 0.5f - S( 390 ) + t * S( 264 ), S( 22 ), S( 252 ), S( 56 ) };
                if ( CheckCollisionPointRec( Ui::mouse(), tr ) && t != m_tab )
                {
                    tab = t;
                    if ( t == 0 ) openStickerBook( *env.m_settings );
                }
            }
        }
        if ( tab != m_tab )
        {
            m_tab = tab;
            m_sel[static_cast<int>( PageE::ALBUM )] = 0;
            m_scroll[static_cast<int>( PageE::ALBUM )] = 0;
            out.sound( static_cast<int>( SoundE::PAGE_TURN ) );
            return out;
        }
        if ( m_tab == 0 )
        {
            const int before = m_tab;
            bookUpdate( env, out );
            if ( m_tab != before ) return out;   // turned past the book's end
            if ( in.pressed( ActionE::BACK ) ) pop();
            if ( m_stack.empty() && out.m_event == MenuEventE::NONE ) out.m_event = MenuEventE::RESUME;
            return out;
        }
        if ( m_tab == 2 )
        {
            SettingsS &st = *env.m_settings;
            if ( in.pressed( ActionE::CLUB_UP ) ) st.m_course = cyc( st.m_course, -1, std::max( 1, courseCount() ) ), out.m_moved = true;
            if ( in.pressed( ActionE::CLUB_DOWN ) ) st.m_course = cyc( st.m_course, 1, std::max( 1, courseCount() ) ), out.m_moved = true;
            if ( env.m_touch && IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
            {
                float cw = 0.0f, x0 = 0.0f;
                pageSpan( Ui::viewW(), x0, cw );
                if ( CheckCollisionPointRec( Ui::mouse(), { x0, S( 100 ), cw * 0.5f, S( 80 ) } ) )
                    st.m_course = cyc( st.m_course, 1, std::max( 1, courseCount() ) ), out.m_moved = true;
                else if ( CheckCollisionPointRec( Ui::mouse(), { x0 + cw * 0.5f, S( 100 ), cw * 0.5f, Ui::viewH() - S( 180 ) } ) )
                    push( PageE::STATS );   // the statistics' half: all of it, per course
            }
            if ( in.pressed( ActionE::BACK ) ) pop();
            else if ( in.pressed( ActionE::SWING ) ) push( PageE::STATS );
            return out;
        }
    }
    if ( pg == PageE::DAILY && dailyTap() ) out.m_moved = true;   // a field of the week
    std::vector<RowS> rs = rows( env, out );
    if ( !rs.empty() ) listUpdate( env, rs, listArea( env ), rowHeight(), out );
    if ( in.pressed( ActionE::BACK ) && !m_stack.empty() && out.m_event == MenuEventE::NONE )
    {
        if ( pg == PageE::MAIN ) m_sel[static_cast<int>( PageE::MAIN )] = std::max( 0, static_cast<int>( rs.size() ) - 1 );   // "Beenden"
        else if ( pg == PageE::PAUSE ) out.m_event = MenuEventE::RESUME;
        else pop();
    }
    if ( m_stack.empty() && out.m_event == MenuEventE::NONE ) out.m_event = MenuEventE::RESUME;
    return out;
}

}   // namespace evergreen
