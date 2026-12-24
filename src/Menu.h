/**
 * @file Menu.h
 * @brief The menu pages: title, main menu, play setup (course, length, players, difficulty), characters, album with
 *        achievements and records, options (assists and rules, display, sound, controls), pause, the scorecard, the
 *        how-to cards, and the "coming soon" stubs. Soft rounded panels; keyboard, gamepad and mouse (big hit areas).
 *
 * The menu changes the settings directly and tells the game what to do through a MenuOutS (start a round, resume,
 * quit ...). Pages are a stack: a page pushes another, Back pops; an empty stack ends the menu (MenuEventE::RESUME).
 * `--page NAME` shows one page for screenshots (pageFromName()).
 *
 * @author Rene Weller
 */
#pragma once

#include "CharacterEditor.h"
#include "Config.h"
#include "Input.h"
#include "Round.h"
#include "Ui.h"

#include "SaveBackup.h"
#include "Terrace.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

namespace evergreen
{

/** @brief The pages. */
enum class PageE : int
{
    TITLE,         ///< the logo, "press a key"
    MAIN,          ///< the main menu
    SETUP,         ///< play setup
    TOURNAMENT,    ///< the competitions' hub: the Evergreen Tour, a tournament, match play
    TRAINING,      ///< the drills and challenges
    CHARACTERS,    ///< the golfers with their stats (3D preview behind)
    ALBUM,         ///< tabs: collection, achievements, records and statistics
    OPTIONS,       ///< hub of the option pages
    OPT_ASSISTS,   ///< difficulty, every assist, the rules (mulligans, gimmies, stroke limit)
    OPT_DISPLAY,   ///< language, fullscreen, graphics, FPS, colours, rumble
    OPT_SOUND,     ///< volume, music
    OPT_CONTROLS,  ///< the bindings (rebindable)
    PAUSE,         ///< the pause menu in a round
    CARD,          ///< the scorecard shown from the pause menu
    TUTORIAL,      ///< the how-to cards
    CAREER,        ///< the Evergreen Tour: the season's events, the next one, the unlocks
    TOURNEY_SETUP, ///< a tournament: course, length, rounds, the field's strength
    MATCH_SETUP,   ///< match play: course, length, the rival
    STANDINGS,     ///< the tour's points table
    PRIZES,        ///< the prize-giving after a tournament or a match
    TRAINING_DONE, ///< a drill's result
    EDITOR,        ///< "Eigene Figur": a custom golfer's choices, the live preview beside them (MenuEditor.cpp)
    EDITOR_NAME,   ///< the custom golfer's name: an on-screen letter picker, typing works too
    COSY,          ///< "Gemütlich spielen": minigolf, the walk, the target games (MenuCosy.cpp)
    CLUBHOUSE,     ///< the clubhouse's notice board up close: the notes, the polaroids, the trophy shelf (MenuStickers.cpp)
    DAILY,         ///< "Tagesrunde": a day's hole, its best, the weekly cup, the streak (MenuDaily.cpp)
    STATS,         ///< "Statistik": per course and overall, the medals (MenuStats.cpp)
    OPT_ACCESS,    ///< accessibility: colours, text size, the touch controls' side (MenuAccess.cpp)
    OPT_SAVE,      ///< back up and restore the save (MenuAccess.cpp)
    OPT_RESTORE,   ///< the question before restoring
    TERRACE,       ///< "Terrasse einrichten": a place, a piece, turned; seen at once (MenuTerrace.cpp)
    COMPANIONS,    ///< "Begleiter": their hearts and tricks, shown on the terrace (MenuTerrace.cpp)
    GHOSTS,        ///< "Geister von Freunden": sending and playing ghosts (MenuGhosts.cpp)
    OPT_FEASTS,    ///< the feasts through the year, Christmas time, the birthday (MenuFeasts.cpp)
    TOUR_FRIENDS,  ///< "Freunde auf der Tour": the rivals' stories (StoryPage.cpp)
    ABOUT,         ///< "Über das Spiel": version, credits, the log's folder (MenuAbout.cpp)
    LICENCE,       ///< one licence's text, page by page
    COUNT          ///< how many
};

/** @brief A work of others in the game (assets/licenses/licenses.txt). */
struct LicenceS
{
    std::string              m_name, m_licence;   ///< the work, its licence's name
    std::string              m_de, m_en;          ///< what it does in the game
    std::vector<std::string> m_text;              ///< the licence, line by line
};

/** @return the works of others in the game, read once (MenuAbout.cpp) */
const std::vector<LicenceS> &licences();

/** @brief What the menu asks the game to do. */
enum class MenuEventE : int
{
    NONE,
    START_ROUND,      ///< play setup is confirmed: the settings say what
    START_TUTORIAL,   ///< a short practice round with the how-to cards
    RESUME,           ///< the pause menu ends
    TAKE_BACK,        ///< a mulligan
    PHOTO_MODE,       ///< the photo mode (the pause menu's row)
    RESTART_HOLE,     ///< practice: the hole again
    QUIT_TO_MENU,     ///< leave the round
    QUIT_GAME,        ///< leave the program
    START_COSY        ///< a cosy mode (Cosy.h: cosyRequest() said which)
};

/** @brief What changed in the settings (bits of MenuOutS::m_changed). */
enum ChangedE : unsigned
{
    CH_LANGUAGE = 1,
    CH_GRAPHICS = 2,
    CH_VOLUME = 4,
    CH_FULLSCREEN = 8,
    CH_COURSE = 16,     ///< the course or the tee time: the backdrop is rebuilt
    CH_COLORBLIND = 32,
    CH_RESTORED = 64    ///< a backup was restored: everything kept from the settings is read again
};

/** @brief The menu's answer for a frame. */
struct MenuOutS
{
    MenuEventE m_event = MenuEventE::NONE;   ///< what to do
    unsigned   m_changed = 0;                ///< ChangedE bits
    bool       m_moved = false;              ///< a selection moved (a soft sound)
    bool       m_chosen = false;             ///< something was chosen (a click sound)
    int        m_sounds[3] = { -1, -1, -1 }; ///< more sounds to play (SoundE as int, -1 none): the sticker book's

