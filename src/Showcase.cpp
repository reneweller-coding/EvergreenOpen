/**
 * @file Showcase.cpp
 * @brief The round's presentation: the director's camera choice, slow motion, replays, banners, read-outs, markers,
 *        confetti and sparkles, the divot, the lens, the photo mode.
 * @author Rene Weller
 */
#include "Showcase.h"

#include "Config.h"
#include "Lang.h"
#include "MeshBuilder.h"
#include "Achievements.h"
#include "PhotoFrames.h"
#include "Platform.h"
#include "Ui.h"

#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>

namespace evergreen
{

namespace
{

constexpr float SlowMost = 2.4f;   ///< so long the slow motion by the cup lasts at most (s)

const Color Gold = { 250, 206, 92, 255 };
const Color Friendly = { 140, 214, 120, 255 };
const Color Calm = { 236, 230, 220, 255 };
const Color Sky = { 150, 200, 246, 255 };

/** @return a pseudo-random number in [0, 1) from a counter (the presentation needs no seeds of its own) */
float rnd()
{
    static unsigned s = 0x9E3779B9u;
    s ^= s << 13, s ^= s >> 17, s ^= s << 5;
    return static_cast<float>( s & 0xFFFFFF ) / 16777216.0f;
}

/** @return a value in [lo, hi) */
float rnd( float lo, float hi )
{
    return lo + ( hi - lo ) * rnd();
}

/** @return the horizontal distance */
float dist2( Vector3 a, Vector3 b )
{
    return Vector2Distance( { a.x, a.z }, { b.x, b.z } );
}

/** @return the photo mode's button column */
std::vector<Rectangle> photoColumn()
{
    std::vector<Rectangle> column;
    for ( int b = 0; b < static_cast<int>( PhotoButtonE::COUNT ); ++b ) column.push_back( photoButton( static_cast<PhotoButtonE>( b ) ) );
    return column;
}

/** @return where the photo mode's touch controls are on this screen */
PhotoPadLayoutS photoPadPlace()
{
    return PhotoPad::layout( Ui::viewW(), Ui::viewH(), screenDpi(), Ui::scale(), photoColumn() );
}

/** @return what the fingers want in the photo mode */
PhotoPadOutS photoFingers( PhotoPad &pad, float dt )
{
    std::vector<PointerS> fingers = touchFingers();
    const InsetS          in = Ui::inset();
    for ( PointerS &f : fingers ) f.m_pos = { f.m_pos.x - in.m_left, f.m_pos.y - in.m_top };
    return pad.process( fingers, photoPadPlace(), screenDpi(), photoColumn(), dt );
}

bool   g_quiet = false;     ///< hudQuiet()
double g_quietAt = -1.0;    ///< when it was last set (a stale value, e.g. in the menus, does not count)

}   // namespace

bool hudQuiet()
{
    return g_quiet && GetTime() - g_quietAt < 0.25;
}

bool Showcase::quiet() const
{
    const bool banner = m_bannerKind != BannerE::NONE && !m_banner.empty() && m_bannerAge < ( m_bannerKind == BannerE::SCORE ? 3.6f : 2.8f );
    return m_replay || ( m_replayPending >= 0.0f && m_resultShown ) || m_photo || slowMotion() || banner;
}

void Showcase::init( const std::string &show, const std::string &cam )
{
    m_forceSlow = show.find( "slowmo" ) != std::string::npos;
    m_forceReplay = show.find( "replay" ) != std::string::npos;
    m_cycleBanners = show.find( "banners" ) != std::string::npos;
    m_photoAtStart = show.find( "photo" ) != std::string::npos;
    const char *fx = std::getenv( "EVERGREEN_FX" );
    m_fx = show.find( "fx" ) != std::string::npos || ( fx && *fx && *fx != '0' );
    m_forceCam = cam;
    // The longest-drive marker: a white post with a little pennant.
    MeshBuilder mb;
    mb.tube( { 0, 0, 0 }, { 0, 1.7f, 0 }, 0.03f, 6, { 250, 250, 244, 255 } );
    mb.frustum( { 0, 1.7f, 0 }, 0.08f, 0.06f, 0.0f, 6, { 250, 206, 92, 255 }, { 250, 206, 92, 255 } );
    const Color flag = { 250, 250, 250, 255 };
    mb.triangle( { 0, 1.66f, 0 }, { 0.62f, 1.46f, 0 }, { 0, 1.22f, 0 }, flag );
    mb.triangle( { 0, 1.66f, 0 }, { 0, 1.22f, 0 }, { 0.62f, 1.46f, 0 }, flag );
    m_pennant = mb.build();
}

void Showcase::shutdown()
{
    if ( m_pennant.vertexCount > 0 ) UnloadMesh( m_pennant );
    m_pennant = {};
}

void Showcase::holeStart( const Terrain &terrain, float recordDrive )
{
    m_terrain = &terrain;
    m_bits.clear();
    m_frames.clear();
    m_replay = false;
    m_replayPending = -1.0f;
    m_inShot = false;
    m_scale = m_scaleTarget = 1.0f;
    m_readout = {};
    m_drive = {};
    m_bestDrive = 0.0f;
    m_record = {};
    m_vignetteTarget = 0.0f;
    const std::vector<CentreS> &line = terrain.centreLine();
    const float len = line.empty() ? 0.0f : line.back().m_along;
    if ( recordDrive > 60.0f && terrain.hole().m_par >= 4 )
    {
        const Vector3 tee = terrain.tee();
        const float   along = terrain.alongOf( { tee.x, tee.z } ) + recordDrive;
        if ( along < len - 25.0f )
        {
            const Vector2 p = terrain.centreAt( along );
            m_record.m_on = true;
            m_record.m_pos = { p.x, terrain.heightAt( p.x, p.y ), p.y };
            m_record.m_label = TextFormat( L( "Platzrekord %.0f m", "Course record %.0f m" ), recordDrive );
            m_record.m_color = Gold;
        }
    }
}

void Showcase::shotStruck( const HolePlay &play, const ShotFactsS &facts )
{
    m_facts = facts;
    m_inShot = true;
    m_shotTime = 0.0f;
    m_camSince = 0.0f;
    m_frames.clear();
    m_replay = false;
    m_replayPending = -1.0f;
    m_slowUsed = false;
    m_slowTrig = false;
    m_slowSpent = 0.0f;
    m_scaleTarget = 1.0f;
    m_vignetteTarget = 0.0f;
    m_readout = {};
    m_readout.m_show = true;
    m_readout.m_putt = facts.m_type == ShotTypeE::PUTT;
    m_readout.m_toGo = facts.m_toPin;
    const Vector3 pin = play.terrain().pin();

    // Where it will go (the wind's gusts make the real flight differ a little).
    BallS      b = play.ball();
    BallWorldS w = play.world();
    m_predLanding = b.m_pos;
    m_predLandTime = 0.0f;
    m_predNear = 1e9f;
    m_predApex = b.m_pos.y;
    while ( ( b.m_phase == BallPhaseE::FLIGHT || b.m_phase == BallPhaseE::ROLL ) && b.m_time < 25.0f )
    {
        const bool landed = b.m_landed;
        stepBall( b, w, 1.0f / 120.0f, nullptr );
        m_predApex = std::max( m_predApex, b.m_pos.y );
        if ( !landed && b.m_landed ) m_predLanding = b.m_landing, m_predLandTime = b.m_time;
        if ( b.m_pos.y - pin.y < 1.5f ) m_predNear = std::min( m_predNear, dist2( b.m_pos, pin ) );
    }
    if ( m_predLandTime <= 0.0f ) m_predLanding = b.m_pos, m_predLandTime = b.m_time;
    m_predRest = b.m_pos;
    m_predHoled = b.m_phase == BallPhaseE::HOLED;

    // The tag: how well it was struck. Never mocking.
    const SwingResultS &r = facts.m_swing;
    const bool          putt = facts.m_type == ShotTypeE::PUTT;
    m_tagPerfect = false;
    m_tagSub.clear();
    if ( r.m_missed )
        m_tag = L( "Hoppla!", "Oops!" ), m_tagSub = L( "Der dritte Klick kam nicht – nicht schlimm.", "No third click – no harm done." ),
        m_tagColor = Calm;
    else if ( r.m_perfect )
        m_tag = L( "Perfekt!", "Perfect!" ), m_tagColor = Gold, m_tagPerfect = true;
    else if ( std::fabs( r.m_error ) <= 0.5f )
        m_tag = L( "Gut!", "Good!" ), m_tagColor = Friendly;
    else if ( std::fabs( r.m_error ) <= 1.0f )
        m_tag = L( "Ordentlich", "Decent" ), m_tagColor = Calm;
    else
        m_tag = r.m_error > 0.0f ? L( "Fett getroffen", "Fat contact" ) : L( "Dünn getroffen", "Thin contact" ), m_tagSub = ( r.m_error > 0.0f ) != facts.m_leftHanded ? "Hook" : "Slice", m_tagColor = Calm;
    if ( putt && !r.m_perfect && !r.m_missed ) m_tag.clear();
    m_tagAge = 0.0f;
    if ( r.m_perfect && facts.m_glitter ) sparkle( facts.m_origin + Vector3{ 0, 0.1f, 0 }, putt ? 10 : 22, { 255, 236, 150, 255 } );

    // A divot from irons and wedges off grass; sand from a bunker. A thin strike clips the ball and leaves the turf alone.
    if ( !putt && !( !facts.m_glitter && r.m_error < -1.0f && facts.m_lie != SurfaceE::BUNKER ) && ( facts.m_club == ClubKindE::IRON || facts.m_club == ClubKindE::WEDGE || facts.m_lie == SurfaceE::BUNKER ) )
        divot( facts.m_origin, facts.m_aim, facts.m_lie );

    // The director: which camera watches this shot.
    m_cam = putt ? CamModeE::PUTT : CamModeE::FLIGHT;
    m_plan = m_cam;
    if ( !putt )
    {
        const float carry = dist2( facts.m_origin, m_predLanding );
        const bool  approach = facts.m_toPin < 110.0f || dist2( m_predLanding, pin ) < 28.0f;
        if ( m_forceCam == "follow" ) m_plan = CamModeE::FLIGHT;
        else if ( m_forceCam == "landing" ) m_plan = CamModeE::LANDING;
        else if ( m_forceCam == "side" ) m_plan = CamModeE::SIDE;
        else if ( m_forceCam == "green" ) m_plan = CamModeE::GREENSIDE;
        else if ( approach ) m_plan = CamModeE::GREENSIDE;
        else
        {
            static const CamModeE order[3] = { CamModeE::LANDING, CamModeE::SIDE, CamModeE::FLIGHT };
            m_plan = order[m_shots % 3];
        }
        if ( m_plan == CamModeE::SIDE )
        {
            // The side with a free view of the arc; none: the landing camera.
            const Vector3 dir = Vector3Normalize( Vector3{ m_predLanding.x - facts.m_origin.x, 0.0f, m_predLanding.z - facts.m_origin.z } );
            const Vector3 side = Vector3CrossProduct( dir, { 0, 1, 0 } );
            const float   off = clampf( carry * 0.13f, 18.0f, 32.0f );
            m_side = -1;
            for ( int s = 0; s < 2 && m_side < 0; ++s )
            {
                const float sg = s ? -1.0f : 1.0f;
                bool        ok = true;
                for ( float f : { 0.2f, 0.5f, 0.8f } )
                {
                    Vector3 ball = Vector3Lerp( facts.m_origin, m_predLanding, f );
                    ball.y = lerpf( facts.m_origin.y, m_predApex, std::sin( f * Pi ) * 0.9f );
                    Vector3 cam = ball - dir * ( off * 0.35f ) + side * ( sg * off );
                    cam.y = std::max( play.terrain().heightAt( cam.x, cam.z ) + 2.0f, facts.m_origin.y + ( ball.y - facts.m_origin.y ) * 0.6f + 2.5f );
                    ok = ok && CameraRig::clearView( play.terrain(), cam, ball );
                }
                if ( ok ) m_side = s;
            }
            if ( m_side < 0 ) m_plan = CamModeE::LANDING, m_side = 0;
        }
        else
            m_side = ( m_shots / 3 ) % 2;
    }
    ++m_shots;
}

void Showcase::cutTo( CamModeE c )
{
    if ( c == m_cam ) return;
    m_cam = c;
    ++m_cut;
    m_camSince = 0.0f;
}

void Showcase::flight( const HolePlay &play, const std::vector<BallEventS> &events )
{
    const BallS  &b = play.ball();
    const Vector3 pin = play.terrain().pin();
    m_frames.push_back( { b.m_time, b.m_pos } );

    // The read-out.
    ReadoutS &ro = m_readout;
    ro.m_flying = b.m_phase == BallPhaseE::FLIGHT && !b.m_landed;
    ro.m_landed = b.m_landed;
    ro.m_carry = dist2( m_facts.m_origin, b.m_landed ? b.m_landing : b.m_pos );
    ro.m_total = dist2( m_facts.m_origin, b.m_pos );
    ro.m_toGo = dist2( b.m_pos, pin );

    // The cuts.
    const bool  putt = m_facts.m_type == ShotTypeE::PUTT;
    const float remaining = m_predLandTime - b.m_time;
    if ( !putt && m_cam == CamModeE::FLIGHT && m_plan != CamModeE::FLIGHT )
    {
        if ( m_plan == CamModeE::SIDE && m_shotTime > 0.55f ) cutTo( CamModeE::SIDE );
        if ( m_plan == CamModeE::LANDING && ( ( remaining < 3.0f && b.m_vel.y < 0.0f ) || b.m_landed ) ) cutTo( CamModeE::LANDING );
        if ( m_plan == CamModeE::GREENSIDE && ( remaining < 2.2f || b.m_landed || ( m_predLandTime < 2.6f && m_shotTime > 0.5f ) ) )
            cutTo( CamModeE::GREENSIDE );
    }
    // A side shot of a ball that comes down by the green: the low camera there for the roll.
    if ( m_cam == CamModeE::SIDE && b.m_landed && m_camSince > 1.2f && dist2( b.m_pos, pin ) < 35.0f ) cutTo( CamModeE::GREENSIDE );

    // Slow motion: the ball near the cup (chip-ins, near-aces, the flagstick, the lip), a long putt's last half metre. A moment, not
    // the whole roll: a ball that creeps to its rest does so at its own pace again after SlowMost seconds.
    const float toCup = dist2( b.m_pos, pin );
    const float speed = Vector3Length( b.m_vel );
    bool        slow = false;
    float       want = 1.0f;
    if ( putt )
    {
        if ( m_facts.m_toPin > 2.5f && toCup < 0.6f && speed > 0.05f ) slow = true, want = 0.35f;
    }
    else if ( toCup < 2.4f && b.m_pos.y - pin.y < 1.6f && b.m_phase != BallPhaseE::REST )
        slow = true, want = 0.3f;
    else if ( m_facts.m_stroke == 1 && m_facts.m_par == 3 && b.m_landed && toCup < 5.0f && speed > 0.1f )
        slow = true, want = 0.45f;
    slow = slow && m_slowSpent < SlowMost;
    if ( m_forceSlow && b.m_landed && m_frames.size() > 2 && ( !m_slowUsed || m_slowHold > 0.0f || m_scaleTarget < 1.0f ) && m_shotTime < 30.0f )
    {
        // --show slowmo: from the first bounce on for two seconds (screenshots of the moment).
        if ( !m_slowUsed ) m_slowStart = m_shotTime;
        if ( m_shotTime - m_slowStart < 2.0f ) slow = true, want = 0.3f;
    }
    for ( const BallEventS &e : events )
    {
        if ( e.m_kind == BallEventE::FLAGSTICK || e.m_kind == BallEventE::LIP_OUT ) slow = true, want = 0.3f, m_slowHold = 0.9f;
        if ( e.m_kind == BallEventE::HOLED )
        {
            sparkle( pin + Vector3{ 0, 0.05f, 0 }, m_facts.m_glitter ? 26 : 10, { 255, 240, 170, 255 } );
            m_slowHold = std::max( m_slowHold, 0.5f );
        }
    }
    if ( slow )
    {
        if ( !m_slowUsed ) m_slowAge = 0.0f;
        m_slowUsed = true;
        m_slowTrig = true;
        m_slowWant = want;
    }
}

float Showcase::shotEnded( OutcomeE o, const HolePlay &play )
{
    m_inShot = false;
    m_readout.m_rest = true;
    m_readout.m_flying = false;
    m_readout.m_holed = o == OutcomeE::HOLED;
    m_readout.m_toGo = play.distanceToPin();
    const PinOffsetS off = pinOffset( m_facts.m_origin, play.terrain().pin(), play.ballPos() );
    m_readout.m_along = off.m_along;
    m_readout.m_right = off.m_right;
    if ( o == OutcomeE::REST && !m_frames.empty() ) m_readout.m_total = dist2( m_facts.m_origin, m_frames.back().m_pos );
    if ( o == OutcomeE::WATER || o == OutcomeE::OB ) m_readout.m_show = false;
    m_vignetteTarget = o == OutcomeE::HOLED ? 1.0f : 0.45f;

    // The longest drive of the hole (par 4 and 5 tee shots that stayed in play).
    if ( m_facts.m_stroke == 1 && m_facts.m_par >= 4 && o == OutcomeE::REST && m_readout.m_total > m_bestDrive && m_readout.m_total > 60.0f )
    {
        m_bestDrive = m_readout.m_total;
        m_drive.m_on = true;
        m_drive.m_pos = play.ballPos();
        m_drive.m_label = TextFormat( L( "Weitester Drive %.0f m", "Longest drive %.0f m" ), m_bestDrive );
        m_drive.m_color = Sky;
    }

    // An instant replay of a great shot: holed from off the green, eagle or better, an ace.
    const int  s = play.strokes(), par = play.terrain().hole().m_par;
    const bool great = o == OutcomeE::HOLED && !play.gimmie() && ( m_facts.m_lie != SurfaceE::PUTTING_GREEN || s - par <= -2 || s == 1 );
    m_replayGreat = great || m_forceReplay;
    if ( m_replayGreat && m_frames.size() > 10 )
    {
        m_replayPending = 1.4f;
        return 0.6f;   // the result waits while the replay runs (Game)
    }
    return 0.0f;
}

void Showcase::score( int strokes, int par, const std::string &sub )
{
    const int diff = strokes - par;
    m_bannerKind = BannerE::SCORE;
    m_banner = diff == 1 && strokes > 1 ? L( "Bogey – weiter geht's!", "Bogey – on we go!" ) : scoreName( strokes, par );
    m_bannerSub = sub;
    if ( m_facts.m_lie != SurfaceE::PUTTING_GREEN && strokes > 1 && m_facts.m_type != ShotTypeE::PUTT )
        m_bannerSub = L( "Von außerhalb des Grüns eingelocht – wunderbar!", "Holed from off the green – lovely!" );
    m_bannerColor = strokes == 1 || diff <= -2 ? Color{ 255, 196, 64, 255 } : diff < 0 ? Gold : diff == 0 ? Friendly : Calm;
    m_bannerScore = strokes == 1 ? -9 : diff;
    m_bannerAge = 0.0f;
    if ( strokes == 1 ) throwConfetti( 220, true );
    else if ( diff <= -2 ) throwConfetti( 150, true );
    else if ( diff == -1 ) throwConfetti( 80, false );
    else if ( diff == 0 ) throwConfetti( 14, true );
}

void Showcase::say( const std::string &text, const std::string &sub, Color c )
{
    m_bannerKind = text.empty() ? BannerE::NONE : BannerE::MESSAGE;
    m_banner = text;
    m_bannerSub = sub;
    m_bannerColor = c;
    m_bannerAge = 0.0f;
}

void Showcase::throwConfetti( int count, bool stars )
{
    static const Color cols[7] = { { 250, 206, 92, 255 },  { 236, 104, 90, 255 }, { 120, 196, 110, 255 }, { 110, 170, 236, 255 },
                                   { 246, 160, 200, 255 }, { 255, 250, 240, 255 }, { 180, 140, 230, 255 } };
    for ( int i = 0; i < count; ++i )
    {
        ConfettiS c;
        const bool fromSide = i % 3 == 0;
        // Two thirds rain from above, a third shoots up from the bottom corners.
        if ( fromSide )
        {
            const bool left = i % 2 == 0;
            c.m_pos = { left ? -0.02f : 1.02f, 1.02f };
            c.m_vel = { ( left ? 1.0f : -1.0f ) * rnd( 0.15f, 0.45f ), -rnd( 0.9f, 1.5f ) };
        }
        else
        {
            c.m_pos = { rnd( 0.05f, 0.95f ), -rnd( 0.02f, 0.4f ) };
            c.m_vel = { rnd( -0.05f, 0.05f ), rnd( 0.08f, 0.2f ) };
        }
        c.m_spin = rnd( -9.0f, 9.0f );
        c.m_angle = rnd( 0.0f, 6.28f );
        c.m_life = rnd( 2.6f, 4.2f );
        c.m_size = rnd( 0.8f, 1.4f );
        c.m_color = cols[i % 7];
        c.m_star = stars && i % 5 == 0;
        if ( c.m_star ) c.m_color = { 255, 244, 190, 255 };
        c.m_age = -rnd( 0.0f, 0.35f );
        m_confetti.push_back( c );
    }
}

void Showcase::sparkle( Vector3 at, int count, Color c )
{
    for ( int i = 0; i < count; ++i )
    {
        BitS b;
        const float a = rnd( 0.0f, 6.28f ), s = rnd( 0.4f, 1.8f );
        b.m_pos = at;
        b.m_vel = { std::cos( a ) * s, rnd( 1.0f, 3.2f ), std::sin( a ) * s };
        b.m_life = rnd( 0.6f, 1.1f );
        b.m_size = rnd( 0.025f, 0.05f );
        b.m_fall = 3.0f;
        b.m_drag = 1.6f;
        b.m_color = mixColor( c, WHITE, rnd( 0.0f, 0.6f ) );
        b.m_glow = true;
        m_bits.push_back( b );
    }
}

void Showcase::divot( Vector3 at, float aim, SurfaceE lie )
{
    const Vector3 f = { std::sin( aim ), 0.0f, std::cos( aim ) };
    if ( lie == SurfaceE::BUNKER )
    {
        // The explosion shot: a fan of sand thrown forward and up.
        for ( int i = 0; i < 70; ++i )
        {
            BitS b;
            const float side = rnd( -1.0f, 1.0f );
            b.m_pos = at + Vector3{ rnd( -0.15f, 0.15f ), 0.03f, rnd( -0.15f, 0.15f ) };
            b.m_vel = f * rnd( 1.5f, 5.5f ) + Vector3{ -f.z * side * 1.6f, rnd( 1.5f, 4.5f ), f.x * side * 1.6f };
            b.m_life = rnd( 0.8f, 1.6f );
            b.m_size = rnd( 0.04f, 0.11f );
            b.m_fall = 7.0f;
            b.m_drag = 1.4f;
            b.m_color = mixColor( { 238, 218, 172, 220 }, { 214, 190, 140, 220 }, rnd() );
            m_bits.push_back( b );
        }
        return;
    }
    if ( lie != SurfaceE::FAIRWAY && lie != SurfaceE::SEMIROUGH && lie != SurfaceE::ROUGH && lie != SurfaceE::FRINGE ) return;
    // The divot itself (a few big clumps of turf), soil and blades of grass.
    for ( int i = 0; i < 34; ++i )
    {
        BitS        b;
        const int   kind = i < 4 ? 0 : i < 18 ? 1 : 2;   // turf, soil, grass
        const float side = rnd( -0.5f, 0.5f );
        b.m_pos = at + f * 0.15f + Vector3{ 0, 0.02f, 0 };
        b.m_vel = f * rnd( 2.0f, kind == 0 ? 6.5f : 4.5f ) + Vector3{ -f.z * side, rnd( 1.2f, kind == 0 ? 3.5f : 2.8f ), f.x * side };
        b.m_life = kind == 0 ? rnd( 1.6f, 2.4f ) : rnd( 0.7f, 1.3f );
        b.m_size = kind == 0 ? rnd( 0.12f, 0.17f ) : kind == 1 ? rnd( 0.045f, 0.08f ) : rnd( 0.03f, 0.055f );
        b.m_fall = 9.0f;
        b.m_drag = kind == 0 ? 0.3f : 1.0f;
        b.m_color = kind == 0 ? Color{ 84, 120, 52, 255 } : kind == 1 ? Color{ 122, 92, 62, 235 } : Color{ 120, 170, 76, 235 };
        if ( !m_facts.m_glitter )
        {
            // Beside the strike's sparks: smaller, so that the ball and they are seen, and spread along the shot.
            b.m_size *= kind == 0 ? 0.42f : 0.5f;
            b.m_pos = b.m_pos + f * rnd( -0.12f, 0.1f );
            if ( kind == 1 ) b.m_color = { 84, 68, 46, 245 };
        }
        m_bits.push_back( b );
    }
}

void Showcase::cycleBanners( float dt, bool aiming )
{
    if ( !m_cycleBanners || !aiming ) return;
    m_cycle += dt;
    if ( m_cycle < 3.2f && m_cycleIndex >= 0 ) return;
    m_cycle = 0.0f;
    m_cycleIndex = ( m_cycleIndex + 1 ) % 10;
    switch ( m_cycleIndex )
    {
    case 0: m_facts.m_lie = SurfaceE::PUTTING_GREEN, score( 3, 4, L( "Wunderschön!", "Beautiful!" ) ); break;
    case 1: score( 3, 5, L( "Wunderschön!", "Beautiful!" ) ); break;
    case 2: score( 1, 3, L( "Das vergisst man nicht.", "You won't forget this one." ) ); break;
    case 3: score( 4, 4, L( "Eingelocht – gut gemacht.", "In the hole – well done." ) ); break;
    case 4: score( 5, 4, L( "Eingelocht – gut gemacht.", "In the hole – well done." ) ); break;
    case 5:
        m_tag = L( "Perfekt!", "Perfect!" ), m_tagColor = Gold, m_tagPerfect = true, m_tagSub.clear(), m_tagAge = 0.0f;
        say( L( "Auf dem Grün!", "On the green!" ), L( "Noch 4,2 m", "4.2 m to go" ), Friendly );
        break;
    case 6:
        m_tag = L( "Gut!", "Good!" ), m_tagColor = Friendly, m_tagPerfect = false, m_tagSub.clear(), m_tagAge = 0.0f;
        m_readout = {}, m_readout.m_show = true, m_readout.m_landed = true, m_readout.m_rest = true, m_readout.m_carry = 212.0f,
        m_readout.m_total = 231.0f, m_readout.m_toGo = 87.0f;
        say( L( "Schön im Fairway", "Nicely on the fairway" ), "", Friendly );
        break;
    case 7:
        m_tag = L( "Dünn getroffen", "Thin contact" ), m_tagColor = Calm, m_tagSub = "Slice", m_tagPerfect = false, m_tagAge = 0.0f;
        say( L( "Im Sand", "In the sand" ), L( "Ein schöner Bunkerschlag wartet.", "A nice sand shot awaits." ), Calm );
        break;
    case 8: m_facts.m_lie = SurfaceE::FAIRWAY, m_facts.m_type = ShotTypeE::CHIP, score( 3, 4, "" ); break;
    default: say( L( "Platsch!", "Splash!" ), L( "Ein Strafschlag – der Ball liegt am Ufer bereit.", "One penalty stroke – your ball waits on the bank." ), Calm ); break;
    }
}

void Showcase::update( float dt, bool aiming, bool result, const Camera3D &camera )
{
    m_bannerAge += dt;
    m_tagAge += dt;
    m_readout.m_age += dt;
    m_slowAge += dt;
    m_flash = std::max( 0.0f, m_flash - dt * 2.5f );
    if ( m_inShot ) m_shotTime += dt, m_camSince += dt;
    m_replayEnded = false;
    if ( aiming )
    {
        m_readout.m_show = m_cycleBanners && m_readout.m_show;
        m_vignetteTarget = 0.0f;
    }
    cycleBanners( dt, aiming );

    // Slow motion: eases in and out; holds a moment after the trigger is gone.
    if ( m_slowTrig )
        m_scaleTarget = m_slowWant, m_slowHold = std::max( m_slowHold, 0.35f );
    else if ( ( m_slowHold -= dt ) <= 0.0f )
        m_scaleTarget = 1.0f;
    m_slowTrig = false;
    if ( m_scaleTarget < 1.0f ) m_slowSpent += dt;
    if ( !m_inShot && !result ) m_scaleTarget = 1.0f;
    m_scale = approach( m_scale, m_scaleTarget, m_scaleTarget < m_scale ? 9.0f : 3.0f, dt );

    // The replay.
    if ( m_replayPending >= 0.0f && result && ( m_replayPending -= dt ) < 0.0f ) startReplay();
    if ( m_replay )
    {
        const Vector3 pin = m_terrain ? m_terrain->pin() : Vector3{};
        const float   near = dist2( m_replayBall, pin );
        const bool    slow = near < 2.6f && m_replayBall.y - pin.y < 1.6f && m_replaySlow < SlowMost;
        if ( slow ) m_replaySlow += dt;
        m_replayT += dt * ( slow ? 0.32f : 1.0f );
        // The ball between the recorded moments.
        auto it = std::lower_bound( m_frames.begin(), m_frames.end(), m_replayT, []( const FrameS &f, float t ) { return f.m_t < t; } );
        if ( it == m_frames.end() ) m_replayBall = m_frames.back().m_pos;
        else if ( it == m_frames.begin() ) m_replayBall = it->m_pos;
        else
        {
            const FrameS &a = *( it - 1 ), &b = *it;
            m_replayBall = Vector3Lerp( a.m_pos, b.m_pos, ( m_replayT - a.m_t ) / std::max( b.m_t - a.m_t, 1e-4f ) );
        }
        const Vector3 end = m_frames.back().m_pos;
        if ( !m_replayNear && dist2( m_replayBall, end ) > 26.0f )
        {
            // Far out: a camera chasing the ball from behind and a little to the side, looking on to where it ends.
            Vector3 ahead = m_replayBall;
            for ( const FrameS &f : m_frames )
                if ( f.m_t > m_replayT + 0.25f )
                {
                    ahead = f.m_pos;
                    break;
                }
            Vector3 dir = { ahead.x - m_replayBall.x, 0.0f, ahead.z - m_replayBall.z };
            dir = Vector3Length( dir ) > 0.05f ? Vector3Normalize( dir ) : Vector3Normalize( Vector3{ end.x - m_replayBall.x, 0.0f, end.z - m_replayBall.z } );
            const Vector3 side = { -dir.z, 0.0f, dir.x };
            Vector3       cam = m_replayBall - dir * 9.0f + side * 3.5f + Vector3{ 0, 2.2f, 0 };
            cam.y = std::max( cam.y, m_terrain->heightAt( cam.x, cam.z ) + 1.5f );
            m_replayChase = cam;
            m_replayLook = Vector3Lerp( m_replayBall, end, 0.25f );
            m_replayFov = 46.0f;
        }
        else
        {
            m_replayNear = true;
            m_replayLook = m_replayBall;
            const float d = Vector3Distance( m_replayCam, m_replayBall );
            m_replayFov = clampf( 2.0f * std::atan2( 2.2f + d * 0.12f, d ) * RadToDeg, 12.0f, 50.0f );
        }
        if ( m_replayT > m_replayTo + 1.0f )
        {
            m_replay = false;
            m_replayEnded = true;
        }
    }

    m_resultShown = result;
    g_quiet = quiet();
    g_quietAt = GetTime();

    // Confetti: falls, flutters, turns.
    for ( ConfettiS &c : m_confetti )
    {
        c.m_age += dt;
        if ( c.m_age < 0.0f ) continue;
        c.m_vel.y += 0.55f * dt;
        c.m_vel.x *= 1.0f - 1.2f * dt;
        c.m_vel.y = std::min( c.m_vel.y, 0.22f );
        c.m_pos = c.m_pos + c.m_vel * dt + Vector2{ std::sin( c.m_age * 3.0f + c.m_spin ) * 0.04f * dt, 0.0f };
        c.m_angle += c.m_spin * dt;
    }
    std::erase_if( m_confetti, []( const ConfettiS &c ) { return c.m_age > c.m_life || c.m_pos.y > 1.1f; } );

    // The 3D bits.
    for ( BitS &b : m_bits )
    {
        b.m_age += dt;
        b.m_vel.y -= b.m_fall * dt;
        b.m_vel = b.m_vel * std::max( 0.0f, 1.0f - b.m_drag * dt );
        b.m_pos = b.m_pos + b.m_vel * dt;
        if ( m_terrain )
        {
            const float g = m_terrain->heightAt( b.m_pos.x, b.m_pos.z ) + b.m_size * 0.5f;
            if ( b.m_pos.y < g ) b.m_pos.y = g, b.m_vel = b.m_vel * 0.2f, b.m_vel.y = 0.0f;
        }
    }
    std::erase_if( m_bits, []( const BitS &b ) { return b.m_age > b.m_life; } );

    // EVERGREEN_FX: a divot and a sand burst in front of the camera every two seconds (to look at them).
    if ( m_fx && m_terrain )
    {
        m_fxClock += dt;
        if ( m_fxClock > 2.0f )
        {
            m_fxClock = 0.0f;
            const Vector3 f = Vector3Normalize( camera.target - camera.position );
            const Vector3 p = camera.position + Vector3{ f.x, 0.0f, f.z } * 7.0f;
            const Vector3 g = { p.x, m_terrain->heightAt( p.x, p.z ), p.z };
            static int k = 0;
            divot( g, std::atan2( f.x, f.z ) + ( k % 2 ? 1.2f : -1.2f ), k % 3 == 2 ? SurfaceE::BUNKER : SurfaceE::FAIRWAY );
            ++k;
        }
    }

    // The markers on the screen.
    const Vector3 fwd = Vector3Normalize( camera.target - camera.position );
    for ( MarkerS *m : { &m_drive, &m_record } )
    {
        if ( !m->m_on ) continue;
        const Vector3 top = m->m_pos + Vector3{ 0, 2.1f, 0 };
        m->m_close = Vector3Distance( top, camera.position ) < 9.5f;
        m->m_visible = !m->m_close && Vector3DotProduct( top - camera.position, fwd ) > 1.0f && Vector3Distance( top, camera.position ) < 420.0f;
        m->m_screen = GetWorldToScreen( top, camera );
    }
    m_vignette = approach( m_vignette, result ? m_vignetteTarget : 0.0f, 2.5f, dt );
}

CamModeE Showcase::shotCamera( CamInputS &in, bool putt ) const
{
    in.m_origin = m_facts.m_origin;
    in.m_landing = m_predLanding;
    in.m_rest = m_predRest;
    in.m_cut = m_cut;
    in.m_side = m_side;
    if ( putt )
    {
        in.m_rolling = true;
        return CamModeE::PUTT;
    }
    return m_cam;
}

bool Showcase::startReplay()
{
    if ( m_frames.size() < 10 || !m_terrain ) return false;
    m_replayPending = -1.0f;
    m_replay = true;
    m_replayTo = m_frames.back().m_t;
    m_replayFrom = std::max( m_frames.front().m_t, m_replayTo - 5.5f );
    m_replayT = m_replayFrom;
    m_replaySlow = 0.0f;
    m_replayNear = false;
    ++m_cut;
    m_replayBall = m_frames.front().m_pos;
    const Vector3 pin = m_terrain->pin();
    const Vector3 end = m_frames.back().m_pos;
    // Where the ball came from in its last moments: the camera looks back along that way, low, beyond the end.
    Vector3 from = m_frames.front().m_pos;
    for ( auto it = m_frames.rbegin(); it != m_frames.rend(); ++it )
        if ( dist2( it->m_pos, end ) > 9.0f )
        {
            from = it->m_pos;
            break;
        }
    Vector3 back = { from.x - end.x, 0.0f, from.z - end.z };
    back = Vector3Length( back ) > 0.1f ? Vector3Normalize( back ) : Vector3{ 0, 0, -1 };
    const bool holed = dist2( end, pin ) < 0.3f;
    m_replayStyle = holed ? 0 : 1;
    const Vector3 at = holed ? pin : end;
    for ( float ang : { 28.0f, -28.0f, 50.0f, -50.0f, 10.0f } )
    {
        const float   a = ang * DegToRad;
        const Vector3 d = { -back.x * std::cos( a ) - back.z * std::sin( a ), 0.0f, back.x * std::sin( a ) - back.z * std::cos( a ) };
        Vector3       c = at + d * ( holed ? 6.5f : 9.0f );
        c.y = m_terrain->heightAt( c.x, c.z ) + ( holed ? 0.45f : 1.2f );
        if ( CameraRig::clearView( *m_terrain, c, at + Vector3{ 0, 0.1f, 0 }, 0.05f ) )
        {
            m_replayCam = c;
            return true;
        }
    }
    m_replayCam = at - back * 7.0f + Vector3{ 0, 2.2f, 0 };
    return true;
}

void Showcase::replayCamera( CamInputS &in ) const
{
    in.m_freePos = m_replayNear ? m_replayCam : m_replayChase;
    in.m_freeTarget = m_replayLook;
    in.m_freeFov = m_replayFov;
    in.m_freeRate = 0.0f;
}

bool Showcase::photoKey() const
{
    return IsKeyPressed( KEY_F12 ) || ( IsGamepadAvailable( 0 ) && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_MIDDLE_LEFT ) ) || m_photoAsked ||
           ( m_photoAtStart && !m_photoHookHeld && !m_photo && m_frames.empty() && !m_photoOpened );
}

