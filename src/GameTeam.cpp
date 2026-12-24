/**
 * @file GameTeam.cpp
 * @brief Game's side of a team round (TeamPlay.h, GameTeam.h): the turns, the take-backs, the choice of the best ball,
 *        the partner who stands by, the high five, the partner's companion, the team's record at the end.
 * @author Rene Weller
 */
#include "GameTeam.h"

#include "Achievements.h"
#include "BallLook.h"
#include "Characters.h"
#include "Companion.h"
#include "Course.h"
#include "GolferPoses.h"
#include "Feasts.h"
#include "Friends.h"
#include "Game.h"
#include "Lang.h"
#include "Palette.h"
#include "Records.h"
#include "Stickers.h"
#include "TeamHud.h"
#include "TeamPlay.h"
#include "Voice.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace evergreen
{

namespace
{

/** @return the direction of a yaw */
Vector3 ahead( float yaw )
{
    return { std::sin( yaw ), 0.0f, std::cos( yaw ) };
}

/** @return the direction to the right hand of somebody who looks along f (the hole's +x is to the left) */
Vector3 rightOf( Vector3 f )
{
    return { -f.z, 0.0f, f.x };
}

/** @return the yaw from a to b */
float yawTo( Vector3 a, Vector3 b )
{
    return std::atan2( b.x - a.x, b.z - a.z );
}

/** @return the distance over the ground */
float flat( Vector3 a, Vector3 b )
{
    return Vector2Distance( { a.x, a.z }, { b.x, b.z } );
}

/** @return model to world of a figure (a left-hander is drawn mirrored) */
Matrix figureAt( Vector3 at, float yaw, bool mirrored )
{
    const Vector3 f = ahead( yaw ), x = { f.z, 0.0f, -f.x };
    Matrix        m = MatrixIdentity();
    m.m0 = x.x, m.m1 = x.y, m.m2 = x.z;
    m.m8 = f.x, m.m9 = f.y, m.m10 = f.z;
    m.m12 = at.x, m.m13 = at.y, m.m14 = at.z;
    return mirrored ? MatrixMultiply( MatrixScale( -1.0f, 1.0f, 1.0f ), m ) : m;
}

/**
 * @brief Somebody can stand here: inside the hole, dry, in bounds, no trunk and no low crown in the way.
 * @param[in] t     the hole
 * @param[in] p     the place
 * @param[in] sand  a bunker will do
 * @return so
 */
bool standable( const Terrain &t, Vector3 p, bool sand )
{
    const Vector2 lo = t.gridMin(), hi = t.gridMax();
    if ( p.x < lo.x + 2.0f || p.z < lo.y + 2.0f || p.x > hi.x - 2.0f || p.z > hi.y - 2.0f ) return false;
    for ( int k = 0; k < 5; ++k )
    {
        const float    x = p.x + ( k == 1 ? 0.35f : k == 2 ? -0.35f : 0.0f ), z = p.z + ( k == 3 ? 0.35f : k == 4 ? -0.35f : 0.0f );
        const SurfaceE s = t.surfaceAt( x, z );
        if ( s == SurfaceE::WATER || s == SurfaceE::OB || ( !sand && s == SurfaceE::BUNKER ) || t.waterLevelAt( x, z ) != Terrain::NoWater ) return false;
    }
    std::vector<int> near;
    t.treesNear( p.x, p.z, 7.0f, near );
    for ( int i : near )
    {
        const TreeS &tree = t.trees()[static_cast<size_t>( i )];
        const float  d = flat( tree.m_pos, p );
        if ( d < tree.m_trunk + 0.5f || ( tree.m_crownLo < 1.7f && d < tree.m_crown * 0.9f + 0.3f ) ) return false;
    }
    return true;
}

/** @brief What a partner says. */
enum class WordsE : int
{
    PRAISE,    ///< a good shot
    COMFORT,   ///< a poor one
    CLOSE,     ///< a putt that just missed
    HOLED      ///< in the hole
};

/** @return one of the partner's lines */
std::string wordsOf( WordsE w, int n )
{
    switch ( w )
    {
    case WordsE::PRAISE:
        switch ( n % 4 )
        {
        case 0: return L( "Toller Schlag!", "Great shot!" );
        case 1: return L( "Den nehmen wir!", "We'll take that!" );
        case 2: return L( "Wie gemalt!", "Pretty as a picture!" );
        default: return L( "Genau so!", "Just like that!" );
        }
    case WordsE::COMFORT:
        switch ( n % 4 )
        {
        case 0: return L( "Halb so wild!", "Never mind!" );
        case 1: return L( "Passiert den Besten.", "Happens to the best." );
        case 2: return L( "Wir machen das schon.", "We'll be fine." );
        default: return L( "Kopf hoch!", "Chin up!" );
        }
    case WordsE::CLOSE:
        switch ( n % 3 )
        {
        case 0: return L( "So knapp!", "So close!" );
        case 1: return L( "Fast drin!", "Nearly in!" );
        default: return L( "Schön hingelegt!", "Nice and close!" );
        }
    default:
        switch ( n % 3 )
        {
        case 0: return L( "Schlag ein!", "High five!" );
        case 1: return L( "Geschafft!", "We did it!" );
        default: return L( "Gutes Team!", "Good team!" );
        }
    }
}

}   // namespace

bool teamWatchPlace( const Terrain &t, Vector3 ball, Vector3 golfer, float aim, float side, bool putt, Vector3 &at )
{
    const Vector3 F = ahead( aim ), R = rightOf( F ) * side;
    const float   pin = flat( ball, t.pin() );
    // Beside the ball across from the player, a step ahead (in the picture of the camera behind the ball); else behind
    // the player's back.
    const Vector3 full[] = { ball + R * 3.0f + F * 2.2f, ball + R * 3.4f + F * 1.2f, ball + R * 3.8f + F * 3.2f, ball + R * 3.0f - F * 0.6f, golfer - R * 2.0f + F * 2.2f,
                             golfer - R * 2.4f + F * 1.0f, golfer - R * 3.0f + F * 3.4f };
    const float   on = std::min( 1.7f, pin * 0.5f );
    const float   off = lerpf( 1.35f, 1.9f, clampf( ( pin - 2.0f ) / 5.0f, 0.0f, 1.0f ) );   // a short putt's camera is nearer
    const Vector3 green[] = { ball + R * off + F * on, ball + R * 2.3f + F * ( on * 0.6f ), ball + R * 1.7f - F * 0.2f, golfer - R * 1.25f + F * ( on + 0.3f ), golfer - R * 1.6f };
    const Vector3 *cand = putt ? green : full;
    const int      n = putt ? 5 : 7;
    // A left-hander's partner stands behind their back first: across from them is the left of the picture, where the
    // hole's panel covers them.
    const int first = side < 0.0f ? ( putt ? 3 : 4 ) : 0;
    for ( int i = 0; i < n; ++i )
    {
        Vector3 p = cand[( first + i ) % n];
        p.y = t.heightAt( p.x, p.z );
        if ( !standable( t, p, false ) || std::fabs( p.y - ball.y ) > ( putt ? 0.5f : 1.1f ) || flat( p, golfer ) < 1.1f ) continue;
        if ( putt && flat( p, t.pin() ) < 0.9f ) continue;
        at = p;
        return true;
    }
    return false;
}

FivePlanS teamFivePlan( const Golfer::ArmS &a, bool aLeft, const Golfer::ArmS &b, bool bLeft, float higher )
{
    // Each uses the free hand: the right one, a left-hander's the left one. The two stand a little to that side of each
    // other, so that the hands meet beside the (large) heads and not between the noses.
    FivePlanS   p;
    const float side = aLeft ? 1.0f : -1.0f;   // the first one's free hand (+ to the left)
    const bool  same = aLeft == bLeft;
    const float hand = ( std::fabs( a.m_shoulder.x ) + std::fabs( b.m_shoulder.x ) ) * 0.5f;
    p.m_aside = side * ( same ? 0.38f : 0.26f );
    p.m_beside = p.m_aside * 0.5f + ( same ? 0.0f : side * hand );
    const float heads = a.m_front + b.m_front + 0.12f;
    p.m_apart = std::sqrt( std::max( heads * heads - p.m_aside * p.m_aside, 0.25f ) );
    p.m_share = ( a.m_reach + a.m_shoulder.z ) / ( a.m_reach + a.m_shoulder.z + b.m_reach + b.m_shoulder.z );
    // How high and how low a hand comes at a distance (the arm not quite straight); in the figure's own (mirrored) space.
    auto span = [&]( const Golfer::ArmS &m, float forward, float beside, float &low, float &high )
    {
        const float r = m.m_reach * 0.95f, dx = beside - m.m_shoulder.x, dz = forward - pose::PalmOut * m.m_hand - m.m_shoulder.z;
        const float rest = r * r - dx * dx - dz * dz;
        if ( rest <= 0.0f ) return false;
        const float mid = m.m_shoulder.y + pose::PalmAlong * m.m_hand;
        low = mid - std::sqrt( rest ), high = mid + std::sqrt( rest );
        return true;
    };
    const float ax = ( aLeft ? -1.0f : 1.0f ) * p.m_beside, bx = ( bLeft ? -1.0f : 1.0f ) * ( p.m_aside - p.m_beside );
    p.m_height = 0.0f;
    for ( float apart = p.m_apart; apart >= 0.46f; apart -= 0.025f )   // a step closer: higher hands
    {
        float la, ha, lb, hb;
        if ( !span( a, apart * p.m_share, ax, la, ha ) || !span( b, apart * ( 1.0f - p.m_share ), bx, lb, hb ) ) continue;
        const float h = std::min( { ha, hb + higher, a.m_top + 0.06f, b.m_top + higher + 0.06f } );
        if ( h < std::max( la, lb + higher ) || h <= p.m_height ) continue;
        p.m_height = h, p.m_apart = apart;
        if ( h > std::min( a.m_shoulder.y, b.m_shoulder.y + higher ) + 0.12f ) break;
    }
    return p;
}

bool Game::leftHandedOf( int p ) const
{
    p = std::clamp( p, 0, 3 );
    return ( m_demo || !m_round.m_computer[p] ) && m_settings.m_leftHanded[p];
}

void Game::teamSelect( int p )
{
    // As selectPlayer(), but the ball is the one the rules put there (m_plays), also for the same player.
    m_powerLeft[m_player] = m_powerShots;
    const float t = m_play.windTime();
    m_player = p;
    m_play = m_plays[p];
    m_play.setWindTime( t );
    m_powerShots = m_powerLeft[p];
    m_note.clear();
}

void Game::teamGoOn( const TeamStepS &step )
{
    TeamRoundS &t = teamRound();
    if ( step.m_next == TeamNextE::HOLE_DONE )
    {
        finishHole();
        return;
    }
    if ( step.m_next == TeamNextE::CHOOSE )
    {
        TeamChoiceS           &c = m_team.m_choice;
        const std::vector<int> best = teamCandidates( t, t.m_choosing, m_plays );
        std::vector<int>       order = best;
        std::sort( order.begin(), order.end() );
        c = TeamChoiceS{};
        for ( int p : order )
        {
            if ( p == best.front() ) c.m_best = c.m_pick = static_cast<int>( c.m_cards.size() );
            c.m_cards.push_back( { p, {} } );
        }
        m_screen = ScreenE::CHOICE;
        m_screenTime = 0.0f;
        m_note.clear();
        say( "", "", WHITE );   // what the last shot was called
        teamChoiceCamera();
        m_camera.snap();
        return;
    }
    teamSelect( step.m_player );
    beginShot();
    m_camera.snap();
}

void Game::teamChoiceCamera()
{
    constexpr float Fov = 45.0f;
    const Vector3   pin = m_terrain.pin();
    std::vector<Vector3> balls;
    Vector3              mid{};
    for ( const TeamCardS &c : m_team.m_choice.m_cards ) balls.push_back( m_plays[c.m_player].ballPos() ), mid = mid + balls.back();
    if ( balls.empty() ) return;
    mid = mid * ( 1.0f / static_cast<float>( balls.size() ) );
    const float   out = flat( mid, pin );
    const Vector3 F = ahead( out > 1.0f ? yawTo( mid, pin ) : yawTo( m_terrain.tee(), pin ) ), R = rightOf( F );
    if ( out < 25.0f ) balls.push_back( pin );   // near the green the hole is in the picture too
    float first = 1e9f, last = -1e9f, top = -1e9f;
    for ( const Vector3 &b : balls )
    {
        const float a = Vector3DotProduct( b - mid, F );
        first = std::min( first, a ), last = std::max( last, a ), top = std::max( top, b.y );
    }
    float back = 5.5f;   // so far back that all fit across
    for ( const Vector3 &b : balls ) back = std::max( back, std::fabs( Vector3DotProduct( b - mid, R ) ) / 0.35f - ( Vector3DotProduct( b - mid, F ) - first ) );
    float bestCost = 1e9f;
    for ( float tall : { 1.0f, 1.6f, 0.7f, 2.4f } )
    {
        // The nearest ball lies a little under the middle (the cards are below it), the farthest one still below the top.
        float         h = std::max( 1.6f, ( 0.28f * back + 0.7f ) * tall );
        const Vector3 at = mid + F * ( first - back );
        const float   ground = m_terrain.heightAt( at.x, at.z );
        while ( h > 1.6f && ( std::atan2( h, back ) - std::atan2( h, back + last - first ) ) * RadToDeg > 13.0f ) h *= 0.93f;
        const Vector3 eye = { at.x, std::max( ground + 1.2f, top + h ), at.z };
        float         cost = std::fabs( tall - 1.0f ) * 0.4f;
        for ( const Vector3 &b : balls ) cost += CameraRig::clearView( m_terrain, eye, b + Vector3{ 0.0f, 0.3f, 0.0f }, 0.1f ) ? 0.0f : 1.0f;
        if ( cost >= bestCost ) continue;
        bestCost = cost;
        const float down = std::atan2( eye.y - m_terrain.heightAt( mid.x + F.x * first, mid.z + F.z * first ), back ) - 6.5f * DegToRad;
        m_team.m_camPos = eye;
        m_team.m_camTarget = eye + F * ( 10.0f * std::cos( down ) ) - Vector3{ 0.0f, 10.0f * std::sin( down ), 0.0f };
        m_team.m_camFov = Fov;
    }
}

void Game::teamEndTurn()
{
    m_plays[m_player] = m_play;
    teamGoOn( teamShotDone( teamRound(), m_plays, m_player ) );
}

void Game::teamTakeBack()
{
    TeamRoundS &t = teamRound();
    if ( t.shared() )
    {
        // The team's mulligans are one stock; whoever struck the shot strikes again.
        for ( int p : t.mates( m_player ) ) m_round.m_mulligans[p] = std::max( 0, m_round.m_mulligans[p] - 1 );
        m_plays[m_player] = m_play;
        if ( m_screen == ScreenE::RESULT ) t.m_last[t.m_teamOf[m_player]] = m_player;
        const float wind = m_play.windTime();
        const int   who = teamTakeBackShared( t, m_plays, m_player );
        teamSelect( who );
        m_play.setWindTime( wind );
        favouriteTakeBack( who );
        m_best.takeBack( who );
    }
    else
    {
        --m_round.m_mulligans[m_player];
        m_play.takeBack();
        favouriteTakeBack( m_player );
        m_plays[m_player] = m_play;
        m_best.takeBack( m_player );
    }
    m_note.clear();
    m_audio.play( SoundE::MENU_SELECT );
    say( L( "Noch einmal!", "Once more!" ), L( "Der Schlag wurde zurückgenommen.", "The shot was taken back." ), { 140, 214, 120, 255 } );
    beginShot();
    m_camera.snap();
}

void Game::updateChoice( float dt )
{
    TeamRoundS  &t = teamRound();
    TeamChoiceS &c = m_team.m_choice;
    const int    n = static_cast<int>( c.m_cards.size() );
    c.m_time += dt;
    m_play.update( dt, nullptr );   // the wind's clock
    if ( n == 0 || !t.active() || t.m_choosing < 0 ) return;
    auto take = [&]()
    {
        m_audio.play( SoundE::MENU_SELECT );
        const TeamStepS step = teamChoose( t, m_plays, c.m_cards[static_cast<size_t>( c.m_pick )].m_player );
        const float     wind = m_play.windTime();
        m_play = m_plays[m_player];
        m_play.setWindTime( wind );
        teamGoOn( step );
    };
    if ( m_demo )
    {
        if ( c.m_time > 0.9f ) take();
        return;
    }
    if ( m_in.pressed( ActionE::PAUSE ) )
    {
        openMenuOver( PageE::PAUSE );
        return;
    }
    if ( c.m_time < 0.3f ) return;   // the click that ended the last shot's result takes nothing
    int pick = c.m_pick;
    if ( m_in.pressed( ActionE::AIM_LEFT ) || m_in.pressed( ActionE::CLUB_UP ) ) pick = ( pick + n - 1 ) % n;
    if ( m_in.pressed( ActionE::AIM_RIGHT ) || m_in.pressed( ActionE::CLUB_DOWN ) ) pick = ( pick + 1 ) % n;
    if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
    {
        // A tap or a click: on another card it marks it, on the marked one it takes it, elsewhere nothing.
        const Vector2 m = Ui::mouse();
        int           hit = -1;
        for ( int i = 0; i < n; ++i )
            if ( CheckCollisionPointRec( m, c.m_cards[static_cast<size_t>( i )].m_at ) ) hit = i;
        if ( hit >= 0 && hit == c.m_pick ) take();
        else if ( hit >= 0 ) c.m_pick = hit, m_audio.play( SoundE::MENU_MOVE );
        return;
    }
    if ( pick != c.m_pick )
    {
        c.m_pick = pick;
        m_audio.play( SoundE::MENU_MOVE );
        return;
    }
    if ( m_in.pressed( ActionE::TAKE_BACK ) && teamChoiceTakesBack() )
    {
        // The marked ball once more: its player strikes again from the old place.
        const int p = c.m_cards[static_cast<size_t>( c.m_pick )].m_player;
        --m_round.m_mulligans[p];
        teamTakeBackBall( t, m_plays, p );
        favouriteTakeBack( p );
        m_best.takeBack( p );
        m_audio.play( SoundE::MENU_SELECT );
        teamSelect( p );
        say( L( "Noch einmal!", "Once more!" ), L( "Der Schlag wurde zurückgenommen.", "The shot was taken back." ), { 140, 214, 120, 255 } );
        beginShot();
        m_camera.snap();
        return;
    }
    if ( m_in.pressed( ActionE::SWING ) ) take();
}

bool Game::teamChoiceTakesBack() const
{
    const TeamChoiceS &c = m_team.m_choice;
    if ( m_screen != ScreenE::CHOICE || c.m_cards.empty() ) return false;
    const int p = c.m_cards[static_cast<size_t>( c.m_pick )].m_player;
    return !m_demo && !m_round.m_computer[p] && m_round.m_mulligans[p] > 0 && m_plays[p].canTakeBack();
}

// ---- The partner ------------------------------------------------------------------------------------------------

void Game::teamShotBegins()
{
    const TeamRoundS &t = teamRound();
    m_team.m_five = -1.0f;
    m_team.m_fivePlanned = false;
    m_team.m_finale = false;
    m_team.m_react = m_team.m_reactTo = 0.0f;
    m_team.m_partner = -1;
    m_team.m_shown = false;
    if ( !t.active() || m_screen == ScreenE::TITLE ) return;
    // Who stands by: the one who strikes next; whoever struck the ball before.
    const int team = t.m_teamOf[m_player];
    int       who = t.turnAfter( team, 1 );
    if ( who == m_player ) who = t.turnAfter( team, 2 );
    if ( who == m_player ) return;
    m_team.m_partner = who;
    const bool putt = m_setup.m_type == ShotTypeE::PUTT;
    m_team.m_shown = teamWatchPlace( m_terrain, m_play.ballPos(), m_golferAt, m_setup.m_aim, leftHanded() ? -1.0f : 1.0f, putt, m_team.m_at );
    m_team.m_yaw = yawTo( m_team.m_at, Vector3Lerp( m_play.ballPos(), m_golferAt, 0.35f ) );
    m_team.m_look = 0.0f;
    m_team.m_aimAt = m_setup.m_aim;
    m_team.m_puttAt = putt;
}

void Game::teamShotEnded( OutcomeE o )
{
    const TeamRoundS &t = teamRound();
    if ( !t.active() || m_team.m_partner < 0 ) return;
    TeamStageS    &s = m_team;
    const SurfaceE lie = m_play.lie();
    const int      strokes = m_play.strokes(), par = m_terrain.hole().m_par;
    const bool     putt = m_setup.m_type == ShotTypeE::PUTT;
    WordsE         words = WordsE::PRAISE;
    s.m_clock = 0.0f;
    s.m_reactTo = 1.0f;
    if ( o == OutcomeE::HOLED )
    {
        s.m_reaction = strokes < par ? ReactionE::HOP : ReactionE::FIST;
        words = WordsE::HOLED;
        if ( teamPlanFive() ) s.m_fivePlanned = true, m_resultTimer += TeamFiveTime - 0.7f;
    }
    else if ( o == OutcomeE::WATER || o == OutcomeE::OB || o == OutcomeE::PICKUP ) s.m_reaction = ReactionE::SHRUG, words = WordsE::COMFORT;
    else if ( putt )
    {
        const bool close = m_play.distanceToPin() < 0.8f;
        s.m_reaction = close ? ReactionE::NOD : ReactionE::SHRUG;
        words = close ? WordsE::CLOSE : WordsE::COMFORT;
    }
    else if ( lie == SurfaceE::PUTTING_GREEN ) s.m_reaction = m_play.distanceToPin() < 3.0f ? ReactionE::HOP : ReactionE::FIST;
    else if ( lie == SurfaceE::FAIRWAY || lie == SurfaceE::FRINGE ) s.m_reaction = ReactionE::NOD;
    else s.m_reaction = ReactionE::SHRUG, words = WordsE::COMFORT;
    s.m_words = wordsOf( words, s.m_said++ );
    s.m_wordsAge = 0.0f;
    s.m_speaker = s.m_partner;
}

bool Game::teamPlanFive()
{
    TeamStageS &s = m_team;
    if ( s.m_partner < 0 || !m_golfer.ready() ) return false;
    const CharacterS &a = golfer(), &b = lookOf( s.m_partner );
    SwingPoseS        p = teamPose( ReactionE::HIGH_FIVE, 1.0f, pose::FiveMeet );
    const auto        armA = m_golfer.armOf( p, a );
    const auto        armB = m_golfer.armOf( p, b );
    const bool        la = leftHanded(), lb = leftHandedOf( s.m_partner );
    // The two stand across the way to the hole, so that the flag is in the picture behind them.
    const Vector3 at = m_golferAt, pin = m_terrain.pin();
    const float   toPin = flat( at, pin ) > 0.3f ? yawTo( at, pin ) : m_setup.m_aim;
    float         best = 1e9f;
    for ( float turn : { 90.0f, -90.0f, 60.0f, -60.0f, 120.0f, -120.0f, 30.0f, -30.0f, 150.0f, -150.0f } )
    {
        // The line from one to the other lies across the way to the flag (they face past each other a little: m_aside).
        Vector3     e = ahead( toPin + turn * DegToRad );
        const float up = m_terrain.heightAt( at.x + e.x * 0.75f, at.z + e.z * 0.75f ) - at.y;
        const auto  plan = teamFivePlan( armA, la, armB, lb, up );
        if ( plan.m_height <= 0.0f ) continue;
        const Vector3 d = ahead( toPin + turn * DegToRad - std::atan2( plan.m_aside, plan.m_apart ) ), left = rightOf( d ) * -1.0f;
        Vector3       q = at + d * plan.m_apart + left * plan.m_aside;
        q.y = m_terrain.heightAt( q.x, q.z );
        if ( !standable( m_terrain, q, true ) || std::fabs( q.y - at.y ) > 0.22f || flat( q, pin ) < 0.35f ) continue;
        const Vector3 meet = at + d * ( plan.m_apart * plan.m_share ) + left * plan.m_beside + Vector3{ 0.0f, plan.m_height, 0.0f };
        const Vector3 mid = Vector3Lerp( at, q, 0.5f );
        const float   tall = std::max( armA.m_top, armB.m_top + q.y - at.y );
        for ( float side : { 1.0f, -1.0f } )
        {
            // Across their line, so that the hands show between the heads; from the side away from the flag, which then
            // stands behind them. A right- and a left-hander clap on one side: from there.
            Vector3 c = ahead( toPin + Pi ) * side;
            c = Vector3Normalize( c - e * Vector3DotProduct( c, e ) );
            const Vector3 look = mid + Vector3{ 0.0f, tall * 0.80f, 0.0f };   // their heads under the banner ("Birdie!")
            Vector3       eye = look + c * 4.2f;
            eye.y = std::max( at.y + tall * 0.85f, m_terrain.heightAt( eye.x, eye.z ) + 0.45f );
            const bool  clear = CameraRig::clearView( m_terrain, eye, look, 0.05f );
            const float cost = std::fabs( q.y - at.y ) * 6.0f + ( std::fabs( turn ) == 90.0f ? 0.0f : 0.4f ) + ( side < 0.0f ? 0.8f : 0.0f ) + ( clear ? 0.0f : 5.0f ) +
                               ( la != lb && Vector3DotProduct( c, left ) * plan.m_aside < 0.0f ? 1.2f : 0.0f );
            if ( cost >= best ) continue;
            best = cost;
            s.m_strikerAt = at;
            s.m_strikerYaw = std::atan2( d.x, d.z );
            s.m_partnerAt = q;
            s.m_lookUp = clampf( ( armB.m_top + q.y - armA.m_top - at.y ) * 40.0f, -14.0f, 14.0f );   // the smaller one looks up
            s.m_meet = meet;
            s.m_camPos = eye;
            s.m_camTarget = look;
        }
    }
    return best < 5.0f;
}

void Game::teamFinale()
{
    TeamStageS &s = m_team;
    if ( !teamRound().active() || s.m_partner < 0 || feastFinaleTime() < 0.0f ) return;
    const FinaleStageS &st = feastFinaleStage();
    const Vector3       pin = m_terrain.pin();
    const float         yaw = yawTo( st.m_pos, st.m_target );
    const Vector3       R = rightOf( ahead( yaw ) );
    // On the player's side away from the flag, a little nearer or farther when the ground asks for it.
    const float away = Vector3DotProduct( pin - m_golferAt, R ) > 0.0f ? -1.0f : 1.0f;
    s.m_shown = false;
    for ( float side : { away, -away } )
        for ( float d : { 0.85f, 1.0f, 0.75f } )
        {
            Vector3 q = m_golferAt + R * ( side * d );
            q.y = m_terrain.heightAt( q.x, q.z );
            if ( s.m_shown || !standable( m_terrain, q, true ) || std::fabs( q.y - m_golferAt.y ) > 0.35f || flat( q, pin ) < 0.45f ) continue;
            s.m_at = q;
            s.m_shown = true;
        }
    s.m_finale = true;
    s.m_five = -1.0f;
    m_golferYaw = yawTo( m_golferAt, st.m_centre );
    s.m_yaw = yawTo( s.m_at, st.m_centre );
    s.m_gazeUp = clampf( std::atan2( st.m_centre.y - m_golferAt.y, flat( m_golferAt, st.m_centre ) ) * RadToDeg, 0.0f, 24.0f );
}

SwingPoseS Game::teamPose( ReactionE r, float weight, float clock ) const
{
    SwingPoseS p;
    p.m_carry = true;
    p.m_carryReact = true;
    p.m_reaction = r;
    p.m_react = weight;
    p.m_reactClock = std::max( clock, 0.0f );
    p.m_clubKind = m_pose.m_clubKind;
    p.m_clubLength = m_pose.m_clubLength;
    p.m_clubLie = m_pose.m_clubLie;
    return p;
}

const SwingPoseS &Game::teamFigures( float dt )
{
    TeamStageS &s = m_team;
    s.m_wordsAge += dt;
    s.m_clock += dt;
    const TeamRoundS &t = teamRound();
    if ( !t.active() || s.m_partner < 0 || m_screen == ScreenE::TITLE ) return m_pose;
    // EVERGREEN_TEAM_FIVE=1 (test pictures): the first shot counts as holed, so that the high five comes at once.
    static const bool force = std::getenv( "EVERGREEN_TEAM_FIVE" ) != nullptr;
    if ( force && m_screen == ScreenE::AIM && m_screenTime > 0.3f )
    {
        m_play.giveGimmie();
        shotEnded( OutcomeE::HOLED );
    }
    // The high five: a cut to the two of them once the ball in the hole has been celebrated.
    if ( s.m_fivePlanned && s.m_five < 0.0f && m_screen == ScreenE::RESULT && !m_show.replaying() && m_resultTimer <= TeamFiveTime )
    {
        s.m_five = 0.0f;
        s.m_clapped = false;
        s.m_shown = true;
        m_golferAt = s.m_strikerAt;
        m_golferYaw = s.m_strikerYaw;
        s.m_at = s.m_partnerAt;
        s.m_yaw = s.m_strikerYaw + Pi;
        m_camera.snap();
    }
    if ( s.m_finale )
    {
        // Side by side under the fireworks: the heads up, now and then a glad nod.
        SwingPoseS p = teamPose( ReactionE::NOD, 0.0f, 0.0f );
        p.m_headPitch = s.m_gazeUp * smooth01( feastFinaleTime() / 2.0f );
        if ( s.m_shown )
        {
            m_golfer.poseOther( p, lookOf( s.m_partner ) );
            m_golfer.swapPose( s.m_figure );
        }
        s.m_strikerPose = p;
        return s.m_strikerPose;
    }
    if ( s.m_five >= 0.0f )
    {
        s.m_five += dt;
        if ( !s.m_clapped && s.m_five >= pose::FiveMeet )
        {
            s.m_clapped = true;
            m_audio.play( SoundE::STICKER_STICK, 1.0f );
            if ( keeping() ) stickerMoment( "team_five" );
            if ( m_play.strokes() <= m_terrain.hole().m_par ) voicePerfect( lookOf( s.m_partner ).m_id );
        }
        const float     w = smooth01( ( s.m_five - pose::FiveMeet + 0.20f ) / 0.20f ) * ( 1.0f - smooth01( ( s.m_five - pose::FivePart ) / 0.28f ) );
        const SwingPoseS both = teamPose( ReactionE::HIGH_FIVE, 1.0f, s.m_five );
        const auto      pose = [&]( Vector3 at, Vector3 other, float yaw, bool left, float pitch )
        {
            SwingPoseS p = both;
            p.m_handAt = Vector3Transform( s.m_meet, MatrixInvert( figureAt( at, yaw, left ) ) );
            p.m_handW = w;
            p.m_headPitch = pitch;
            p.m_headYaw = std::remainder( yawTo( at, other ) - yaw, 2.0f * Pi ) * RadToDeg * ( left ? -0.8f : 0.8f );   // they look at each other
            return p;
        };
        m_golfer.poseOther( pose( s.m_at, m_golferAt, s.m_yaw, leftHandedOf( s.m_partner ), -s.m_lookUp ), lookOf( s.m_partner ) );
        if ( force && s.m_five >= pose::FiveMeet && s.m_five < pose::FiveMeet + dt * 1.5f )
        {
            // ... and how well the hands meet: each palm's distance from the meeting place.
            const auto a = m_golfer.armOf( pose( m_golferAt, s.m_at, m_golferYaw, leftHanded(), s.m_lookUp ), golfer() );
            const auto b = m_golfer.armOf( pose( s.m_at, m_golferAt, s.m_yaw, leftHandedOf( s.m_partner ), -s.m_lookUp ), lookOf( s.m_partner ) );
            const Vector3 pa = Vector3Transform( a.m_palm, figureAt( m_golferAt, m_golferYaw, leftHanded() ) ), pb = Vector3Transform( b.m_palm, figureAt( s.m_at, s.m_yaw, leftHandedOf( s.m_partner ) ) );
            TraceLog( LOG_WARNING, "TEAM FIVE %s + %s: apart %.2f m, meet %.2f m up (heads %.2f, %.2f), palms off %.3f and %.3f m", golfer().m_name.c_str(), lookOf( s.m_partner ).m_name.c_str(),
                      flat( m_golferAt, s.m_at ), s.m_meet.y - m_golferAt.y, a.m_top, b.m_top, Vector3Distance( pa, s.m_meet ), Vector3Distance( pb, s.m_meet ) );
            for ( const auto &m : { a, b } )
                TraceLog( LOG_WARNING, "TEAM FIVE   shoulder %.2f %.2f %.2f reach %.2f hand %.2f front %.2f", m.m_shoulder.x, m.m_shoulder.y, m.m_shoulder.z, m.m_reach, m.m_hand, m.m_front );
            m_golfer.poseOther( pose( s.m_at, m_golferAt, s.m_yaw, leftHandedOf( s.m_partner ), -s.m_lookUp ), lookOf( s.m_partner ) );
        }
        m_golfer.swapPose( s.m_figure );
        s.m_strikerPose = pose( m_golferAt, s.m_at, m_golferYaw, leftHanded(), s.m_lookUp );
        return s.m_strikerPose;
    }
    if ( m_screen == ScreenE::AIM && ( ( m_setup.m_type == ShotTypeE::PUTT ) != s.m_puttAt || std::fabs( std::remainder( m_setup.m_aim - s.m_aimAt, 2.0f * Pi ) ) > 0.5f ) )
        teamShotBegins();   // turned far round, or another kind of shot: another place
    if ( s.m_shown )
    {
        // Standing by: the head after the ball, glad or sorry when it has come to rest.
        const ScreenE screen = m_screen == ScreenE::PAUSE ? m_paused : m_screen;
        const bool    after = screen == ScreenE::RESULT || screen == ScreenE::HOLE_DONE;
        s.m_react = approach( s.m_react, after ? s.m_reactTo : 0.0f, 6.0f, dt );
        float turn = std::remainder( yawTo( s.m_at, m_play.ballPos() ) - s.m_yaw, 2.0f * Pi ) * RadToDeg;
        turn = after ? turn * 0.4f : turn;
        s.m_look = approach( s.m_look, clampf( turn, -62.0f, 62.0f ), 5.0f, dt );
        SwingPoseS p = teamPose( s.m_reaction, s.m_react, s.m_clock );
        p.m_headYaw = leftHandedOf( s.m_partner ) ? -s.m_look : s.m_look;
        m_golfer.poseOther( p, lookOf( s.m_partner ) );
        m_golfer.swapPose( s.m_figure );
    }
    return m_pose;
}

void Game::teamPhoto( const SwingPoseS &pose )
{
    TeamStageS &s = m_team;
    s.m_photoOn = false;
    if ( !teamRound().active() || s.m_partner < 0 || !s.m_shown ) return;
    // On the player's other side than their companion (critterPhotoLook()), a little behind.
    const Vector3 cam = m_camera.camera().position, F = ahead( yawTo( m_golferAt, cam ) ), R = rightOf( F );
    Vector3       at = m_golferAt + R * 0.95f - F * 0.15f;
    at.y = m_terrain.heightAt( at.x, at.z );
    if ( !standable( m_terrain, at, false ) || std::fabs( at.y - m_golferAt.y ) > 0.5f ) return;
    s.m_photoAt = at;
    s.m_photoOn = true;
    SwingPoseS p = teamPose( pose.m_reaction, pose.m_react, std::fmod( pose.m_reactClock + 0.35f, 3.2f ) );
    m_golfer.poseOther( p, lookOf( s.m_partner ) );
    m_golfer.swapPose( s.m_figure );
}

void Game::teamDraw()
{
    TeamStageS &s = m_team;
    if ( !teamRound().active() || !s.m_shown || s.m_partner < 0 || s.m_figure.m_bones.empty() ) return;
    if ( m_show.photoPose() >= 0.0f )
    {
        if ( !s.m_photoOn ) return;
        const float yaw = yawTo( s.m_photoAt, m_camera.camera().position );
        m_golfer.swapPose( s.m_figure );
        m_golfer.draw( m_renderer, figureAt( s.m_photoAt, yaw, leftHandedOf( s.m_partner ) ), lookOf( s.m_partner ) );
        m_golfer.swapPose( s.m_figure );
        return;
    }
    // A camera that glides past them (to the green's edge) must not look through their head.
    const Vector3 cam = m_camera.camera().position;
    if ( !m_renderer.inShadowPass() && flat( cam, s.m_at ) < 1.2f && std::fabs( cam.y - s.m_at.y - 0.8f ) < 1.4f ) return;
    m_golfer.swapPose( s.m_figure );
    m_golfer.draw( m_renderer, figureAt( s.m_at, s.m_yaw, leftHandedOf( s.m_partner ) ), lookOf( s.m_partner ) );
    m_golfer.swapPose( s.m_figure );
}

bool Game::teamCamera( CamInputS &in, CamModeE &mode ) const
{
    const TeamRoundS &t = teamRound();
    if ( !t.active() ) return false;
    if ( m_screen == ScreenE::CHOICE && !m_team.m_choice.m_cards.empty() )
    {
        in.m_freePos = m_team.m_camPos;
        in.m_freeTarget = m_team.m_camTarget;
        in.m_freeFov = m_team.m_camFov;
        in.m_freeRate = 0.0f;
        mode = CamModeE::FREE;
        return true;
    }
    if ( m_team.m_five >= 0.0f && ( m_screen == ScreenE::RESULT || m_screen == ScreenE::HOLE_DONE ) )
    {
        in.m_freePos = m_team.m_camPos;
        in.m_freeTarget = m_team.m_camTarget;
        in.m_freeFov = 34.0f;
        in.m_freeRate = 0.0f;
        if ( m_launch.m_closeup )
        {
            // --closeup --angle A --dist D --height H: round the meeting hands (to look at them).
            const Vector3 mid = Vector3Lerp( m_golferAt, m_team.m_at, 0.5f );
            const float   a = m_golferYaw + m_launch.m_closeAngle * DegToRad;
            in.m_freeTarget = { mid.x, mid.y + m_launch.m_closeHeight, mid.z };
            in.m_freePos = in.m_freeTarget + Vector3{ std::sin( a ) * m_launch.m_closeDist, 0.15f, std::cos( a ) * m_launch.m_closeDist };
        }
        mode = CamModeE::FREE;
        return true;
    }
    return false;
}

void Game::teamCompanion( DecorContextS &ctx )
{
    const TeamRoundS &t = teamRound();
    if ( !t.active() || m_team.m_partner < 0 || !m_team.m_shown ) return;
    // The partner's companion sits by the partner: its frame has a ball of its own, so that "at heel" is beside them.
    CompanionFrameS &f = ctx.m_partner;
    f = ctx.m_companion;
    f.m_companion = companionOf( m_settings, lookOf( m_team.m_partner ).m_id );
    f.m_putt = false, f.m_onGreen = false, f.m_pet = false, f.m_hint = false, f.m_computer = true;
    f.m_hearts = friendHearts( m_settings, f.m_companion );   // its own (Friends.h), not the player's companion's
    const Vector3 F = ahead( f.m_aim ), R = rightOf( F ) * f.m_side;
    // Which side of the ball the partner is on; at the high five the two companions keep to different sides.
    const float out = m_team.m_five < 0.0f && Vector3DotProduct( m_team.m_at - f.m_ball, R ) > 0.0f ? 1.0f : -1.0f;
    f.m_golfer = m_team.m_at;
    f.m_side *= out;
    f.m_ball = m_team.m_at + R * ( out * ( 0.85f - 1.55f ) ) + F * 0.4f;
}

bool Game::teamBallHidden( int p ) const
{
    const TeamRoundS &t = teamRound();
    if ( !t.active() || p == m_player ) return false;
    const int team = t.m_teamOf[p];
    if ( team != t.m_teamOf[m_player] ) return p != t.m_members[team].front();   // the other team's one ball
    if ( t.shared() ) return true;
    if ( m_screen == ScreenE::CHOICE ) return false;
    return !t.struck( p );   // not struck yet: it still lies where the player's own does
}

void Game::teamHudFrame( HudContextS &h )
{
    TeamHudS &t = teamHud();
    t = TeamHudS{};
    if ( !teamRound().active() || m_screen == ScreenE::TITLE ) return;
    h.m_underHole = teamHudHeight();
    h.m_watching = !m_demo && computerTurn();
    if ( m_touch.enabled() && !m_demo && m_screen == ScreenE::AIM ) h.m_turnText = teamTurnText( m_round, m_player );
    t.m_choosing = m_screen == ScreenE::CHOICE || ( m_screen == ScreenE::PAUSE && m_paused == ScreenE::CHOICE );
    if ( t.m_choosing ) h.m_turnText = L( "Das Team wählt", "The team chooses" );
    t.m_words = m_team.m_words, t.m_wordsAge = m_team.m_wordsAge, t.m_speaker = m_team.m_speaker;
}

void Game::teamDrawChoice()
{
    ChoiceViewS v;
    v.m_ui = &m_ui, v.m_round = &m_round, v.m_plays = m_plays;
    v.m_camera = m_camera.camera();
    for ( int p = 0; p < 4; ++p ) v.m_names[p] = lookOf( p ).m_name.c_str(), v.m_shirts[p] = lookOf( p ).m_shirt;
    v.m_gamepad = m_in.m_gamepad, v.m_touch = m_touch.enabled(), v.m_slim = slimHud( m_settings );
    v.m_takeBack = teamChoiceTakesBack();
    if ( !m_team.m_choice.m_cards.empty() ) v.m_mulligans = m_round.m_mulligans[m_team.m_choice.m_cards[static_cast<size_t>( m_team.m_choice.m_pick )].m_player];
    drawTeamChoice( v, m_team.m_choice );
}

// ---- The hole's and the round's end -------------------------------------------------------------------------------

void Game::teamHoleFinished()
{
    TeamRoundS &t = teamRound();
    if ( keeping() )
    {
        teamHoleMoments( t, m_round, m_terrain.hole().m_par );
        // The feasts come once a year: a team's hole brings their stickers and gifts as one's own does.
        for ( int k = 0; k < t.m_teams; ++k )
            if ( const std::vector<HoleScoreS> &card = m_round.m_card[t.m_members[k].front()]; teamOfPlayers( k ) && !card.empty() )
                holeMoments( m_settings, m_terrain.hole().m_par, card.back() );
    }
    teamHoleDone( t, m_round );
}

void Game::teamRoundOver()
{
    const TeamRoundS &t = teamRound();
    if ( !keeping() ) return;
    for ( int k = 0; k < t.m_teams; ++k )
        if ( teamRecord( m_settings, t, m_round, k ) )
            toastShow( L( "Neuer Teamrekord", "New team record" ),
                       TextFormat( L( "%s: so gut wart ihr hier noch nie.", "%s: never better on this course." ), teamName( k ).c_str() ), { 140, 214, 120, 255 } );
    teamRoundMoments( t );
    roundMoments( m_settings, course( m_round.m_course ) );
}

// ---- Sample pages for the pictures ------------------------------------------------------------------------------

bool Game::teamSamplePage( const std::string &name )
{
    if ( name.compare( 0, 4, "team" ) != 0 ) return false;
    // EVERGREEN_TEAM=alt|ball[,split] and EVERGREEN_TEAM_PLAYERS=1..4 choose the round.
    const char       *mode = std::getenv( "EVERGREEN_TEAM" ), *count = std::getenv( "EVERGREEN_TEAM_PLAYERS" );
    const std::string m = mode ? mode : name == "teamhud" ? "alt" : "ball";
    SettingsS        &st = m_settings;
    st.m_players = std::clamp( count ? std::atoi( count ) : 1, 1, 4 );
    st.m_teamMode = static_cast<int>( m.compare( 0, 3, "alt" ) == 0 ? TeamModeE::ALTERNATE : TeamModeE::BEST_BALL );
    st.m_teamSplit = m.find( "split" ) != std::string::npos;
    if ( name == "teamsetup" )
    {
        m_round = gameMode( st.m_mode ).m_setup( st.m_course );
        loadHole();
        m_screen = ScreenE::TITLE;
        if ( const char *row = std::getenv( "EVERGREEN_SETUP_ROW" ) ) m_menuUi.select( PageE::SETUP, std::atoi( row ) );
        m_menuUi.open( PageE::SETUP );
        return true;
    }
    m_launch.m_noIntro = true;
    startRound();
    TeamRoundS &t = teamRound();
    if ( name == "teamcard" || name == "teaminterim" )
    {
        // A card half or quite full.
        static const int deltas[] = { 0, -1, 0, 1, 0, -1, 0, 1, 0, 0, -1, 0, 1, 0, 0, -1, 0, 0 };
        const int        all = static_cast<int>( m_round.m_holes.size() ), n = name == "teamcard" ? all : ( all + 1 ) / 2;
        for ( int i = 0; i < n; ++i )
            for ( int p = 0; p < m_round.m_players; ++p )
            {
                HoleScoreS h;
                h.m_strokes = course( m_round.m_course ).m_holes[m_round.m_holes[static_cast<size_t>( i )]].m_par + deltas[( i + t.m_teamOf[p] * 5 ) % 18];
                h.m_putts = 2;
                m_round.m_card[p].push_back( h );
            }
        for ( int p = 0; p < m_round.m_players; ++p ) t.m_taken[p] = std::max( 1, n * 4 / m_round.m_players + ( p == 0 ? 2 : -p ) );
        m_round.m_current = n;
        m_screen = name == "teamcard" ? ScreenE::SCORECARD : ScreenE::HOLE_DONE;
        m_screenTime = 0.0f;
        return true;
    }
    if ( name == "teamchoice" )
    {
        // Everybody of the first team has struck: the balls lie short of the green (EVERGREEN_TEAM_SPOT=green: on it).
        const char *spot = std::getenv( "EVERGREEN_TEAM_SPOT" );
        const bool  green = spot && std::strcmp( spot, "green" ) == 0;
        const float along = green ? 6.0f : 96.0f, aside = green ? 2.2f : 13.0f;
        const float len = m_terrain.centreLine().empty() ? 0.0f : m_terrain.centreLine().back().m_along;
        const Vector3 pin = m_terrain.pin();
        const Vector2 c = green ? Vector2{ pin.x, pin.z } : m_terrain.centreAt( std::max( 0.0f, len - along ) );
        const auto &team = t.m_members[t.m_teamOf[m_player]];
        const BallLaunchS tap;
        for ( size_t i = 0; i < team.size(); ++i )
        {
            HolePlay &play = m_plays[team[i]];
            play.hit( tap );
            const float u = static_cast<float>( i ) * 2.4f + 0.7f;
            play.placeBall( { c.x + std::sin( u ) * aside * ( 1.0f + 0.25f * static_cast<float>( i ) ), c.y + std::cos( u ) * aside } );
            t.m_struck |= 1u << team[i];
        }
        m_play = m_plays[m_player];
        t.m_choosing = t.m_teamOf[m_player];
        teamGoOn( { TeamNextE::CHOOSE, m_player } );
    }
    return true;
}

}   // namespace evergreen