    /**
     * @brief Asks for a sound.
     * @param[in] sound  SoundE as int
     */
    void sound( int sound )
    {
        for ( int &s : m_sounds )
            if ( s < 0 )
            {
                s = sound;
                return;
            }
    }
};

/** @brief What the menu needs to know of the game. */
struct MenuEnvS
{
    SettingsS       *m_settings = nullptr;   ///< settings (changed by the menu)
    const Ui        *m_ui = nullptr;         ///< text and panels
    const InputS    *m_in = nullptr;         ///< this frame's input
    const RoundS    *m_round = nullptr;      ///< the round (the scorecard page)
    const Texture2D *m_minimap = nullptr;    ///< the first hole of the chosen course from above
    const Texture2D *m_photos = nullptr;     ///< the clubhouse's polaroids (the newest first), for its page
    int              m_photoCount = 0;       ///< ... how many
    bool             m_inRound = false;      ///< the menu is a pause menu
    bool             m_touch = false;        ///< played by touch (the hints say tap)
    bool             m_canTakeBack = false;  ///< a mulligan is possible now
    int              m_mulligansLeft = 0;    ///< the player's take-backs left
    float            m_time = 0.0f;          ///< seconds (animation)
};

/**
 * @param[in] name  "title", "main", "setup", "setup4", "tournament", "training", "characters", "album", "stickers",
 *                  "rewards", "achievements", "records", "clubhouse", "options", "assists", "display", "sound", "controls", "pause", "card", "tutorial",
 *                  "career", "tourney", "match", "standings", "prizes", "prizesmatch", "trainingdone" (the result pages
 *                  get sample results), "daily", "stats", "statscourse", "terrace", "companions"
 * @param[out] tab  the album tab (0 collection, 1 achievements, 2 records) for the album pages
 * @return the page, or PageE::COUNT when the name is unknown
 */
PageE pageFromName( const std::string &name, int *tab );

/** @brief Waits for the daily page's hole and its picture, which are made in the background (the --page screenshots). */
void dailyPageFinish();

/**
 * @brief A finger on a scrolling list: a drag scrolls it a row for each row's height the finger moves; a touch that stays
 *        put is a tap, which acts when the finger lifts (the mouse acts at once; see Menu::listUpdate()).
 */
struct FingerListS
{
    bool  m_on = false;     ///< went down on the list and is still down
    bool  m_drag = false;   ///< has moved past the slop: it scrolls
    float m_y = 0.0f;       ///< where it went down (pixels)
    int   m_first = 0;      ///< the list's first row then