void Showcase::drawPhotoPad( const Ui &ui ) const
{
    if ( Ui::touch() ) m_photoPad.draw( ui, photoPadPlace() );
}

bool Showcase::photoUpdate( float dt, Vector3 start, Vector3 target, const Terrain &terrain )
{
    SettingsS *st = achievementsSettings();
    auto       stat = [&]( const char *k ) { return st && st->m_stats.count( k ) ? static_cast<int>( st->m_stats.at( k ) ) : 0; };
    if ( !m_photo )
    {
        m_photo = true;
        m_photoOpened = true;
        m_photoAsked = false;
        m_poseOn = false;
        m_poseT = 0.0f;
        m_photoFilter = std::clamp( stat( "photo:filter" ), 0, static_cast<int>( PhotoFilterE::COUNT ) - 1 );
        m_photoFrame = std::clamp( stat( "photo:frame" ), 0, static_cast<int>( PhotoFrameE::COUNT ) - 1 );
        if ( !photoFrameOpen( m_photoFrame ) ) m_photoFrame = 0;
        m_photoPos = start;
        const Vector3 d = Vector3Normalize( target - start );
        m_photoYaw = std::atan2( d.x, d.z );
        m_photoPitch = std::asin( clampf( d.y, -0.99f, 0.99f ) );
        m_photoFov = 45.0f;
        m_photoPad.reset();
        return true;
    }
    const bool pad = IsGamepadAvailable( 0 );
    auto axis = [&]( int a ) { return pad ? ( std::fabs( GetGamepadAxisMovement( 0, a ) ) > 0.15f ? GetGamepadAxisMovement( 0, a ) : 0.0f ) : 0.0f; };
    // The buttons (mouse, touch): filter, frame, pose, photo, back.
    int          clicked = -1;
    PhotoPadOutS fingers;
    if ( Ui::touch() )
    {
        fingers = photoFingers( m_photoPad, dt );
        clicked = fingers.m_button;
    }
    else if ( IsMouseButtonPressed( MOUSE_BUTTON_LEFT ) )
        for ( int b = 0; b < static_cast<int>( PhotoButtonE::COUNT ); ++b )
            if ( CheckCollisionPointRec( Ui::mouse(), photoButton( static_cast<PhotoButtonE>( b ) ) ) ) clicked = b;
    if ( IsKeyPressed( KEY_ESCAPE ) || IsKeyPressed( KEY_F12 ) || IsKeyPressed( KEY_BACKSPACE ) || clicked == static_cast<int>( PhotoButtonE::BACK ) ||
         ( pad && ( IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT ) || IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_MIDDLE_LEFT ) ) ) )
    {
        m_photo = false;
        m_poseOn = false;
        return false;
    }
    // The looks: 1 / d-pad left-right the filter, 2 / d-pad up-down the frame, 3 or P / X the pose (kept in the settings).
    const int filterStep = IsKeyPressed( KEY_ONE ) || clicked == static_cast<int>( PhotoButtonE::FILTER ) || ( pad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT ) ) ? 1
                           : pad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_LEFT_FACE_LEFT )                                                                        ? -1
                                                                                                                                                                      : 0;
    const int frameStep = IsKeyPressed( KEY_TWO ) || clicked == static_cast<int>( PhotoButtonE::FRAME ) || ( pad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_LEFT_FACE_DOWN ) ) ? 1
                          : pad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_LEFT_FACE_UP )                                                                         ? -1
                                                                                                                                                                    : 0;
    if ( filterStep != 0 )
    {
        const int n = static_cast<int>( PhotoFilterE::COUNT );
        m_photoFilter = ( ( m_photoFilter + filterStep ) % n + n ) % n;
        if ( st ) st->m_stats["photo:filter"] = static_cast<float>( m_photoFilter );
    }
    if ( frameStep != 0 )
    {
        m_photoFrame = photoFrameNext( m_photoFrame, frameStep );
        if ( st ) st->m_stats["photo:frame"] = static_cast<float>( m_photoFrame );
    }
    if ( IsKeyPressed( KEY_THREE ) || IsKeyPressed( KEY_P ) || clicked == static_cast<int>( PhotoButtonE::POSE ) || ( pad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT ) ) )
    {
        m_poseOn = !m_poseOn;
        m_poseT = 0.0f;
    }
    if ( m_poseOn ) m_poseT += dt;
    // Look: arrows, the right stick, the mouse with the right button held; a finger drags anywhere beside the buttons.
    float yaw = ( IsKeyDown( KEY_LEFT ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_RIGHT ) ? 1.0f : 0.0f ) - axis( GAMEPAD_AXIS_RIGHT_X );
    float pitch = ( IsKeyDown( KEY_UP ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_DOWN ) ? 1.0f : 0.0f ) - axis( GAMEPAD_AXIS_RIGHT_Y );
    m_photoYaw += yaw * 1.2f * dt;
    m_photoPitch += pitch * 0.9f * dt;
    const bool pressed = IsMouseButtonPressed( MOUSE_BUTTON_LEFT );
    if ( pressed ) m_photoDrag = clicked < 0 && !Ui::touch();
    m_photoYaw -= fingers.m_look.x * m_photoFov / 45.0f;   // through a long lens a finger turns it less
    m_photoPitch += fingers.m_look.y * m_photoFov / 45.0f;
    if ( !IsMouseButtonDown( MOUSE_BUTTON_LEFT ) ) m_photoDrag = false;
    if ( IsMouseButtonDown( MOUSE_BUTTON_RIGHT ) || ( m_photoDrag && !pressed ) )   // the first frame's delta is the jump to the finger
    {
        const Vector2 md = GetMouseDelta();
        m_photoYaw -= md.x * 0.004f;
        m_photoPitch -= md.y * 0.004f;
    }
    m_photoPitch = clampf( m_photoPitch, -1.4f, 1.4f );
    const Vector3 fwd = { std::sin( m_photoYaw ) * std::cos( m_photoPitch ), std::sin( m_photoPitch ), std::cos( m_photoYaw ) * std::cos( m_photoPitch ) };
    const Vector3 flatF = Vector3Normalize( { fwd.x, 0.0f, fwd.z } );
    const Vector3 right = { -flatF.z, 0.0f, flatF.x };
    // Move: WASD, the left stick; R/F (shoulders) up and down; Shift faster.
    const float speed = ( IsKeyDown( KEY_LEFT_SHIFT ) ? 24.0f : 7.0f ) * dt;
    const float fb = ( IsKeyDown( KEY_W ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_S ) ? 1.0f : 0.0f ) - axis( GAMEPAD_AXIS_LEFT_Y ) + fingers.m_walk.y;
    const float lr = ( IsKeyDown( KEY_D ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_A ) ? 1.0f : 0.0f ) + axis( GAMEPAD_AXIS_LEFT_X ) + fingers.m_walk.x;
    const float ud = ( IsKeyDown( KEY_R ) ? 1.0f : 0.0f ) - ( IsKeyDown( KEY_F ) ? 1.0f : 0.0f ) +
                     ( pad && IsGamepadButtonDown( 0, GAMEPAD_BUTTON_RIGHT_TRIGGER_1 ) ? 1.0f : 0.0f ) -
                     ( pad && IsGamepadButtonDown( 0, GAMEPAD_BUTTON_LEFT_TRIGGER_1 ) ? 1.0f : 0.0f );
    m_photoPos = m_photoPos + fwd * ( fb * speed ) + right * ( lr * speed ) + Vector3{ 0, ud * speed, 0 };
    m_photoPos.y = std::max( m_photoPos.y, std::max( terrain.heightAt( m_photoPos.x, m_photoPos.z ), terrain.waterLevelAt( m_photoPos.x, m_photoPos.z ) ) + 0.15f );
    // Zoom: the wheel, +/-, the triggers.
    float zoom = -GetMouseWheelMove() * 3.0f + ( IsKeyDown( KEY_MINUS ) ? 30.0f * dt : 0.0f ) - ( IsKeyDown( KEY_EQUAL ) ? 30.0f * dt : 0.0f );
    if ( pad ) zoom += ( GetGamepadAxisMovement( 0, GAMEPAD_AXIS_LEFT_TRIGGER ) - GetGamepadAxisMovement( 0, GAMEPAD_AXIS_RIGHT_TRIGGER ) ) * 20.0f * dt;
    if ( fingers.m_zoom != 1.0f ) m_photoFov = 2.0f * std::atan( std::tan( m_photoFov * 0.5f * DegToRad ) * fingers.m_zoom ) * RadToDeg;
    m_photoFov = clampf( m_photoFov + zoom, 12.0f, 75.0f );
    // The depth of field: off, soft, strong.
    if ( IsKeyPressed( KEY_T ) || ( pad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_RIGHT_FACE_UP ) ) )
        m_photoDof = m_photoDof >= 2.0f ? 0.0f : m_photoDof + 1.0f;
    if ( IsKeyPressed( KEY_SPACE ) || IsKeyPressed( KEY_ENTER ) || clicked == static_cast<int>( PhotoButtonE::SHOOT ) ||
         ( pad && IsGamepadButtonPressed( 0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN ) ) )
        m_capture = true, m_wantPhoto = true, m_shutter = true;
    if ( m_photoAtStart && std::getenv( "EVERGREEN_PHOTO_LOOK" ) )
    {
        // Screenshots: EVERGREEN_PHOTO_LOOK=filter,frame[,pose[,snap]] (e.g. 1,2,1,1: warm, postcard, posing, a photo
        // taken after a second: it lands in the photos folder, the clubhouse's notice board shows it).
        const char *e = std::getenv( "EVERGREEN_PHOTO_LOOK" );
        int         f = 0, fr = 0, po = 0, snap = 0;
        std::sscanf( e, "%d,%d,%d,%d", &f, &fr, &po, &snap );
        m_photoFilter = std::clamp( f, 0, static_cast<int>( PhotoFilterE::COUNT ) - 1 );
        m_photoFrame = std::clamp( fr, 0, static_cast<int>( PhotoFrameE::COUNT ) - 1 );
        if ( po && !m_poseOn ) m_poseOn = true, m_poseT = 0.0f;
        static float age = 0.0f;
        age += dt;
        if ( snap && age > 1.0f && age - dt <= 1.0f ) m_capture = true, m_wantPhoto = true, m_shutter = true;
    }
    return true;
}

