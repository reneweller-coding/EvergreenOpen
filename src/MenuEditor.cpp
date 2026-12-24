/**
 * @file MenuEditor.cpp
 * @brief The menu's "Eigene Figur" pages: the editor (one row per choice, the live 3D preview beside them with buttons
 *        for its habit, celebration and "oh well"), the name page (an on-screen letter picker for the gamepad and
 *        touch, typing on a keyboard), and the album's rewards (progress per course, the reward to come, the golden
 *        ball trail).
 * @author Rene Weller
 */
#include "Menu.h"

#include "Achievements.h"
#include "Album.h"
#include "Career.h"
#include "CharacterEditor.h"
#include "Characters.h"
#include "Course.h"
#include "CritterAlbum.h"
#include "Critters.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "Stickers.h"

#include <raylib.h>

#include <algorithm>
#include <cmath>

namespace evergreen
{

using namespace menu;

namespace
{

/// Album rows that stand for a reward carry this plus the reward (RowS::m_id).
constexpr int RewardRowId = 10000;

/// How long a preview move plays before the golfer stands again (s).
constexpr float PreviewLength = 3.6f;

/// The name page's letters (three rows of ten), then the special keys.
const char *const Letters[30] = { "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O",
                                  "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z", "Ä", "Ö", "Ü", "-" };
const char *const LettersLow[30] = { "a", "b", "c", "d", "e", "f", "g", "h", "i", "j", "k", "l", "m", "n", "o",
                                     "p", "q", "r", "s", "t", "u", "v", "w", "x", "y", "z", "ä", "ö", "ü", "-" };
constexpr int KeyCount = 34;   ///< 30 letters, then Aa, space, delete, OK
constexpr int KeyShift = 30, KeySpace = 31, KeyDelete = 32, KeyOk = 33;

/** @return the course whose landscape gives a reward (index), or -1 */
int rewardCourse( int r )
{
    for ( int i = 0; i < courseCount(); ++i )
        if ( static_cast<int>( course( i ).m_look.m_theme ) == r ) return i;
    return -1;
}

/** @return the course's name of a reward ("" for the golden trail) */
std::string rewardCourseName( int r )
{
    const int c = rewardCourse( r );
    return c >= 0 ? courseName( course( c ) ) : "";
}

/** @return the name page's panel */
Rectangle namePanel()
{
    const float W = Ui::viewW();
    float cw = 0.0f, x0 = 0.0f;
    pageSpan( W, x0, cw );
    return { x0 + cw - S( 640 ), S( 60 ), S( 640 ), S( 520 ) };
}

/** @return a key's rectangle on the name page */
Rectangle keyRect( int k )
{
    const Rectangle p = namePanel();
    const float     gx = p.x + S( 30 ), gy = p.y + S( 196 ), kw = ( p.width - S( 60 ) ) / 10.0f, kh = S( 64 );
    if ( k < 30 ) return { gx + ( k % 10 ) * kw + S( 3 ), gy + ( k / 10 ) * kh + S( 3 ), kw - S( 6 ), kh - S( 6 ) };
    const float sw = ( p.width - S( 60 ) ) / 4.0f;
    return { gx + ( k - 30 ) * sw + S( 3 ), gy + 3 * kh + S( 3 ), sw - S( 6 ), kh - S( 6 ) };
}

/** @return the editor's preview buttons (under the golfer) */
Rectangle previewButton( Rectangle list, int i )
{
    const float H = Ui::viewH();
    const float x0 = S( 40 ), x1 = list.x - S( 30 );
    const float gap = S( 10 ), w = std::min( S( 170 ), ( x1 - x0 - 3 * gap ) / 4.0f );
    const float total = 4 * w + 3 * gap, left = ( x0 + x1 ) * 0.5f - total * 0.5f;
    return { left + i * ( w + gap ), H - S( 150 ), w, S( 48 ) };
}

/** @return a preview move's name */
const char *actName( int a )
{
    switch ( a )
    {
    case 1: return L( "Angewohnheit", "Habit" );
    case 2: return L( "Jubel", "Celebrate" );
    case 3: return L( "Oh je", "Oh well" );
    default: return L( "Stehen", "Idle" );
    }
}

/** @return a codepoint may be part of a name */
bool nameChar( int cp )
{
    return ( cp >= 'A' && cp <= 'Z' ) || ( cp >= 'a' && cp <= 'z' ) || ( cp >= '0' && cp <= '9' ) || cp == ' ' || cp == '-' || cp == '.' ||
           ( cp >= 0xC0 && cp <= 0xFF && cp != 0xD7 && cp != 0xF7 );
}

/** @return how many codepoints a UTF-8 text has */
int codepoints( const std::string &t )
{
    int n = 0;
    for ( unsigned char c : t ) n += ( c & 0xC0 ) != 0x80 ? 1 : 0;
    return n;
}

/** @brief Removes the last codepoint. */
void dropLast( std::string &t )
{
    while ( !t.empty() )
    {
        const unsigned char c = static_cast<unsigned char>( t.back() );
        t.pop_back();
        if ( ( c & 0xC0 ) != 0x80 ) break;
    }
}

}   // namespace

const CharacterS *Menu::previewGolfer() const
{
    if ( page() == PageE::CHARACTERS ) return &character( previewCharacter() );
    if ( page() == PageE::EDITOR || ( page() == PageE::EDITOR_NAME && !m_nameShare ) ) return &m_draftLook;
    if ( page() == PageE::TOUR_FRIENDS && m_friendOf >= 0 ) return &m_friendLook;   // StoryPage.cpp
    return nullptr;
}

Menu::PreviewActE Menu::previewAction( float *t ) const
{
    if ( page() == PageE::TOUR_FRIENDS )
    {
        // A rival greets the player: glad about news, else with their habit.
        const float since = static_cast<float>( GetTime() - m_friendSince );
        if ( t ) *t = since;
        return since > 2.6f ? PreviewActE::IDLE : m_friendNew ? PreviewActE::CELEBRATE : PreviewActE::HABIT;
    }
    if ( t ) *t = m_previewTime;
    if ( page() != PageE::EDITOR && page() != PageE::EDITOR_NAME ) return PreviewActE::IDLE;
    return m_previewAct;
}

void Menu::openEditor( const SettingsS &st, int slot, unsigned seed, bool name )
{
    m_draftSlot = slot;
    if ( slot >= 0 && slot < CustomSlots && customFromText( st.m_custom[slot], m_draft ) )
        m_draftDirty = false;
    else
    {
        m_draftSlot = -1;
        m_draftSeed = seed != 0 ? seed : m_draftSeed * 31u + static_cast<unsigned>( GetTime() * 1000.0 ) + 7u;
        m_draft = randomCustom( m_draftSeed );
        m_draftDirty = true;
    }
    m_confirmDelete = false;
    m_previewAct = PreviewActE::IDLE;
    m_previewTime = 0.0f;
    draftChanged();
    push( PageE::EDITOR );
    if ( name )
    {
        m_nameEdit = m_draft.m_name;
        m_nameShare = false;
        m_nameKey = 13;
        m_nameUpper = false;
        push( PageE::EDITOR_NAME );
    }
}

void Menu::draftChanged()
{
    m_draftLook = buildCustom( m_draft, "draft" );
}

std::vector<Menu::RowS> Menu::editorRows( const MenuEnvS &env, MenuOutS &out )
{
    (void)out;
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
    auto play = [this]( PreviewActE a )
    {
        m_previewAct = a;
        m_previewTime = 0.0f;
    };

    add( L( "Name", "Name" ), m_draft.m_name,
         [this]( int )
         {
             m_nameEdit = m_draft.m_name;
             m_nameShare = false;
             m_nameKey = 0;
             m_nameUpper = m_nameEdit.empty();
             while ( GetCharPressed() != 0 ) {}   // the key that opened the page
             push( PageE::EDITOR_NAME );
         },
         false, L( "Bestätigen: den Namen eingeben – mit Buchstaben auf dem Schirm oder der Tastatur.", "Confirm: enter the name – letters on screen or the keyboard." ) );
    add( L( "Zufall", "Random" ), "",
         [this]( int )
         {
             m_draftSeed = m_draftSeed * 1103515245u + 12345u + static_cast<unsigned>( GetTime() * 977.0 );
             m_draft = randomCustom( m_draftSeed );
             m_draftDirty = true;
             draftChanged();
             m_previewAct = PreviewActE::CELEBRATE;
             m_previewTime = 0.0f;
         },
         false, L( "Würfelt eine ganz neue Figur – so oft du magst.", "Rolls a brand-new golfer – as often as you like." ) );
    add( L( "Vorschau", "Preview" ), actName( static_cast<int>( m_previewAct ) ),
         [this, play]( int d )
         {
             const int n = static_cast<int>( PreviewActE::COUNT );
             play( d == 0 ? m_previewAct : static_cast<PreviewActE>( cyc( static_cast<int>( m_previewAct ), d, n ) ) );
         },
         true, L( "Links/Rechts: was die Figur zeigt · Tab / X: nächste Bewegung", "Left/right: what the golfer shows · Tab / X: next move" ) );

    struct GroupS
    {
        const char *m_de, *m_en;
        FieldE      m_first, m_last;
    };
    static const GroupS groups[] = { { "Körper", "Body", FieldE::BUILD, FieldE::SKIN },
                                     { "Gesicht", "Face", FieldE::EYES, FieldE::LINES },
                                     { "Haare", "Hair", FieldE::HAIR, FieldE::BEARD },
                                     { "Kleidung", "Clothes", FieldE::HEADWEAR, FieldE::BAG },
                                     { "Gewohnheiten", "Habits", FieldE::HABIT, FieldE::OHWELL },
                                     { "Werte", "Stats", FieldE::POWER, FieldE::PUTTING },
                                     { "Lieblingsschlag", "Favourite shot", FieldE::FAVOURITE, FieldE::FAVOURITE } };
    for ( const GroupS &g : groups )
    {
        if ( g.m_first == FieldE::POWER )
            head( TextFormat( L( "Werte – noch %d von %d Punkten", "Stats – %d of %d points left" ), pointsLeft( m_draft ), StatBudget ) );
        else
            head( L( g.m_de, g.m_en ) );
        for ( int i = static_cast<int>( g.m_first ); i <= static_cast<int>( g.m_last ); ++i )
        {
            const FieldE f = static_cast<FieldE>( i );
            const int    v = m_draft.m_v[i];
            const int    reward = choiceReward( f, v );
            std::string  value = isStat( f ) ? std::string( TextFormat( "%d", v ) ) : choiceName( f, v );
            if ( reward >= 0 ) value += L( " · Album", " · album" );
            std::string hint;
            const std::string page = stickerRewardPage( reward );
            if ( !page.empty() )
                hint = albumRewardEarned( reward )
                           ? TextFormat( L( "Belohnung der Stickerseite „%s“ – verdient!", "Reward of the sticker page \"%s\" – earned!" ), page.c_str() )
                           : TextFormat( L( "Belohnung für die volle Stickerseite „%s“ (jetzt schon frei: Alles freigeschaltet).",
                                            "Reward for the full sticker page \"%s\" (open already: everything unlocked)." ),
                                         page.c_str() );
            else if ( reward >= 0 )
                hint = albumRewardEarned( reward )
                           ? TextFormat( L( "Album-Belohnung aus %s – verdient!", "Album reward from %s – earned!" ), rewardCourseName( reward ).c_str() )
                           : TextFormat( L( "Album-Belohnung: alle Tiere in %s entdecken (jetzt schon frei: Alles freigeschaltet).",
                                            "Album reward: find every animal in %s (open already: everything unlocked)." ),
                                         rewardCourseName( reward ).c_str() );
            else if ( isStat( f ) )
                hint = TextFormat( L( "Verteile %d Punkte, höchstens %d je Wert – so stark wie ein guter Profi, nie stärker.",
                                      "Spread %d points, at most %d each – as strong as a good pro, never stronger." ),
                                   StatBudget, StatMaxPoints );
            else if ( f == FieldE::HEADWEAR || f == FieldE::PATTERN || f == FieldE::ACCESSORY )
                hint = L( "Album-Belohnungen gibt es hier auch – alle Tiere eines Platzes entdecken.", "Album rewards show up here too – find every animal of a course." );
            else if ( f == FieldE::FAVOURITE )
                hint = TextFormat( L( "%s Drei saubere Treffer füllen ihn.", "%s Three clean strikes fill it." ), favouriteLine( static_cast<FavouriteE>( v + 1 ) ) );
            const int k = add( f == FieldE::FAVOURITE ? std::string( L( "Schlag", "Shot" ) ) : fieldLabel( f ), value,
                               [this, f, play]( int d )
                               {
                                   if ( !stepField( m_draft, f, d ) ) return;
                                   m_draftDirty = true;
                                   draftChanged();
                                   if ( f == FieldE::HABIT ) play( PreviewActE::HABIT );
                                   if ( f == FieldE::CELEBRATE ) play( PreviewActE::CELEBRATE );
                                   if ( f == FieldE::OHWELL ) play( PreviewActE::OH_WELL );
                               },
                               true, hint );
            r[k].m_chip = choiceColor( f, v );
            if ( isStat( f ) ) r[k].m_bar = StatBase + StatStep * v;
        }
    }
    head( L( "Fertig?", "Done?" ) );
    const bool full = m_draftSlot < 0 && customCount( st ) >= CustomSlots;
    const int  sv = add( full ? L( "Alle vier Plätze sind belegt", "All four slots are taken" ) : L( "Speichern & spielen", "Save & play" ), "",
                         [this, &st, full]( int )
                         {
                             if ( full ) return;
                             int slot = m_draftSlot >= 0 ? m_draftSlot : customCount( st );
                             slot = std::clamp( slot, 0, CustomSlots - 1 );
                             st.m_custom[slot] = customToText( m_draft );
                             customLoadAll( st );
                             m_draftSlot = slot;
                             m_draftDirty = false;
                             achievementUnlock( "own_golfer" );
                             const int c = builtinCharacterCount() + slot;
                             st.m_playerChar[0] = c;
                             st.m_character = c;
                             pop();
                             if ( page() == PageE::CHARACTERS ) m_sel[static_cast<int>( PageE::CHARACTERS )] = c + 1;   // after the heading
                         } );
    r[sv].m_center = true;
    r[sv].m_primary = !full;
    r[sv].m_hint = L( "Speichert die Figur und wählt sie für Spieler 1. In der Spielauswahl steht sie allen Spielern offen.",
                      "Saves the golfer and picks it for player 1. In play setup every player can choose it." );
    if ( m_draftSlot >= 0 )
    {
        const int dl = add( m_confirmDelete ? L( "Wirklich löschen? Nochmal wählen", "Really delete? Choose again" ) : L( "Figur löschen", "Delete golfer" ), "",
                            [this, &st]( int )
                            {
                                if ( !m_confirmDelete )
                                {
                                    m_confirmDelete = true;
                                    return;
                                }
                                customRemove( st, m_draftSlot );
                                m_confirmDelete = false;
                                pop();
                            } );
        r[dl].m_center = true;
    }
    const int bk = add( m_confirmQuit ? L( "Ohne Speichern zurück? Nochmal wählen", "Leave without saving? Choose again" ) : L( "Zurück", "Back" ), "",
                        [this]( int )
                        {
                            if ( m_draftDirty && !m_confirmQuit )
                            {
                                m_confirmQuit = true;
                                return;
                            }
                            pop();
                        } );
    r[bk].m_center = true;
    return r;
}

bool Menu::editorUpdate( const MenuEnvS &env, MenuOutS &out )
{
    const InputS &in = *env.m_in;
    m_previewTime += 1.0f / 60.0f;
    if ( m_previewAct != PreviewActE::IDLE && m_previewTime > PreviewLength ) m_previewAct = PreviewActE::IDLE, m_previewTime = 0.0f;
    const Rectangle area = listArea( env );
    // The preview's buttons (a click or a tap) and Tab / X: the next move.
    if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
        for ( int i = 0; i < static_cast<int>( PreviewActE::COUNT ); ++i )
            if ( CheckCollisionPointRec( Ui::mouse(), previewButton( area, i ) ) )
            {
                m_previewAct = static_cast<PreviewActE>( i );
                m_previewTime = 0.0f;
                out.m_chosen = true;
                return true;
            }
    if ( in.pressed( ActionE::SHOT_TYPE ) )
    {
        m_previewAct = static_cast<PreviewActE>( cyc( static_cast<int>( m_previewAct ), 1, static_cast<int>( PreviewActE::COUNT ) ) );
        m_previewTime = 0.0f;
        out.m_moved = true;
        return true;
    }
    std::vector<RowS> rs = editorRows( env, out );
    const int         before = m_sel[static_cast<int>( PageE::EDITOR )];
    const bool        acted = listUpdate( env, rs, area, rowHeight(), out );
    if ( m_sel[static_cast<int>( PageE::EDITOR )] != before && !acted )
    {
        m_confirmQuit = false;
        m_confirmDelete = false;
    }
    if ( page() == PageE::EDITOR && in.pressed( ActionE::BACK ) && !acted )
    {
        if ( m_draftDirty && !m_confirmQuit )
        {
            m_confirmQuit = true;
            m_sel[static_cast<int>( PageE::EDITOR )] = static_cast<int>( rs.size() ) - 1;   // on the back row, which asks
        }
        else
            pop();
        out.m_chosen = true;
    }
    return acted;
}

void Menu::drawEditorPage( const MenuEnvS &env, const std::vector<RowS> &rs )
{
    const Ui       &ui = *env.m_ui;
    const float     W = Ui::viewW(), H = Ui::viewH();
    const Rectangle area = listArea( env );
    listDraw( env, rs, area, rowHeight() );
    const float x0 = S( 40 ), x1 = area.x - S( 30 ), cx = ( x0 + x1 ) * 0.5f;   // the golfer's side (the list is on the right)
    // The name over the golfer, a line under it.
    ui.text( m_draft.m_name, cx, S( 30 ), S( 56 ), White, AlignE::CENTER );
    const std::string sub = m_draftSlot >= 0 ? TextFormat( L( "Eigene Figur %d von %d", "Own golfer %d of %d" ), m_draftSlot + 1, CustomSlots )
                                             : std::string( L( "Neue eigene Figur", "A new golfer of your own" ) );
    ui.text( sub + ( m_draftDirty ? L( " · nicht gespeichert", " · not saved" ) : "" ), cx, S( 94 ), S( 22 ), { 255, 250, 235, 230 }, AlignE::CENTER );
    // The four stats as small bars at the top right.
    {
        const char *names[4] = { L( "Weite", "Power" ), L( "Präzision", "Accuracy" ), L( "Spin", "Spin" ), L( "Putten", "Putting" ) };
        const Color cols[4] = { { 232, 150, 80, 255 }, { 96, 168, 84, 255 }, { 120, 150, 220, 255 }, { 200, 120, 180, 255 } };
        const float vals[4] = { m_draftLook.m_power, m_draftLook.m_accuracy, m_draftLook.m_spin, m_draftLook.m_putting };
        const float pw = std::min( S( 280 ), x1 - x0 ), px = x1 - pw, py = S( 128 );
        ui.panel( { px, py, pw, S( 116 ) }, { 252, 247, 236, 200 } );
        for ( int i = 0; i < 4; ++i )
        {
            ui.text( names[i], px + S( 14 ), py + S( 9 ) + i * S( 25 ), S( 18 ), Ink, AlignE::LEFT, false );
            bar( px + S( 110 ), py + S( 14 ) + i * S( 25 ), pw - S( 124 ), S( 10 ), vals[i], cols[i] );
        }
    }
    // The preview's buttons.
    for ( int i = 0; i < static_cast<int>( PreviewActE::COUNT ); ++i )
    {
        const Rectangle b = previewButton( area, i );
        const bool      on = static_cast<int>( m_previewAct ) == i;
        const bool      hover = CheckCollisionPointRec( Ui::mouse(), b );
        DrawRectangleRounded( b, 0.5f, 8, on ? Leaf : hover ? Pick : Paper );
        float size = S( 22 );
        while ( size > S( 18 ) && ui.width( actName( i ), size ) > b.width - S( 8 ) ) size -= S( 1 );
        ui.text( actName( i ), b.x + b.width * 0.5f, b.y + ( b.height - size ) * 0.5f, size, on ? White : Ink, AlignE::CENTER, false );
    }
    // The selected row's hint under the golfer.
    const int pgi = static_cast<int>( PageE::EDITOR );
    if ( m_sel[pgi] >= 0 && m_sel[pgi] < static_cast<int>( rs.size() ) && !rs[m_sel[pgi]].m_hint.empty() )
    {
        const auto lines = wrap( ui, rs[m_sel[pgi]].m_hint, S( 20 ), x1 - x0 );
        float      y = H - S( 92 );
        for ( const std::string &l : lines )
        {
            ui.text( l, cx, y, S( 20 ), { 255, 252, 240, 245 }, AlignE::CENTER );
            y += S( 25 );
        }
    }
    const std::string nav = env.m_touch ? L( "Zeile tippen: wählen · Pfeile tippen: ändern · Liste ziehen: blättern", "Tap a row to choose · tap the arrows to change · drag the list to scroll" )
                            : env.m_in && env.m_in->m_gamepad
                                ? L( "Stick wählen · Links/Rechts ändern · X Bewegung · A bestätigen · B zurück",
                                     "Stick choose · Left/Right change · X move · A confirm · B back" )
                                : L( "Hoch/Runter wählen · Links/Rechts ändern · Tab Bewegung · Leertaste bestätigt · Esc zurück",
                                     "Up/Down choose · Left/Right change · Tab move · Space confirms · Esc back" );
    ui.text( nav, W * 0.5f, H - S( 36 ), S( 18 ), { 255, 255, 255, 200 }, AlignE::CENTER );
}

void Menu::nameUpdate( const MenuEnvS &env, MenuOutS &out )
{
    const InputS &in = *env.m_in;
    m_previewTime += 1.0f / 60.0f;
    auto type = [&]( const std::string &t )
    {
        if ( codepoints( m_nameEdit ) >= NameMax ) return;
        if ( t == " " && ( m_nameEdit.empty() || m_nameEdit.back() == ' ' ) ) return;
        m_nameEdit += t;
        m_nameUpper = t == " " || t == "-";
        out.m_moved = true;
    };
    auto finish = [&]( bool keep )
    {
        if ( keep && m_nameShare ) env.m_settings->m_shareName = cleanName( m_nameEdit );   // the player's own (MenuGhosts.cpp)
        else if ( keep )
        {
            const std::string n = cleanName( m_nameEdit );
            if ( n != m_draft.m_name )
            {
                m_draft.m_name = n;
                m_draftDirty = true;
                draftChanged();
            }
        }
        out.m_chosen = true;
        pop();
    };
    auto press = [&]( int k )
    {
        if ( k < 30 ) type( m_nameUpper ? Letters[k] : LettersLow[k] );
        else if ( k == KeyShift ) m_nameUpper = !m_nameUpper, out.m_moved = true;
        else if ( k == KeySpace ) type( " " );
        else if ( k == KeyDelete ) dropLast( m_nameEdit ), m_nameUpper = m_nameEdit.empty(), out.m_moved = true;
        else if ( k == KeyOk ) finish( true );
    };
    // The keyboard: typed letters, Backspace, Enter, Esc (read directly: Space and Enter are also the menu's confirm).
    bool keyboard = false;
    for ( int cp = GetCharPressed(); cp != 0; cp = GetCharPressed() )
    {
        keyboard = true;
        if ( !nameChar( cp ) ) continue;
        int         len = 0;
        const char *u = CodepointToUTF8( cp, &len );
        type( std::string( u, static_cast<size_t>( len ) ) );
    }
    if ( IsKeyPressed( KEY_BACKSPACE ) || IsKeyPressedRepeat( KEY_BACKSPACE ) )
    {
        keyboard = true;
        dropLast( m_nameEdit );
        m_nameUpper = m_nameEdit.empty();
    }
    if ( IsKeyPressed( KEY_ENTER ) || IsKeyPressed( KEY_KP_ENTER ) )
    {
        finish( true );
        return;
    }
    if ( IsKeyPressed( KEY_ESCAPE ) )
    {
        finish( false );
        return;
    }
    if ( keyboard ) return;
    // A click or a tap on a key.
    if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
        for ( int k = 0; k < KeyCount; ++k )
            if ( CheckCollisionPointRec( Ui::mouse(), keyRect( k ) ) )
            {
                m_nameKey = k;
                press( k );
                return;
            }
    // The gamepad (and the arrow keys): move over the keys, A presses, X deletes, Start is done, B cancels.
    int &k = m_nameKey;
    if ( in.pressed( ActionE::AIM_LEFT ) ) k = k < 30 ? ( k / 10 ) * 10 + ( k % 10 + 9 ) % 10 : 30 + ( k - 30 + 3 ) % 4, out.m_moved = true;
    if ( in.pressed( ActionE::AIM_RIGHT ) ) k = k < 30 ? ( k / 10 ) * 10 + ( k % 10 + 1 ) % 10 : 30 + ( k - 30 + 1 ) % 4, out.m_moved = true;
    if ( in.pressed( ActionE::CLUB_DOWN ) ) k = k < 20 ? k + 10 : k < 30 ? 30 + ( k % 10 ) * 4 / 10 : ( k - 30 ) * 10 / 4 + 1, out.m_moved = true;
    if ( in.pressed( ActionE::CLUB_UP ) ) k = k < 10 ? 30 + ( k % 10 ) * 4 / 10 : k < 30 ? k - 10 : 20 + ( k - 30 ) * 10 / 4 + 1, out.m_moved = true;
    k = std::clamp( k, 0, KeyCount - 1 );
    if ( in.pressed( ActionE::SWING ) ) press( k );
    else if ( in.pressed( ActionE::SHOT_TYPE ) ) press( KeyDelete );
    else if ( in.pressed( ActionE::PAUSE ) ) finish( true );
    else if ( in.pressed( ActionE::BACK ) ) finish( false );
}

void Menu::drawNamePage( const MenuEnvS &env ) const
{
    const Ui       &ui = *env.m_ui;
    const float     W = Ui::viewW(), H = Ui::viewH();
    const Rectangle p = namePanel();
    ui.panel( p, Paper );
    ui.text( m_nameShare ? L( "Dein Name am Ball", "Your name at the ball" ) : L( "Wie heißt deine Figur?", "What is your golfer called?" ), p.x + S( 30 ), p.y + S( 22 ), S( 34 ), Ink, AlignE::LEFT, false );
    // The name's field with a blinking cursor.
    const Rectangle f = { p.x + S( 30 ), p.y + S( 84 ), p.width - S( 60 ), S( 76 ) };
    DrawRectangleRounded( f, 0.3f, 8, { 255, 255, 250, 255 } );
    DrawRectangleRoundedLinesEx( f, 0.3f, 8, S( 2 ), { 214, 200, 176, 255 } );
    const float tw = ui.width( m_nameEdit, S( 44 ) );
    ui.text( m_nameEdit, f.x + S( 20 ), f.y + S( 14 ), S( 44 ), Ink, AlignE::LEFT, false );
    if ( std::fmod( env.m_time, 1.0f ) < 0.6f ) DrawRectangle( static_cast<int>( f.x + S( 24 ) + tw ), static_cast<int>( f.y + S( 16 ) ), static_cast<int>( S( 3 ) ),
                                                                static_cast<int>( S( 44 ) ), Leaf );
    ui.text( TextFormat( "%d / %d", codepoints( m_nameEdit ), NameMax ), f.x + f.width - S( 16 ), f.y + f.height + S( 4 ), S( 18 ), Soft, AlignE::RIGHT, false );
    for ( int k = 0; k < KeyCount; ++k )
    {
        const Rectangle r = keyRect( k );
        const bool      sel = k == m_nameKey, hover = CheckCollisionPointRec( Ui::mouse(), r );
        DrawRectangleRounded( r, 0.3f, 6, sel ? Leaf : hover ? Pick : Color{ 240, 232, 216, 255 } );
        std::string t;
        if ( k < 30 ) t = m_nameUpper ? Letters[k] : LettersLow[k];
        else if ( k == KeyShift ) t = m_nameUpper ? "ABC" : "abc";
        else if ( k == KeySpace ) t = L( "Leerzeichen", "Space" );
        else if ( k == KeyDelete ) t = L( "‹ Löschen", "‹ Delete" );
        else t = "OK";
        ui.text( t, r.x + r.width * 0.5f, r.y + ( r.height - S( 28 ) ) * 0.5f, S( 28 ), sel ? White : Ink, AlignE::CENTER, false );
    }
    const std::string hint = env.m_touch ? L( "Tasten tippen · „OK“: fertig · Zurück-Kreis: abbrechen", "Tap the keys · “OK”: done · Back circle: cancel" )
                             : env.m_in && env.m_in->m_gamepad ? L( "A Taste · X löschen · Start fertig · B abbrechen", "A key · X delete · Start done · B cancel" )
                                                             : L( "Tippen oder Tasten wählen · Eingabe: fertig · Esc: abbrechen", "Type or pick keys · Enter: done · Esc: cancel" );
    ui.text( hint, p.x + p.width * 0.5f, p.y + p.height - S( 44 ), S( 19 ), Soft, AlignE::CENTER, false );
    (void)W, (void)H;
}

void Menu::rewardRows( std::vector<RowS> &r, SettingsS &st )
{
    RowS h;
    h.m_label = L( "Album-Belohnungen", "Album rewards" );
    h.m_header = true;
    h.m_selectable = false;
    r.push_back( h );
    for ( int rw = 0; rw < REWARD_GOLDEN_TRAIL; ++rw )
    {
        const ThemeE theme = static_cast<ThemeE>( rw );
        const int    n = static_cast<int>( themeCritters( theme ).size() ), found = themeCrittersFound( theme );
        if ( rewardCourse( rw ) < 0 ) continue;
        RowS row;
        row.m_label = TextFormat( L( "%s: %d von %d Tieren", "%s: %d of %d animals" ), rewardCourseName( rw ).c_str(), found, n );
        row.m_value = albumRewardEarned( rw ) ? L( "verdient", "earned" ) : "";
        row.m_chip = albumRewardEarned( rw ) ? Sun : Color{ 210, 200, 184, 255 };
        row.m_bar = n > 0 ? static_cast<float>( found ) / n : 0.0f;
        row.m_id = RewardRowId + rw;
        r.push_back( row );
    }
    RowS gold;
    const bool open = albumRewardOpen( REWARD_GOLDEN_TRAIL );
    gold.m_label = L( "Goldene Ballspur", "Golden ball trail" );
    gold.m_value = open ? ( st.m_goldenTrail ? L( "an", "on" ) : L( "aus", "off" ) ) : TextFormat( "%d / %d", critterAlbumFound(), critterAlbumCount() );
    gold.m_arrows = open;
    gold.m_chip = albumRewardEarned( REWARD_GOLDEN_TRAIL ) ? Sun : Color{ 210, 200, 184, 255 };
    gold.m_id = RewardRowId + REWARD_GOLDEN_TRAIL;
    gold.m_act = [&st, open]( int )
    {
        if ( open ) st.m_goldenTrail = !st.m_goldenTrail;
    };
    r.push_back( gold );
    // The sticker book's own rewards (Stickers.h): a moment page full, the whole book full.
    for ( int rw = REWARD_GOLDEN_TRAIL + 1; rw < REWARD_COUNT; ++rw )
    {
        RowS row;
        int  page = -1;
        for ( int p = 0; p < stickerPageCount(); ++p )
            if ( stickerPage( p ).m_reward == rw ) page = p;
        if ( rw == REWARD_STICKER_FRAME )
        {
            row.m_label = TextFormat( L( "Ganzes Heft: %d von %d Seiten", "The whole book: %d of %d pages" ), stickerBookPages( true ), stickerBookPages( false ) );
            row.m_bar = stickerBookPages( false ) > 0 ? static_cast<float>( stickerBookPages( true ) ) / stickerBookPages( false ) : 0.0f;
        }
        else if ( page >= 0 )
        {
            const StickerPageS &pg = stickerPage( page );
            const int           n = static_cast<int>( pg.m_stickers.size() ), found = stickerPageFound( page );
            row.m_label = TextFormat( L( "%s: %d von %d Stickern", "%s: %d of %d stickers" ), L( pg.m_nameDe.c_str(), pg.m_nameEn.c_str() ), found, n );
            row.m_bar = n > 0 ? static_cast<float>( found ) / n : 0.0f;
        }
        else
            continue;
        row.m_value = albumRewardEarned( rw ) ? L( "verdient", "earned" ) : "";
        row.m_chip = albumRewardEarned( rw ) ? Sun : Color{ 210, 200, 184, 255 };
        row.m_id = RewardRowId + rw;
        r.push_back( row );
    }
}

bool Menu::drawRewardSide( const MenuEnvS &env, Rectangle side, int id ) const
{
    if ( id < RewardRowId ) return false;
    const Ui           &ui = *env.m_ui;
    const int           rw = id - RewardRowId;
    const AlbumRewardS &a = albumReward( rw );
    float               y = side.y + S( 24 );
    const float         x = side.x + S( 28 ), w = side.width - S( 56 );
    const bool  book = rw > REWARD_GOLDEN_TRAIL;   // the sticker book's own (Stickers.h)
    int         page = -1;
    for ( int p = 0; p < stickerPageCount() && book; ++p )
        if ( stickerPage( p ).m_reward == rw ) page = p;
    ui.text( rw == REWARD_GOLDEN_TRAIL ? std::string( L( "Belohnung für alle Tiere im Album", "Reward for every animal in the album" ) )
             : rw == REWARD_STICKER_FRAME ? std::string( L( "Belohnung für das ganze Stickerheft", "Reward for the whole sticker book" ) )
             : page >= 0 ? TextFormat( L( "Belohnung für die Seite „%s“", "Reward for the page \"%s\"" ), L( stickerPage( page ).m_nameDe.c_str(), stickerPage( page ).m_nameEn.c_str() ) )
                         : TextFormat( L( "Belohnung für alle Tiere in %s", "Reward for every animal in %s" ), rewardCourseName( rw ).c_str() ),
             x, y, S( 18 ), Soft, AlignE::LEFT, false );
    y += S( 26 );
    ui.text( L( a.m_nameDe, a.m_nameEn ), x, y, S( 38 ), Ink, AlignE::LEFT, false );
    y += S( 56 );
    for ( const std::string &l : wrap( ui, L( a.m_descDe, a.m_descEn ), S( 22 ), w ) )
    {
        ui.text( l, x, y, S( 22 ), Soft, AlignE::LEFT, false );
        y += S( 29 );
    }
    y += S( 8 );
    const bool earned = albumRewardEarned( rw ), open = albumRewardOpen( rw );
    const char *state = earned ? L( "Verdient – schön!", "Earned – lovely!" )
                        : open ? ( book ? L( "Album-Belohnung · mit „Alles freigeschaltet“ schon zu sehen", "Album reward · on show already (everything unlocked)" )
                                        : L( "Album-Belohnung · mit „Alles freigeschaltet“ schon tragbar", "Album reward · wearable already (everything unlocked)" ) )
                               : L( "Noch nicht verdient", "Not earned yet" );
    for ( const std::string &l : wrap( ui, state, S( 21 ), w ) )
    {
        ui.text( l, x, y, S( 21 ), earned ? Leaf : Color{ 180, 130, 40, 255 }, AlignE::LEFT, false );
        y += S( 28 );
    }
    y += S( 10 );
    if ( book )
    {
        // The page's stickers (or the book's pages) by name, in two columns.
        std::vector<std::pair<std::string, bool>> items;
        if ( page >= 0 )
            for ( const StickerS &st : stickerPage( page ).m_stickers )
                items.push_back( { stickerFound( st.m_id ) ? L( st.m_nameDe.c_str(), st.m_nameEn.c_str() ) : "???", stickerFound( st.m_id ) } );
        else
            for ( int p = 0; p < stickerPageCount(); ++p )
                if ( !stickerPage( p ).m_extra ) items.push_back( { L( stickerPage( p ).m_nameDe.c_str(), stickerPage( p ).m_nameEn.c_str() ), stickerPageComplete( p ) } );
        const int rowsN = ( static_cast<int>( items.size() ) + 1 ) / 2;
        for ( size_t i = 0; i < items.size(); ++i )
        {
            const float cx = x + ( static_cast<int>( i ) / rowsN ) * w * 0.5f, cy = y + ( static_cast<int>( i ) % rowsN ) * S( 27 );
            if ( cy + S( 27 ) > side.y + side.height - S( 10 ) ) continue;
            DrawCircleV( { cx + S( 7 ), cy + S( 11 ) }, S( 6 ), items[i].second ? Leaf : Color{ 210, 200, 184, 255 } );
            ui.text( items[i].first, cx + S( 20 ), cy, S( 19 ), items[i].second ? Ink : Soft, AlignE::LEFT, false );
        }
        return true;
    }
    std::vector<int> kinds;
    if ( rw == REWARD_GOLDEN_TRAIL )
        for ( int i = 0; i < critterAlbumCount(); ++i ) kinds.push_back( i );
    else
        kinds = themeCritters( static_cast<ThemeE>( rw ) );
    // The animals: found ones by name, the others as "???", in two columns.
    const float colW = w * 0.5f, lineH = rw == REWARD_GOLDEN_TRAIL ? S( 24 ) : S( 30 ), size = rw == REWARD_GOLDEN_TRAIL ? S( 18 ) : S( 21 );
    const int   rows = ( static_cast<int>( kinds.size() ) + 1 ) / 2;
    for ( size_t i = 0; i < kinds.size(); ++i )
    {
        const CritterAlbumEntryS e = critterAlbumEntry( kinds[i] );
        const bool               found = albumFound( "critter:" + e.m_id );
        const float              cx = x + ( static_cast<int>( i ) / rows ) * colW, cy = y + ( static_cast<int>( i ) % rows ) * lineH;
        if ( cy + lineH > side.y + side.height - S( 10 ) ) continue;
        DrawCircleV( { cx + S( 7 ), cy + size * 0.55f }, S( 6 ), found ? Leaf : Color{ 210, 200, 184, 255 } );
        ui.text( found ? L( e.m_nameDe.c_str(), e.m_nameEn.c_str() ) : "???", cx + S( 20 ), cy, size, found ? Ink : Soft, AlignE::LEFT, false );
    }
    return true;
}

}   // namespace evergreen