    /**
     * @param[in] start    the first row when the finger went down
     * @param[in] dy       how far the finger has moved down the screen (pixels; up is negative)
     * @param[in] rowH     a row's height (pixels)
     * @param[in] rows     the number of rows
     * @param[in] visible  how many are visible
     * @return the first visible row after the drag: the list follows the finger
     */
    static int scrolled( int start, float dy, float rowH, int rows, int visible )
    {
        return std::clamp( start - static_cast<int>( std::lround( dy / rowH ) ), 0, std::max( 0, rows - visible ) );
    }

    /**
     * @brief One frame of the finger.
     * @param[in]     pressed  the finger went down this frame
     * @param[in]     held     it is down
     * @param[in]     released it lifted this frame
     * @param[in]     y        where it is (pixels)
     * @param[in]     inside   where it went down is on the list (only read when it pressed)
     * @param[in]     slop     how far it moves before it scrolls instead of tapping (pixels)
     * @param[in]     rowH     a row's height (pixels)
     * @param[in]     rows     the number of rows
     * @param[in]     visible  how many are visible
     * @param[in,out] first    the list's first visible row
     * @return a tap completed this frame
     */
    bool step( bool pressed, bool held, bool released, float y, bool inside, float slop, float rowH, int rows, int visible, int &first )
    {
        if ( pressed )
        {
            m_on = inside;
            m_drag = false;
            m_y = y;
            m_first = first;
        }
        if ( m_on && held )
        {
            if ( !m_drag && std::fabs( y - m_y ) > slop ) m_drag = true;
            if ( m_drag ) first = scrolled( m_first, y - m_y, rowH, rows, visible );
        }
        bool tap = false;
        if ( released )
        {
            tap = m_on && !m_drag;
            m_on = m_drag = false;
        }
        return tap;
    }
};

/** @brief The menu. */
class Menu
{
public:
    /**
     * @brief Opens a page as the only page of the stack.
     * @param[in] page  the page
     */
    void open( PageE page );

    /**
     * @brief Opens a stack of pages (the last on top; Back walks down them), e.g. after an event.
     * @param[in] pages  bottom first
     */
    void openStack( const std::vector<PageE> &pages );

    /** @brief Closes the menu. */
    void close() { m_stack.clear(); }

    /** @return the menu is open */
    bool isOpen() const { return !m_stack.empty(); }

    /** @return the page on top (TITLE when closed) */
    PageE page() const { return m_stack.empty() ? PageE::TITLE : m_stack.back(); }

    /**
     * @param[in] tab  0 the sticker book, 1 achievements, 2 records
     */
    void setAlbumTab( int tab ) { m_tab = tab; }

    /**
     * @brief Opens the sticker book at a page (screenshots; -1: the first with new stickers, else the course's).
     * @param[in] st    the settings
     * @param[in] page  a page (stickerPageCount(): the rewards)
     */
    void openStickerBook( const SettingsS &st, int page = -1 );