void Showcase::photoCamera( CamInputS &in ) const
{
    const Vector3 fwd = { std::sin( m_photoYaw ) * std::cos( m_photoPitch ), std::sin( m_photoPitch ), std::cos( m_photoYaw ) * std::cos( m_photoPitch ) };
    in.m_freePos = m_photoPos;
    in.m_freeTarget = m_photoPos + fwd * 10.0f;
    in.m_freeFov = m_photoFov;
    in.m_freeRate = 0.0f;
}

void Showcase::afterFrame()
{
    if ( !m_wantPhoto ) return;
    m_wantPhoto = false;
    m_capture = false;
    namespace fs = std::filesystem;
    std::error_code ec;
    const std::string base = dataDir();
    const fs::path  dir = fs::path( std::u8string( base.begin(), base.end() ) ) / "photos";
    fs::create_directories( dir, ec );
    const std::time_t now = std::time( nullptr );
    std::tm           tmv{};
#ifdef _WIN32
    localtime_s( &tmv, &now );
#else
    localtime_r( &now, &tmv );
#endif
    char name[64];
    std::snprintf( name, sizeof( name ), "evergreen_%04d%02d%02d_%02d%02d%02d.png", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour,
                   tmv.tm_min, tmv.tm_sec );
    const std::u8string u = ( dir / name ).u8string();
    const std::string   path( u.begin(), u.end() );
    const int           w = GetRenderWidth(), h = GetRenderHeight();
    unsigned char      *pixels = rlReadScreenPixels( w, h );
    Image               shot = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
    if ( ExportImage( shot, path.c_str() ) ) m_lastPhoto = path;
    UnloadImage( shot );
    m_flash = 1.0f;
}

