/**
 * @file Rivals.cpp
 * @brief The rivals' registry and the sixteen rivals of the Evergreen Tour.
 * @author Rene Weller
 */
#include "Rivals.h"

#include "Lang.h"

#include <algorithm>

namespace evergreen
{

namespace
{

/** @return the registered makers */
std::vector<std::vector<RivalS> ( * )()> &makers()
{
    static std::vector<std::vector<RivalS> ( * )()> m;
    return m;
}

/** @return the rivals, sorted */
const std::vector<RivalS> &rivals()
{
    static std::vector<RivalS> r;
    static bool                built = false;
    if ( !built )
    {
        built = true;
        for ( auto make : makers() )
            for ( RivalS &x : make() ) r.push_back( x );
        std::stable_sort( r.begin(), r.end(), []( const RivalS &a, const RivalS &b ) { return a.m_order < b.m_order; } );
    }
    return r;
}

/** @brief One rival in a line. */
RivalS make( int order, const char *id, const char *de, const char *en, const char *lineDe, const char *lineEn, const char *look,
             SkillLevelE level, float shift, RivalStyleE style, Color shirt, Color trousers, Color cap, Color accent )
{
    RivalS r;
    r.m_order = order;
    r.m_id = id;
    r.m_nameDe = de;
    r.m_nameEn = en;
    r.m_lineDe = lineDe;
    r.m_lineEn = lineEn;
    r.m_look = look;
    r.m_level = level;
    r.m_skillShift = shift;
    r.m_style = style;
    r.m_shirt = shirt;
    r.m_trousers = trousers;
    r.m_cap = cap;
    r.m_accent = accent;
    return r;
}

/** @return the tour's own sixteen */
std::vector<RivalS> tourRivals()
{
    using Lv = SkillLevelE;
    using St = RivalStyleE;
    return {
        // Beginners: just happy to be out.
        make( 0, "paula", "Paula", "Paula", "Hat erst im Frühling angefangen und jubelt über jeden Ball in der Luft.",
              "Took it up this spring and cheers every ball that gets airborne.", "tilda", Lv::BEGINNER, 0.0f, St::STREAKY,
              { 250, 170, 190, 255 }, { 240, 236, 226, 255 }, { 255, 255, 255, 255 }, { 255, 220, 230, 255 } ),
        make( 1, "konrad", "Opa Konrad", "Grandpa Konrad", "Spielt seit vierzig Jahren, aber nur sonntags nach dem Kuchen.",
              "Has played for forty years, but only on Sundays after cake.", "hinnerk", Lv::BEGINNER, 0.02f, St::STEADY,
              { 150, 120, 90, 255 }, { 96, 84, 70, 255 }, { 120, 100, 80, 255 }, { 236, 222, 196, 255 } ),
        make( 2, "imke", "Imke", "Imke", "Geht nie ohne ihren Dackel Krümel auf die Runde.", "Never goes round without her dachshund Krümel.",
              "frieda", Lv::BEGINNER, -0.01f, St::SHORT_GAME, { 120, 190, 170, 255 }, { 70, 80, 100, 255 }, { 240, 234, 220, 255 },
              { 250, 250, 240, 255 } ),
        make( 3, "fiete", "Fiete", "Fiete", "Schlägt mit voller Kraft – wohin, ist erst mal Nebensache.",
              "Swings with all his might – where it goes can wait.", "mats", Lv::BEGINNER, 0.0f, St::LONG, { 240, 200, 60, 255 },
              { 60, 90, 140, 255 }, { 60, 90, 140, 255 }, { 250, 250, 250, 255 } ),
        // Club players: a handicap and a thermos.
        make( 4, "henrike", "Henrike", "Henrike", "Clubmeisterin der Senioren, die Thermoskanne immer dabei.",
              "Seniors' club champion, never without her flask of tea.", "selma", Lv::CLUB, 0.01f, St::STEADY, { 130, 70, 110, 255 },
              { 230, 224, 210, 255 }, { 250, 248, 240, 255 }, { 220, 190, 210, 255 } ),
        make( 5, "jasper", "Jasper", "Jasper", "Imker – besucht nach der Runde seine Bienen im Kirschgarten.",
              "A beekeeper who visits his bees in the cherry orchard after a round.", "bruno", Lv::CLUB, 0.0f, St::LONG,
              { 246, 190, 40, 255 }, { 50, 50, 56, 255 }, { 40, 40, 44, 255 }, { 250, 230, 120, 255 } ),
        make( 6, "wiebke", "Wiebke", "Wiebke", "Füttert nach jeder Runde die Enten am Silbersee.", "Feeds the ducks at the Silver Lake after every round.",
              "juna", Lv::CLUB, 0.0f, St::STREAKY, { 90, 160, 220, 255 }, { 250, 250, 246, 255 }, { 250, 250, 246, 255 },
              { 200, 230, 250, 255 } ),
        make( 7, "matteo", "Matteo", "Matteo", "Chippt wie ein Zauberer und erzählt gern davon.", "Chips like a wizard and loves to tell you about it.",
              "mats", Lv::CLUB, -0.01f, St::SHORT_GAME, { 200, 70, 60, 255 }, { 230, 220, 196, 255 }, { 250, 250, 250, 255 },
              { 250, 240, 230, 255 } ),
        // Good players: the low handicappers.
        make( 8, "greta", "Greta", "Greta", "Liest Grüns, wie andere Leute Bücher lesen.", "Reads greens the way other people read books.", "tilda",
              Lv::GOOD, 0.0f, St::SHORT_GAME, { 70, 120, 90, 255 }, { 236, 230, 214, 255 }, { 70, 120, 90, 255 }, { 240, 220, 160, 255 } ),
        make( 9, "bo", "Bo", "Bo", "Ein sanfter Hüne, der den Ball bis zum Horizont schickt.", "A gentle giant who sends the ball to the horizon.",
              "ole", Lv::GOOD, 0.0f, St::LONG, { 70, 110, 180, 255 }, { 200, 190, 170, 255 }, { 250, 250, 250, 255 }, { 250, 210, 110, 255 } ),
        make( 10, "ilse", "Ilse", "Ilse", "Pfeift beim Putten leise ein Lied vor sich hin.", "Whistles a little tune to herself while she putts.",
              "frieda", Lv::GOOD, 0.01f, St::STEADY, { 236, 150, 90, 255 }, { 90, 70, 60, 255 }, { 250, 246, 236, 255 }, { 250, 230, 200, 255 } ),
        make( 11, "kalle", "Kalle", "Kalle", "Mal Birdie, mal Bunker – mit ihm wird es nie langweilig.",
              "Sometimes a birdie, sometimes a bunker – never a dull round with him.", "hinnerk", Lv::GOOD, 0.01f, St::STREAKY,
              { 110, 170, 80, 255 }, { 60, 66, 74, 255 }, { 220, 90, 70, 255 }, { 250, 250, 250, 255 } ),
        // Pros: the tour's best, and the kindest about it.
        make( 12, "marlene", "Marlene", "Marlene", "Hat auf allen acht Plätzen gewonnen und ist trotzdem ganz bescheiden.",
              "Has won on all eight courses and is still as modest as can be.", "selma", Lv::PRO, 0.0f, St::STEADY, { 40, 60, 90, 255 },
              { 236, 232, 222, 255 }, { 236, 232, 222, 255 }, { 200, 170, 90, 255 } ),
        make( 13, "anouk", "Anouk", "Anouk", "Ihre Drives sind so lang, wie ihr Lachen laut ist.", "Her drives are as long as her laugh is loud.",
              "juna", Lv::PRO, 0.0f, St::LONG, { 230, 90, 130, 255 }, { 40, 44, 56, 255 }, { 40, 44, 56, 255 }, { 250, 200, 220, 255 } ),
        make( 14, "theo", "Theo", "Theo", "Früher Platzwart – er kennt jeden Grashalm beim Namen.", "A former greenkeeper who knows every blade of grass by name.",
              "bruno", Lv::PRO, -0.01f, St::SHORT_GAME, { 96, 130, 60, 255 }, { 120, 96, 70, 255 }, { 96, 130, 60, 255 },
              { 230, 220, 180, 255 } ),
        make( 15, "smilla", "Smilla", "Smilla", "Spielt am liebsten im Morgennebel – der Reiher am Ufer schaut ihr zu.",
              "Loves to play in the morning mist, with the heron on the bank watching.", "frieda", Lv::PRO, 0.0f, St::STREAKY,
              { 170, 150, 220, 255 }, { 240, 238, 232, 255 }, { 240, 238, 232, 255 }, { 220, 210, 250, 255 } ),
    };
}

const RivalRegistrarS g_tour( &tourRivals );   ///< registers the tour's rivals

}   // namespace

const char *rivalStyleName( RivalStyleE s )
{
    switch ( s )
    {
    case RivalStyleE::LONG: return L( "Longhitter", "Long hitter" );
    case RivalStyleE::SHORT_GAME: return L( "Kurzspiel-Künstler", "Short-game artist" );
    case RivalStyleE::STEADY: return L( "Beständig", "Steady" );
    case RivalStyleE::STREAKY: return L( "Launisch", "Streaky" );
    default: return "";
    }
}

RivalRegistrarS::RivalRegistrarS( std::vector<RivalS> ( *make )() )
{
    makers().push_back( make );
}

int rivalCount()
{
    return static_cast<int>( rivals().size() );
}

const RivalS &rival( int i )
{
    static const RivalS none{};
    const std::vector<RivalS> &r = rivals();
    if ( r.empty() ) return none;
    return r[std::clamp( i, 0, static_cast<int>( r.size() ) - 1 )];
}

int rivalIndex( const std::string &id )
{
    const std::vector<RivalS> &r = rivals();
    for ( size_t i = 0; i < r.size(); ++i )
        if ( r[i].m_id == id ) return static_cast<int>( i );
    return -1;
}

const char *rivalName( int i )
{
    const RivalS &r = rival( i );
    return L( r.m_nameDe.c_str(), r.m_nameEn.c_str() );
}

int characterIndexOf( const std::string &id )
{
    for ( int i = 0; i < characterCount(); ++i )
        if ( character( i ).m_id == id ) return i;
    return -1;
}

CharacterS rivalCharacter( int i )
{
    const RivalS &r = rival( i );
    const int     look = characterIndexOf( r.m_look );
    CharacterS    c = look >= 0 ? character( look ) : averageCharacter();
    c.m_id = "rival:" + r.m_id;
    c.m_name = rivalName( i );
    c.m_blurbDe = r.m_lineDe;
    c.m_blurbEn = r.m_lineEn;
    c.m_shirt = r.m_shirt;
    c.m_trousers = r.m_trousers;
    c.m_cap = r.m_cap;
    c.m_figure.m_top2 = r.m_accent;
    c.m_figure.m_headwear2 = r.m_accent;
    // The stats lean by style round the look's own.
    switch ( r.m_style )
    {
    case RivalStyleE::LONG: c.m_power = clampf( c.m_power + 0.14f, 0.0f, 1.0f ), c.m_accuracy = clampf( c.m_accuracy - 0.06f, 0.0f, 1.0f ); break;
    case RivalStyleE::SHORT_GAME: c.m_power = clampf( c.m_power - 0.05f, 0.0f, 1.0f ), c.m_spin = clampf( c.m_spin + 0.15f, 0.0f, 1.0f ),
                                  c.m_putting = clampf( c.m_putting + 0.12f, 0.0f, 1.0f ); break;
    case RivalStyleE::STEADY: c.m_accuracy = clampf( c.m_accuracy + 0.1f, 0.0f, 1.0f ); break;
    default: break;
    }
    return c;
}

float rivalSkill( int i )
{
    const RivalS &r = rival( i );
    return clampf( skillOf( r.m_level ) + r.m_skillShift, 0.0f, 0.99f );
}

Autopilot rivalPilot( int i, unsigned seed )
{
    const RivalS &r = rival( i );
    Autopilot     a( rivalSkill( i ), seed );
    PlayStyleS    s;
    switch ( r.m_style )
    {
    case RivalStyleE::LONG: s.m_fullShots = 1.05f, s.m_shortGame = 1.08f; break;
    case RivalStyleE::SHORT_GAME: s.m_fullShots = 1.1f, s.m_shortGame = 0.75f, s.m_putting = 0.85f; break;
    case RivalStyleE::STEADY: s.m_mistakes = 0.35f, s.m_fullShots = 0.97f; break;
    case RivalStyleE::STREAKY: s.m_streaky = 1.0f, s.m_mistakes = 1.3f, s.m_fullShots = 0.95f, s.m_putting = 0.95f; break;
    default: break;
    }
    a.setStyle( s );
    return a;
}

}   // namespace evergreen