    /** @return the main menu or the title is showing (the clubhouse's notice board is in view) */
    bool homeShowing() const { return !m_stack.empty() && ( page() == PageE::MAIN || page() == PageE::TITLE ); }

    /** @return what the terrace pages want to see of the terrace (Clubhouse::show()); nothing on the other pages */
    TerraceShowS terraceShow( const SettingsS &st ) const;

    /** @brief Opens the terrace page at a place with a piece looked at (screenshots; item -1: what stands there). */
    void openTerrace( int place, int item, int turn ) { m_trPlace = place, m_trItem = item, m_trTurn = turn; }

    /** @brief The rivals' stories open at one of them and a chapter (-1: the latest). */
    void openFriends( int who, int chapter );

    /** @return where the preview golfer stands across the picture, -1 (left) .. 1; 0: in the middle, as on the characters page */
    float previewShift() const;

    /** @brief Opens the companions' page at one of them and a trick (screenshots; -1: none). */
    void openCompanion( int companion, int trick ) { m_mate = companion, m_sel[static_cast<int>( PageE::COMPANIONS )] = trick < 0 ? 0 : trick + 2; }

    /** @return the page is a list whose rows take taps and clicks (the touch layer then hides its d-pad) */
    bool rowsTappable() const;

    /** @return the page is one that a tap anywhere goes on from or leaves: the title, the scorecard, the how-to cards, the notice board */
    bool tapAnywhere() const { return isOpen() && ( page() == PageE::TITLE || page() == PageE::CARD || page() == PageE::TUTORIAL || page() == PageE::CLUBHOUSE ); }

    /** @return the character shown on the characters page, or -1 on other pages (the game draws it in 3D) */
    int previewCharacter() const;

    /** @return the golfer the game shows in 3D behind the page (the characters page, the editor), or nullptr */
    const CharacterS *previewGolfer() const;

    /** @brief What the preview golfer does (the editor's buttons). */
    enum class PreviewActE : int
    {
        IDLE = 0,    ///< stands at address, fidgets
        HABIT,       ///< its habit
        CELEBRATE,   ///< its birdie celebration
        OH_WELL,     ///< its "oh well"
        COUNT        ///< how many
    };

    /**
     * @param[out] t  seconds since it started
     * @return what the preview golfer does now
     */
    PreviewActE previewAction( float *t ) const;

    /** @return the preview golfer stands left of the middle (the editor's list is on the right) */
    bool previewAside() const { return page() == PageE::EDITOR || ( page() == PageE::EDITOR_NAME && !m_nameShare ); }

    /**
     * @brief Opens the editor on a custom golfer (pushed on the stack).
     * @param[in] st    the settings
     * @param[in] slot  a slot in use, or -1: a new golfer (random)
     * @param[in] seed  the new golfer's dice (0: from the clock)
     * @param[in] name  the name page on top (screenshots)
     */
    void openEditor( const SettingsS &st, int slot, unsigned seed = 0, bool name = false );

    /**
     * @brief Selects a row of a page (screenshots).
     * @param[in] p    the page
     * @param[in] row  the row
     */
    void select( PageE p, int row ) { m_sel[static_cast<int>( p )] = row; }

    /**
     * @brief Starts a preview move (screenshots).
     * @param[in] a  the move
     */
    void setPreviewAction( int a ) { m_previewAct = static_cast<PreviewActE>( a ), m_previewTime = 0.0f; }

    /** @return the page's rows as text, label and value (the test runs' player, InputScript.h) */
    std::vector<std::string> rowTexts( const MenuEnvS &env );

    /** @return the selected row of the page on top */
    int selected() const { return m_sel[static_cast<int>( page() )]; }

    /** @return what the last backup or restore said */
    const std::string &saveNote() const { return m_saveNote; }

    /** @return the how-to card shown (0-based) */
    int tutorialStep() const { return m_tutorial; }

    /** @brief Starts the how-to cards from the first. */
    void startTutorial();