void Showcase::draw3D( Renderer &r, const Terrain &terrain ) const
{
    if ( r.inShadowPass() ) return;
    for ( const MarkerS *m : { &m_record, &m_drive } )
        if ( m->m_on && !m->m_close )
        {
            const float yaw = m == &m_drive ? 0.6f : -0.4f;
            r.draw( m_pennant, LitModeE::PLAIN, MatrixMultiply( MatrixRotateY( yaw ), MatrixTranslate( m->m_pos.x, terrain.heightAt( m->m_pos.x, m->m_pos.z ) - 0.05f, m->m_pos.z ) ),
                    m == &m_drive ? Color{ 170, 214, 255, 255 } : Color{ 255, 226, 150, 255 } );
        }
    if ( m_bits.empty() ) return;
    static thread_local std::vector<Vector3> pts;
    static thread_local std::vector<Color>   cols;
    static thread_local std::vector<float>   rad;
    pts.clear(), cols.clear(), rad.clear();
    for ( const BitS &b : m_bits )
    {
        const float f = b.m_age / b.m_life;
        Color       c = b.m_color;
        c.a = static_cast<unsigned char>( c.a * clampf( ( 1.0f - f ) * 2.5f, 0.0f, 1.0f ) );
        pts.push_back( b.m_pos );
        cols.push_back( c );
        // A sparkle twinkles; far bits grow a little so they still read.
        const float d = Vector3Distance( r.cameraPosition(), b.m_pos );
        float       s = b.m_size * ( 1.0f + d * 0.012f );
        if ( b.m_glow ) s *= 0.7f + 0.6f * std::fabs( std::sin( b.m_age * 23.0f + b.m_pos.x * 7.0f ) );
        rad.push_back( s );
    }
    r.drawSoftDots( pts.data(), cols.data(), rad.data(), static_cast<int>( pts.size() ) );
}

