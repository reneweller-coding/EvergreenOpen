/**
 * @file GhostPlay.cpp
 * @brief The ghost in the game: following the round, drawing the translucent ball, the line under the hole panel.
 * @author Rene Weller
 */
#include "GhostPlay.h"

#include "Achievements.h"
#include "Critters.h"
#include "Events.h"
#include "GameHud.h"
#include "Ghost.h"
#include "HudStyle.h"
#include "Lang.h"
#include "MenuUtil.h"
#include "MeshBuilder.h"
#include "Records.h"
#include "Showcase.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace evergreen
{

namespace
{

using namespace menu;

/** @brief What goes on. */
struct GhostStateS
{
    const SettingsS *m_settings = nullptr;   ///< the option (nullptr: no round)
    bool             m_record = false;       ///< the round is recorded
    bool             m_show = false;         ///< the ghost may fly in it
    std::string      m_key;                  ///< the ghost's name (ghostKey(), "daily", "late")
    int              m_day = 0;              ///< the daily round's date (0: another round)
    size_t           m_holes = 0;            ///< the round's holes
    int              m_players = 1;          ///< its players
    bool             m_computer[4] = {};     ///< played by the computer (never recorded)
    GhostRecorder    m_rec[4];               ///< the round as it is played
    Vector3          m_last[4] = {};         ///< each ball a frame ago (where it was lost)
    GhostRunS        m_ghost;                ///< the player's own ghost
    GhostRunS        m_friend;               ///< a friend's, played against (no holes: none): it flies instead of the own one
    std::string      m_friendName;           ///< whose
    Vector2          m_label{};              ///< where that name goes this frame (screen pixels)
    float            m_labelSeen = 0.0f;     ///< how clearly (0: not at all)
    int              m_hole = -1;            ///< the hole played
    int              m_checked = -1;         ///< the hole m_fits is about
    bool             m_fits = true;          ///< the ghost played the hole as it is now (ghostFits())
    int              m_shots = 0;            ///< shots the player has struck on it
    float            m_time = 0.0f;          ///< seconds since the last one was struck
};

GhostStateS g_g;           ///< the ghost
ShareGhostS g_challenge;   ///< a friend's ghost that the next round is played against (no holes: none)

/** @return the ghost that flies: the friend's, else the player's own */
const GhostRunS &flying()
{
    return g_g.m_friend.m_holes.empty() ? g_g.m_ghost : g_g.m_friend;
}

/** @return the ghost's hole, or nullptr */
const GhostHoleS *ghostHole()
{
    return flying().hole( g_g.m_hole );
}

/**
 * @brief How the round stands against the ghost.
 * @param[in] round  the round
 * @return the line ("" when there is no ghost)
 */
std::string standing( const RoundS &round )
{
    const GhostRunS  &run = flying();
    const std::string who = g_g.m_friendName;
    const size_t      done = round.m_card[0].size();
    if ( done == 0 )
        return who.empty() ? TextFormat( L( "Geist: %d Schläge", "Ghost: %d strokes" ), run.strokes() )
                           : TextFormat( L( "Gegen %s: %d Schläge", "Against %s: %d strokes" ), who.c_str(), run.strokes() );
    const int d = round.total( 0 ) - run.strokes( done );
    if ( who.empty() )
        return d == 0  ? std::string( L( "Gleichauf mit dem Geist", "Level with the ghost" ) )
               : d < 0 ? std::string( TextFormat( L( "%d vor dem Geist", "%d ahead of the ghost" ), -d ) )
                       : std::string( TextFormat( L( "%d hinter dem Geist", "%d behind the ghost" ), d ) );
    return d == 0  ? std::string( TextFormat( L( "Gleichauf mit %s", "Level with %s" ), who.c_str() ) )
           : d < 0 ? std::string( TextFormat( L( "%d vor %s", "%d ahead of %s" ), -d, who.c_str() ) )
                   : std::string( TextFormat( L( "%d hinter %s", "%d behind %s" ), d, who.c_str() ) );
}

/** @brief Reads the round's ghost from its file. */
void readGhost()
{
    g_g.m_ghost = GhostRunS{};
    ghostLoad( g_g.m_key, g_g.m_ghost );
    if ( g_g.m_day > 0 && g_g.m_ghost.m_date != g_g.m_day ) g_g.m_ghost = GhostRunS{};   // another day's hole
}

/** @return this player's shots are recorded (a human one, in a round that counts) */
bool recorded( int player )
{
    return g_g.m_settings && g_g.m_record && player >= 0 && player < g_g.m_players && !g_g.m_computer[player];
}

/** @brief The little ghost over the ball, one unit tall, looking along +z. */
const Mesh &littleGhost()
{
    static Mesh mesh{};
    if ( mesh.vertexCount == 0 )
    {
        const Color top = { 250, 252, 255, 255 }, low = { 206, 218, 246, 255 }, dark = { 64, 72, 104, 255 },
                    blush = { 246, 190, 204, 255 };
        MeshBuilder mb;
        // A round head running down into a skirt with a wavy hem: rings from the crown down.
        const int seg = 20, rings = 9;
        auto      at = [&]( int i, int j )
        {
            const float a = 2.0f * Pi * i / seg, v = static_cast<float>( j ) / rings;
            const float hem = v > 0.99f ? 0.07f * std::cos( a * 5.0f ) : 0.0f;
            const float r = v < 0.45f ? 0.34f * std::sin( v / 0.45f * Pi * 0.5f ) : 0.34f + 0.07f * ( v - 0.45f );
            const float y = v < 0.45f ? 1.0f - 0.36f * ( 1.0f - std::cos( v / 0.45f * Pi * 0.5f ) )
                                      : 0.64f - 0.62f * ( v - 0.45f ) / 0.55f;
            return Vector3{ std::sin( a ) * r, y + hem, std::cos( a ) * r * 0.86f };
        };
        for ( int j = 0; j < rings; ++j )
            for ( int i = 0; i < seg; ++i )
            {
                const Vector3 a = at( i, j ), b = at( i + 1, j ), c = at( i + 1, j + 1 ), d = at( i, j + 1 );
                const Color   hi = mixColor( top, low, static_cast<float>( j ) / rings );
                mb.triangle( a, d, c, hi );
                mb.triangle( a, c, b, hi );
            }
        for ( float s : { -1.0f, 1.0f } )
        {
            blob( mb, { s * 0.12f, 0.68f, 0.29f }, { 0.052f, 0.085f, 0.05f }, dark, dark, 8, 5 );
            blob( mb, { s * 0.2f, 0.55f, 0.255f }, { 0.05f, 0.032f, 0.04f }, blush, blush, 8, 4 );
        }
        blob( mb, { 0.0f, 0.55f, 0.305f }, { 0.036f, 0.032f, 0.04f }, dark, dark, 8, 4 );
        mesh = mb.build();
    }
    return mesh;
}

/** @return the ghost's ball */
const Mesh &ghostBall()
{
    static Mesh mesh{};
    if ( mesh.vertexCount == 0 )
    {
        MeshBuilder mb;
        blob( mb, { 0, 0, 0 }, { BallRadius, BallRadius, BallRadius }, { 255, 255, 255, 255 }, { 196, 210, 246, 255 },
              16, 10 );
        mesh = mb.build();
    }
    return mesh;
}

/** @brief The line under the hole panel: how the player stands against the ghost. */
void drawGhostHud( const HudContextS &h )
{
    if ( !ghostShown() || !h.m_hole || h.m_intro >= 0.0f || ( h.m_show && h.m_show->replaying() ) || eventDaily() )
        return;
    if ( !h.m_round ) return;
    const std::string line = standing( *h.m_round );
    const Ui       &ui = *h.m_ui;
    const Rectangle r = h.m_slim ? hud::slip( h, { { line, hud::Cream, 19.0f } }, 26.0f )
                                 : holeLineRect( h, S( 136 ), S( 300 ), S( 40 ), ui.width( line, S( 21 ) ) + S( 60 ) );
    if ( !h.m_slim ) ui.panel( r, { 252, 247, 236, 205 } );
    // A tiny ghost before it.
    const Vector2 c = h.m_slim ? Vector2{ r.x + S( 25 ), r.y + r.height * 0.5f - S( 2 ) } : Vector2{ r.x + S( 28 ), r.y + S( 18 ) };
    const Color   body = { 168, 184, 226, 255 };
    DrawCircleV( c, S( 9 ), body );
    DrawRectangleRec( { c.x - S( 9 ), c.y, S( 18 ), S( 8 ) }, body );
    for ( int i = -1; i <= 1; ++i ) DrawCircleV( { c.x + i * S( 6 ), c.y + S( 8 ) }, S( 3 ), body );
    for ( float s : { -1.0f, 1.0f } ) DrawCircleV( { c.x + s * S( 3.4f ), c.y - S( 1 ) }, S( 1.9f ), Ink );
    if ( !h.m_slim ) ui.text( line, r.x + S( 48 ), r.y + S( 8 ), S( 21 ), Ink, AlignE::LEFT, false );
}

/** @brief The friend's name over their ball. */
void drawGhostName( const HudContextS &h )
{
    if ( !ghostShown() || g_g.m_labelSeen <= 0.02f || g_g.m_friendName.empty() || h.m_photo || ( h.m_show && h.m_show->replaying() ) ) return;
    const Ui     &ui = *h.m_ui;
    const InsetS  in = Ui::inset();
    const float   size = S( 19 ), w = ui.width( g_g.m_friendName, size ) + S( 20 );
    const Vector2 p = { g_g.m_label.x - in.m_left, g_g.m_label.y - in.m_top };
    // It leaves the picture along with the ball, fading at the edge.
    const float   edge = std::min( std::min( p.x, Ui::viewW() - p.x ), std::min( p.y, Ui::viewH() - p.y ) );
    const float   seen = g_g.m_labelSeen * std::clamp( edge / S( 40 ), 0.0f, 1.0f );
    if ( seen <= 0.02f ) return;
    const auto a = [&]( int v ) { return static_cast<unsigned char>( static_cast<float>( v ) * seen ); };
    if ( h.m_slim )
    {
        hud::glass( { p.x - w * 0.5f, p.y - S( 30 ), w, S( 28 ) }, seen );
        hud::textAt( ui, g_g.m_friendName, p.x, p.y - S( 16 ), size, { 206, 216, 255, a( 255 ) }, AlignE::CENTER );
        return;
    }
    ui.panel( { p.x - w * 0.5f, p.y - S( 28 ), w, S( 27 ) }, { 252, 250, 255, a( 215 ) } );
    ui.text( g_g.m_friendName, p.x, p.y - S( 25 ), size, { 84, 92, 138, a( 255 ) }, AlignE::CENTER, false );
}

const HudRegistrarS g_ghostHud( "ghost", 17, &drawGhostHud );        ///< registers the line
const HudRegistrarS g_ghostName( "ghostname", 7, &drawGhostName );   ///< registers the name, under the panels

}   // namespace

void ghostRoundStart( const RoundS &round, const SettingsS &s, bool counts, bool demo )
{
    ghostRoundEnd();
    const ShareGhostS against = std::move( g_challenge );   // for this round or for none
    g_challenge = ShareGhostS{};
    const DailyS *daily = eventDaily();
    if ( eventKind() != EventKindE::NONE && !daily ) return;   // a tournament, a match or a drill has rules of its own
    // A day of the week caught up keeps its ghost beside today's.
    const std::string key = daily ? ( daily->m_date == todayDate() ? "daily" : "late" ) : ghostKey( course( round.m_course ).m_id, roundLength( round ) );
    if ( key.empty() ) return;
    const char *env = std::getenv( "EVERGREEN_GHOST_TEST" );
    const bool  test = env && *env && *env != '0';
    g_g.m_settings = &s;
    g_g.m_record = test || ( counts && ( daily || !round.m_practice ) );
    g_g.m_show = round.m_players == 1 && ( test || !demo );
    g_g.m_holes = round.m_holes.size();
    g_g.m_players = std::clamp( round.m_players, 1, 4 );
    const int date = daily ? daily->m_date : todayDate();
    for ( int p = 0; p < g_g.m_players; ++p )
    {
        g_g.m_computer[p] = round.m_computer[p];
        g_g.m_rec[p].start( key, date, s.m_difficulty );
    }
    g_g.m_key = key;
    g_g.m_day = daily ? date : 0;
    readGhost();
    if ( !against.m_run.m_holes.empty() && against.m_run.m_key == ( daily ? "daily" : key ) && ( !daily || against.m_run.m_date == date ) )
    {
        g_g.m_friend = against.m_run;
        g_g.m_friendName = against.m_name;
    }
}

void ghostChallenge( const ShareGhostS &g )
{
    g_challenge = g;
}

bool ghostChallengeOn()
{
    return !g_challenge.m_run.m_holes.empty();
}

std::string ghostFriendLine( const RoundS &round )
{
    return g_g.m_friendName.empty() || !ghostShown() ? "" : standing( round );
}

void ghostRestored()
{
    if ( g_g.m_settings ) readGhost();
}

void ghostRoundEnd()
{
    g_g = GhostStateS{};
}

void ghostHoleStart( int hole, int par )
{
    if ( !g_g.m_settings ) return;
    g_g.m_hole = hole;
    g_g.m_shots = 0;
    g_g.m_time = 0.0f;
    for ( int p = 0; p < g_g.m_players; ++p )
        if ( recorded( p ) ) g_g.m_rec[p].holeStart( hole, par );
}

void ghostStrike( int player, Vector3 from )
{
    if ( !g_g.m_settings ) return;
    if ( recorded( player ) ) g_g.m_rec[player].strike( from );
    g_g.m_last[std::clamp( player, 0, 3 )] = from;
    ++g_g.m_shots;
    g_g.m_time = 0.0f;
}

void ghostFlight( int player, float dt, Vector3 ball, const std::vector<BallEventS> &events, OutcomeE outcome )
{
    if ( !g_g.m_settings ) return;
    g_g.m_time += dt;
    if ( !recorded( player ) ) return;
    GhostRecorder &rec = g_g.m_rec[player];
    Vector3       &last = g_g.m_last[player];
    // A lost ball already lies where it is dropped: its path ends where it was lost.
    const bool lost = outcome == OutcomeE::WATER || outcome == OutcomeE::OB || outcome == OutcomeE::PICKUP;
    if ( !lost ) last = ball;
    bool keep = false;
    for ( const BallEventS &e : events )
    {
        if ( e.m_kind == BallEventE::SPLASH ) last = e.m_pos;
        if ( e.m_kind == BallEventE::LAND || e.m_kind == BallEventE::BOUNCE || e.m_kind == BallEventE::TRUNK ||
             e.m_kind == BallEventE::FLAGSTICK )
        {
            keep = true;
            if ( !lost ) last = e.m_pos;
        }
    }
    rec.step( dt, last, keep );
    if ( outcome != OutcomeE::NONE )
        rec.shotEnd( lost ? last : ball, outcome == OutcomeE::HOLED,
                     outcome == OutcomeE::WATER || outcome == OutcomeE::OB );
}

void ghostUpdate( float dt )
{
    if ( g_g.m_settings && g_g.m_shots > 0 ) g_g.m_time += dt;
}

void ghostTakeBack( int player )
{
    if ( !g_g.m_settings ) return;
    if ( recorded( player ) ) g_g.m_rec[player].takeBack();
    g_g.m_shots = std::max( 0, g_g.m_shots - 1 );
    g_g.m_time = 1000.0f;   // the shot before is long over
}

void ghostHoleDone( int player, int strokes )
{
    if ( recorded( player ) ) g_g.m_rec[player].holeDone( strokes );
}

void ghostRoundDone()
{
    for ( int p = 0; g_g.m_settings && p < g_g.m_players; ++p )
    {
        if ( !recorded( p ) ) continue;
        const GhostRunS &run = g_g.m_rec[p].run();
        if ( run.m_holes.size() == g_g.m_holes && ghostBetter( run, g_g.m_ghost ) && ghostSave( run ) )
            g_g.m_ghost = run;
    }
    if ( g_g.m_settings && !g_g.m_friend.m_holes.empty() && recorded( 0 ) && g_g.m_rec[0].run().m_holes.size() == g_g.m_friend.m_holes.size() )
    {
        const int         d = g_g.m_rec[0].run().strokes() - g_g.m_friend.strokes();
        const std::string who = g_g.m_friendName;
        toastShow( d < 0    ? TextFormat( d == -1 ? L( "%d Schlag vor %s!", "%d stroke ahead of %s!" ) : L( "%d Schläge vor %s!", "%d strokes ahead of %s!" ), -d, who.c_str() )
                   : d == 0 ? TextFormat( L( "Gleichauf mit %s", "Level with %s" ), who.c_str() )
                            : TextFormat( d == 1 ? L( "%s war %d Schlag besser", "%s was %d stroke better" ) : L( "%s war %d Schläge besser", "%s was %d strokes better" ), who.c_str(), d ),
                   d < 0 ? L( "Schick deinen Geist zurück!", "Send your ghost back!" ) : d == 0 ? L( "Eine Revanche?", "A rematch?" ) : L( "Beim nächsten Mal!", "Next time!" ), Leaf );
    }
    ghostRoundEnd();
}

bool ghostShown()
{
    return g_g.m_settings && g_g.m_show && ( !g_g.m_friend.m_holes.empty() || ( g_g.m_settings->m_ghost && !g_g.m_ghost.m_holes.empty() ) );
}

void ghostDraw( Renderer &r, const Camera3D &cam, const Terrain &terrain, Vector3 ball, bool putting, float time )
{
    if ( !r.inShadowPass() ) g_g.m_labelSeen = 0.0f;
    const GhostHoleS *hole = ghostShown() ? ghostHole() : nullptr;
    if ( !hole || g_g.m_shots <= 0 || g_g.m_shots > static_cast<int>( hole->m_shots.size() ) || r.inShadowPass() )
        return;
    // A ghost from before the hole was laid out anew stays away on this hole: it would fly through hills and trees.
    if ( g_g.m_checked != g_g.m_hole ) g_g.m_checked = g_g.m_hole, g_g.m_fits = ghostFits( *hole, terrain );
    if ( !g_g.m_fits ) return;
    const GhostShotS &shot = hole->m_shots[g_g.m_shots - 1];
    const float       rest = g_g.m_time - shot.duration();   // seconds since it came to rest (negative: under way)
    Vector3           at = shot.at( g_g.m_time );
    float             alpha = 1.0f;
    if ( shot.m_holed ) alpha = 1.0f - smooth01( ( rest - 0.3f ) / 0.8f );   // gone in the cup
    if ( shot.m_lost )
    {
        // Lost, then lying where the next one is played from.
        const bool next = g_g.m_shots < static_cast<int>( hole->m_shots.size() );
        alpha = 1.0f - smooth01( rest / 0.7f );
        if ( rest > 0.9f && next )
        {
            at = hole->m_shots[g_g.m_shots].at( 0.0f );
            alpha = smooth01( ( rest - 0.9f ) / 0.7f );
        }
    }
    at.y = std::max( at.y,
                     terrain.heightAt( at.x, at.z ) +
                         ( shot.m_holed && rest > -0.4f ? -0.1f : BallRadius ) );   // the ground may have changed since
    // Never on the player's ball, never in front of the lens; faint while putting.
    const float far = Vector3Distance( cam.position, at );
    alpha *= smooth01( ( Vector3Distance( at, ball ) - 0.3f ) / 1.2f ) * smooth01( ( far - 1.2f ) / 2.0f ) *
             ( putting ? 0.7f : 1.0f );
    if ( alpha <= 0.02f ) return;
    const float s = clampf( far / 9.0f, 1.0f, 7.0f );
    auto        see = [&]( float a ) { return static_cast<unsigned char>( clampf( a * alpha, 0.0f, 255.0f ) ); };
    // The path of the last second.
    if ( rest < 0.6f && !putting )
    {
        Vector3 tail[13];
        int     n = 0;
        for ( int k = 12; k >= 0; --k )
            if ( const float t = g_g.m_time - 0.08f * k; t > 0.0f )
            {
                const Vector3 p = shot.at( t );
                if ( Vector3Distance( p, cam.position ) > 8.0f ) tail[n++] = p;
            }
        r.drawRibbon( tail, n, 0.05f, { 214, 224, 255, see( 95.0f ) }, 0.004f, 0.0f );
    }
    const Vector3 lift = { at.x, at.y + ( s - 1.0f ) * BallRadius, at.z };
    r.drawSoftDot( lift, BallRadius * s * 2.6f, { 206, 220, 255, see( 80.0f ) } );
    r.draw( ghostBall(), LitModeE::UNLIT,
            MatrixMultiply( MatrixScale( s, s, s ), MatrixTranslate( lift.x, lift.y, lift.z ) ),
            { 236, 242, 255, see( 150.0f ) } );
    if ( const Vector3 up = { lift.x, lift.y + BallRadius * s * 2.0f + ( rest > 0.0f && !shot.m_holed && !putting ? 0.26f * s : 0.0f ), lift.z };
         !g_g.m_friendName.empty() && Vector3DotProduct( up - cam.position, cam.target - cam.position ) > 0.0f )
    {
        g_g.m_label = GetWorldToScreen( up, cam );   // the friend's name goes over it (drawGhostName())
        g_g.m_labelSeen = alpha;
    }
    if ( rest > 0.0f && !shot.m_holed && !putting )
    {
        // At rest: a little ghost floats over it and looks at the camera.
        const float in = smooth01( rest / 0.5f ), k = 0.2f * s;
        const float yaw = std::atan2( cam.position.x - at.x, cam.position.z - at.z ) + 0.25f * std::sin( time * 0.9f );
        const float y = lift.y + BallRadius * s * 2.2f + k * 0.18f * ( 1.0f + std::sin( time * 1.7f ) );
        r.draw( littleGhost(), LitModeE::UNLIT,
                MatrixMultiply( MatrixMultiply( MatrixScale( k, k, k ), MatrixRotateY( yaw ) ),
                                MatrixTranslate( at.x, y, at.z ) ),
                { 255, 255, 255, see( 165.0f * in ) } );
    }
}

}   // namespace evergreen