    /**
     * @brief Handles this frame's input.
     * @param[in] env  the game's state
     * @return what to do
     */
    MenuOutS update( const MenuEnvS &env );

    /**
     * @return how large the text may be on a touch screen on the page on top: the pages with a panel beside the list
     *         (and the HUD, no page open) have no room for the largest size beside the finger-sized rows
     */
    float touchTextCap() const
    {
        if ( !isOpen() ) return 1.12f;
        switch ( page() )
        {
        case PageE::PRIZES:
        case PageE::TRAINING_DONE: return 1.06f;
        case PageE::SETUP:
        case PageE::TRAINING:
        case PageE::CHARACTERS:
        case PageE::ALBUM:
        case PageE::CAREER:
        case PageE::TOURNEY_SETUP:
        case PageE::MATCH_SETUP:
        case PageE::EDITOR:
        case PageE::COSY:
        case PageE::DAILY:
        case PageE::GHOSTS:
        case PageE::STATS:
        case PageE::TOUR_FRIENDS:
        case PageE::TERRACE:
        case PageE::COMPANIONS:
        case PageE::CLUBHOUSE: return 1.12f;
        default: return 1.25f;
        }
    }

    /**
     * @brief Draws the page on top.
     * @param[in] env  the game's state
     */
    void draw( const MenuEnvS &env );

private:
    /** @brief A line of a list page. */
    struct RowS
    {
        std::string             m_label;               ///< left
        std::string             m_value;               ///< right
        std::function<void( int )> m_act;              ///< -1, +1: left/right; 0: confirm
        bool                    m_arrows = false;      ///< the value has arrows (choices)
        bool                    m_selectable = true;   ///< can be chosen
        bool                    m_header = false;      ///< a small heading
        bool                    m_center = false;      ///< the label is centred (buttons)
        bool                    m_primary = false;     ///< the big green button
        float                   m_bar = -1.0f;         ///< 0..1: a bar under the value (volume)
        Color                   m_chip = BLANK;        ///< a coloured dot before the label
        std::string             m_hint;                ///< a line shown under the list while selected
        int                     m_id = -1;             ///< what the row stands for (an album entry, an achievement)
    };

    std::vector<PageE> m_stack;                     ///< the open pages
    int                m_sel[static_cast<int>( PageE::COUNT )] = {};      ///< the selected row per page
    int                m_scroll[static_cast<int>( PageE::COUNT )] = {};   ///< the first visible row per page
    int                m_tab = 0;                   ///< the album's tab
    int                m_tutorial = 0;              ///< the how-to card
    bool               m_confirmQuit = false;       ///< "quit to menu" was pressed once
    float              m_pageTime = 0.0f;           ///< seconds on this page
    Vector2            m_mouse = { -1, -1 };        ///< the mouse last frame
    int                m_capture = -1;              ///< the controls page: the action waiting for a key or a button (-1 none)
    std::string        m_notice;                    ///< the controls page: what the last binding did
    int                m_licence = 0;               ///< the licence page: which one of licences()
    int                m_licencePage = 0;           ///< and which of its pages
    // The editor (MenuEditor.cpp).
    CustomS            m_draft;                     ///< the golfer being made
    int                m_draftSlot = -1;            ///< its slot (-1: new)
    bool               m_draftDirty = false;        ///< changed since it was opened or saved
    CharacterS         m_draftLook;                 ///< the draft as a character (the preview)
    unsigned           m_draftSeed = 1;             ///< the dice for "Zufall"
    PreviewActE        m_previewAct = PreviewActE::IDLE;   ///< what the preview does
    float              m_previewTime = 0.0f;        ///< seconds since it started
    bool               m_confirmDelete = false;     ///< "delete" was pressed once
    std::string        m_nameEdit;                  ///< the name page's text
    int                m_nameKey = 0;               ///< the name page's selected key
    bool               m_nameUpper = true;          ///< the next letter is a capital
    bool               m_nameShare = false;         ///< the name page is for the player's ghosts (MenuGhosts.cpp), not for a golfer
    // The sticker book (MenuStickers.cpp).
    int                m_book = 0;                  ///< the page shown (stickerPageCount(): the rewards)
    int                m_bookSel = 0;               ///< the sticker selected on it
    float              m_flip = 99.0f;              ///< seconds since the page was turned
    int                m_flipDir = 1;               ///< the way it was turned
    int                m_flipFrom = 0;              ///< the page it was turned from
    std::vector<int>   m_arrivals;                  ///< the page's stickers still to arrive (slots)
    int                m_arriving = -1;             ///< the slot arriving now (-1 none)
    float              m_arriveT = 0.0f;            ///< seconds into its arrival
    bool               m_peeled = false, m_stuck = false;   ///< its sounds were asked for
    float              m_fullAge = 99.0f;           ///< seconds since the page became full
    float              m_bookTime = 0.0f;           ///< seconds in the book (the stickers' little life)
    bool               m_touchUi = false;           ///< played by touch (set every frame): bigger rows, the finger scrolls, no key hints
    FingerListS        m_finger;                    ///< the finger on a list (touch)
    // The backup pages.
    std::vector<SaveListS> m_saves;                 ///< the backups found
    bool                   m_savesStale = true;     ///< look for them again
    std::string            m_saveNote;              ///< what the last backup or restore said
    std::filesystem::path  m_restoreFile;           ///< the backup asked about
    std::int64_t           m_restoreWritten = 0;    ///< ... and when it was written