void Showcase::lens( Renderer &r, const Camera3D &camera ) const
{
    if ( m_replay )
    {
        r.setLens( Vector3Distance( camera.position, m_replayBall ), m_replayNear ? 0.55f : 0.3f );
        return;
    }
    if ( m_photo && m_photoDof > 0.0f && m_terrain )
    {
        // Focus on what the middle of the picture shows: a march along the view to the ground.
        const Vector3 d = Vector3Normalize( camera.target - camera.position );
        float         f = 60.0f;
        if ( m_hasSubject )
        {
            // The golfer near the middle of the picture: in focus.
            const Vector3 to = m_subject - camera.position;
            const float   dist = Vector3Length( to );
            if ( dist > 0.1f && Vector3DotProduct( to / dist, d ) > std::cos( 14.0f * DegToRad ) )
            {
                r.setLens( dist, m_photoDof * 0.45f );
                return;
            }
        }
        for ( float t = 0.5f; t < 400.0f; t *= 1.08f )
        {
            const Vector3 p = camera.position + d * t;
            if ( p.y < m_terrain->heightAt( p.x, p.z ) )
            {
                f = t;
                break;
            }
        }
        r.setLens( f, m_photoDof * 0.45f );
        return;
    }
    r.setLens( 50.0f, 0.0f );
}

}   // namespace evergreen