    /** @brief The controls page waits for a key: reads it, binds it. @return true while capturing */
    bool captureUpdate( const MenuEnvS &env, MenuOutS &out );

    void push( PageE p );
    void pop();
    std::vector<RowS> rows( const MenuEnvS &env, MenuOutS &out );
    std::vector<RowS> albumRows( const MenuEnvS &env );
    bool              listUpdate( const MenuEnvS &env, std::vector<RowS> &rows, Rectangle area, float rowH, MenuOutS &out );
    void              listDraw( const MenuEnvS &env, const std::vector<RowS> &rows, Rectangle area, float rowH ) const;
    Rectangle         listArea( const MenuEnvS &env ) const;
    float             rowHeight() const;
    float             rowBase() const;
    Rectangle         touchFit( Rectangle r ) const;
    void              touchBegin( const MenuEnvS &env );
    void              drawPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    void              drawSetupSide( const MenuEnvS &env, Rectangle r ) const;
    void              drawCharacterSide( const MenuEnvS &env, Rectangle r, int index ) const;
    void              drawRecords( const MenuEnvS &env, Rectangle r ) const;
    // The editor and the album's rewards (MenuEditor.cpp).
    std::vector<RowS> editorRows( const MenuEnvS &env, MenuOutS &out );
    void              drawEditorPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    bool              editorUpdate( const MenuEnvS &env, MenuOutS &out );
    void              nameUpdate( const MenuEnvS &env, MenuOutS &out );
    void              drawNamePage( const MenuEnvS &env ) const;
    void              draftChanged();
    void              rewardRows( std::vector<RowS> &rows, SettingsS &st );
    bool              drawRewardSide( const MenuEnvS &env, Rectangle side, int id ) const;
    void              drawTutorial( const MenuEnvS &env ) const;
    // The sticker book and the clubhouse's page (MenuStickers.cpp).
    void              bookUpdate( const MenuEnvS &env, MenuOutS &out );
    void              bookTurn( int dir, MenuOutS &out );
    void              bookArrivals();
    void              drawBook( const MenuEnvS &env );
    Rectangle         bookPageRect() const;
    Vector2           bookSlot( int slot, int count, float *radius ) const;
    void              drawClubhousePage( const MenuEnvS &env ) const;
    void              drawStub( const MenuEnvS &env, const char *title, const char *line ) const;
    // The team rounds' rows of the play setup (MenuTeam.cpp).
    void              teamRows( std::vector<RowS> &rows, SettingsS &st );
    std::string       teamBestText( const SettingsS &st, const RoundS &round, int par ) const;
    // The cosy page (MenuCosy.cpp).
    std::vector<RowS> cosyRows( const MenuEnvS &env, MenuOutS &out );
    Rectangle         cosyListArea() const;
    void              drawCosyPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    // The daily round's page (MenuDaily.cpp).
    std::vector<RowS> dailyRows( const MenuEnvS &env, MenuOutS &out );
    Rectangle         dailyListArea() const;
    void              drawDailyPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    void              drawDailyHole( const MenuEnvS &env, Rectangle side ) const;
    Rectangle         dailyWeekArea() const;
    void              drawDailyWeek( const MenuEnvS &env, Rectangle panel ) const;
    /** @brief A click or tap on one of the week's fields picks its day. @return one was picked */
    bool              dailyTap() const;
    // The friends' ghosts (MenuGhosts.cpp).
    void              openGhosts();
    void              openShareName( const SettingsS &st );
    std::vector<RowS> ghostRows( const MenuEnvS &env, MenuOutS &out );
    Rectangle         ghostListArea() const;
    void              drawGhostPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    // The statistics (MenuStats.cpp).
    std::vector<RowS> statsRows( const MenuEnvS &env );
    Rectangle         statsListArea() const;
    void              drawStatsPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    // The rivals' stories (StoryPage.cpp).
    int               m_friendOf = -1;        ///< whose card is shown
    int               m_friendChapter = 0;    ///< the chapter shown
    int               m_friendWish = -1;      ///< the chapter to open next (-1: the latest)
    bool              m_friendNew = false;    ///< the latest was not read before
    double            m_friendSince = 0.0;    ///< when they came up (GetTime())
    CharacterS        m_friendLook;           ///< the rival beside the list
    std::vector<RowS> friendRows( const MenuEnvS &env );
    Rectangle         friendListArea() const;
    void              drawFriendPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    // The terrace and the companions (MenuTerrace.cpp).
    int               m_trPlace = 0;     ///< the place chosen
    int               m_trItem = -1;     ///< a piece looked at that is not the player's yet (-1: what stands there)
    int               m_trTurn = 0;      ///< ... turned
    int               m_mate = 0;        ///< the companion looked at
    std::vector<RowS> terraceRows( const MenuEnvS &env, MenuOutS &out );
    std::vector<RowS> companionRows( const MenuEnvS &env );
    Rectangle         terraceListArea() const;
    void              drawTerracePage( const MenuEnvS &env, const std::vector<RowS> &rows );
    void              drawCompanionPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    // The accessibility and backup pages (MenuAccess.cpp).
    std::vector<RowS> aboutRows( const MenuEnvS &env );   // MenuAbout.cpp
    Rectangle         aboutListArea() const;
    void              drawAboutPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    std::vector<RowS> accessRows( const MenuEnvS &env, MenuOutS &out );
    Rectangle         accessListArea() const;
    void              drawAccessPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    // The feasts (MenuFeasts.cpp).
    std::vector<RowS> feastRows( const MenuEnvS &env, MenuOutS &out );
    Rectangle         feastListArea() const;
    void              drawFeastPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    // The competition and training pages (MenuEvents.cpp).
    std::vector<RowS> eventRows( const MenuEnvS &env, MenuOutS &out );
    Rectangle         eventListArea() const;
    void              drawEventPage( const MenuEnvS &env, const std::vector<RowS> &rows );
    /** @return the page is one of MenuEvents.cpp's */
    static bool       isEventPage( PageE p )
    {
        return p == PageE::TOURNAMENT || p == PageE::TRAINING || p == PageE::CAREER || p == PageE::TOURNEY_SETUP || p == PageE::MATCH_SETUP ||
               p == PageE::STANDINGS || p == PageE::PRIZES || p == PageE::TRAINING_DONE;
    }
};

}   // namespace evergreen
