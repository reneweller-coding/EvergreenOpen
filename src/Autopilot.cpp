/**
 * @file Autopilot.cpp
 * @brief Planning by simulation, the error model, the skill levels.
 * @author Rene Weller
 */
#include "Autopilot.h"

#include "Clubs.h"
#include "Favourite.h"
#include "Lang.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

constexpr float PlanStep = 1.0f / 120.0f;   ///< the planner flies at half the game's rate

/** @return the direction (yaw) from a point to another */
float yawTo( Vector3 from, Vector2 to )
{
    return std::atan2( to.x - from.x, to.y - from.z );
}

/** @return the shot is a short one: a chip, or a wedge swung softly */
bool shortShot( const ShotSetupS &s, float power )
{
    return s.m_type == ShotTypeE::CHIP || ( club( s.m_club ).m_kind == ClubKindE::WEDGE && power < 0.92f );
}

/** @return how much harder a lie makes the direction */
float lieDirection( SurfaceE lie )
{
    switch ( lie )
    {
    case SurfaceE::SEMIROUGH: return 1.1f;
    case SurfaceE::ROUGH: return 1.3f;
    case SurfaceE::BUNKER: return 1.35f;
    case SurfaceE::FOREST: return 1.5f;
    default: return 1.0f;
    }
}

/** @return how much harder a lie makes the distance */
float lieDistance( SurfaceE lie )
{
    switch ( lie )
    {
    case SurfaceE::SEMIROUGH: return 1.15f;
    case SurfaceE::ROUGH: return 1.5f;
    case SurfaceE::BUNKER: return 1.7f;
    case SurfaceE::FOREST: return 1.6f;
    case SurfaceE::FRINGE: return 0.9f;
    default: return 1.0f;
    }
}

}   // namespace

float skillOf( SkillLevelE level )
{
    // Calibrated with --sim --suite balance (see docs/ARCHITECTURE.md for the table).
    switch ( level )
    {
    case SkillLevelE::BEGINNER: return 0.36f;
    case SkillLevelE::CLUB: return 0.52f;
    case SkillLevelE::GOOD: return 0.71f;
    case SkillLevelE::PRO: return 0.92f;
    default: return 0.5f;
    }
}

const char *skillLevelName( SkillLevelE level )
{
    switch ( level )
    {
    case SkillLevelE::BEGINNER: return L( "Einsteiger", "Beginner" );
    case SkillLevelE::CLUB: return L( "Clubspieler", "Club player" );
    case SkillLevelE::GOOD: return L( "Könner", "Good player" );
    case SkillLevelE::PRO: return L( "Profi", "Pro" );
    default: return "";
    }
}

float positionValue( const Terrain &t, Vector3 pos )
{
    const Vector3  pin = t.pin();
    const float    d = Vector2Distance( { pos.x, pos.z }, { pin.x, pin.z } );
    const SurfaceE s = t.surfaceAt( pos.x, pos.z );
    if ( s == SurfaceE::PUTTING_GREEN || ( s == SurfaceE::FRINGE && d < 12.0f ) )
    {
        if ( d < 0.15f ) return 1.0f;
        return 1.0f + clampf( 0.22f + 0.08f * d, 0.0f, 1.2f ) + ( s == SurfaceE::FRINGE ? 0.1f : 0.0f );
    }
    float v = 2.2f + 0.0052f * d;
    switch ( s )
    {
    case SurfaceE::SEMIROUGH: v += 0.08f; break;
    case SurfaceE::ROUGH: v += 0.25f; break;
    case SurfaceE::BUNKER: v += 0.4f; break;
    case SurfaceE::FOREST: v += 0.75f; break;
    case SurfaceE::PATH: v += 0.05f; break;
    case SurfaceE::OB:
    case SurfaceE::WATER: v += 1.5f; break;
    default: break;
    }
    // Trees right in the way to the green: a punch out sideways is likely.
    static thread_local std::vector<int> near;
    const Vector2 dir = Vector2Normalize( Vector2{ pin.x - pos.x, pin.z - pos.z } );
    for ( float a = 4.0f; a < std::min( 30.0f, d ); a += 4.0f )
    {
        const Vector2 q = Vector2{ pos.x, pos.z } + dir * a;
        t.treesNear( q.x, q.y, 3.5f, near );
        for ( int i : near )
            if ( t.trees()[i].m_height > 6.0f )
            {
                v += 0.35f;
                a = 1e9f;
                break;
            }
    }
    return v;
}

const Vector2 *RouteS::next( Vector3 ball, Vector3 pin ) const
{
    const float left = Vector2Distance( { ball.x, ball.z }, { pin.x, pin.z } );
    for ( const Vector2 &s : m_spots )
        if ( Vector2Distance( s, { pin.x, pin.z } ) < left - 25.0f && Vector2Distance( s, { ball.x, ball.z } ) > 100.0f ) return &s;   // a nearer one is not worth a stroke
    return nullptr;
}

Autopilot::Autopilot( float skill, unsigned seed ) : m_skill( clampf( skill, 0.0f, 1.0f ) ), m_rng( seed )
{
}

void Autopilot::beginHole()
{
    if ( m_style.m_streaky <= 0.0f || m_skill >= 0.999f ) return;
    m_formLog = 0.55f * m_formLog + m_rng.normal() * 0.32f * m_style.m_streaky;
    m_form = std::exp( clampf( m_formLog, -0.6f, 0.6f ) );
}

float Autopilot::errorScale() const
{
    return m_form * ( 1.0f + 0.3f * m_pressure * ( 1.0f - 0.5f * m_skill ) );
}

float Autopilot::directionSigma( const ShotSetupS &s, SurfaceE lie ) const
{
    if ( m_skill >= 0.999f ) return 0.0f;
    const float miss = 1.0f - m_skill;
    if ( s.m_type == ShotTypeE::PUTT ) return 0.0f;   // the putt's line is part of the read (plan())
    const ClubKindE k = club( s.m_club ).m_kind;
    if ( s.m_type == ShotTypeE::CHIP || ( k == ClubKindE::WEDGE && lie == SurfaceE::BUNKER ) )
        return ( 0.12f + 0.6f * miss ) * m_style.m_shortGame * errorScale();
    const float kind = k == ClubKindE::WOOD ? 1.2f : k == ClubKindE::WEDGE ? 0.8f : 1.0f;
    return ( 0.35f + 1.1f * miss ) * kind * lieDirection( lie ) * ( 1.15f - 0.3f * m_lastAccuracy ) * m_style.m_fullShots *
           errorScale();
}

float Autopilot::powerSigma( const ShotSetupS &s, SurfaceE lie, float power ) const
{
    if ( m_skill >= 0.999f ) return 0.0f;
    const float miss = 1.0f - m_skill;
    if ( s.m_type == ShotTypeE::PUTT ) return ( 0.06f + 0.12f * miss ) * ( 1.15f - 0.3f * m_lastPutting ) * m_style.m_putting * errorScale();
    if ( shortShot( s, power ) ) return ( 0.04f + 0.12f * miss ) * lieDistance( lie ) * m_style.m_shortGame * errorScale();
    return ( 0.03f + 0.06f * miss ) * lieDistance( lie ) * m_style.m_fullShots * errorScale();
}

float Autopilot::evaluate( const HolePlay &play, const CharacterS &golfer, const ShotSetupS &s, float power,
                           ShotPlanS *out ) const
{
    const Terrain &t = play.terrain();
    SwingResultS   sw;
    sw.m_power = power;
    const BallLaunchS l = computeLaunch( s, sw, golfer, play.lie() );
    BallS             b;
    launchBall( b, play.ballPos(), l.m_vel, l.m_spin );
    BallWorldS w = play.world();
    w.m_flagstick = play.lie() != SurfaceE::PUTTING_GREEN;
    // A weaker player reads the wind worse.
    w.m_windScale *= 0.55f + 0.45f * m_skill;
    simulateBall( b, w, PlanStep, nullptr, 30.0f );
    float v;
    switch ( b.m_phase )
    {
    case BallPhaseE::HOLED: v = 0.0f; break;
    case BallPhaseE::WATER: v = 1.0f + positionValue( t, findDrop( t, b.m_splash, play.ballPos() ) ); break;
    case BallPhaseE::OUT: v = 1.0f + positionValue( t, play.ballPos() ); break;
    default:
        v = t.surfaceAt( b.m_pos.x, b.m_pos.z ) == SurfaceE::OB ? 1.0f + positionValue( t, play.ballPos() )
                                                                 : positionValue( t, b.m_pos );
        // Going nowhere (stuck under a bunker's face, against a slope) is worse than it looks.
        if ( s.m_type != ShotTypeE::PUTT && Vector3Distance( b.m_pos, play.ballPos() ) < 2.5f ) v += 0.6f;
        break;
    }
    if ( out )
    {
        out->m_setup = s;
        out->m_power = power;
        out->m_value = v;
        out->m_rest = b.m_pos;
        out->m_restLie = t.surfaceAt( b.m_pos.x, b.m_pos.z );
    }
    return v;
}

float Autopilot::forgiven( const HolePlay &play, const CharacterS &golfer, const ShotPlanS &c ) const
{
    ShotSetupS     s = c.m_setup;
    const SurfaceE lie = play.lie();
    const float    aim = s.m_aim, miss = 1.0f - m_skill;
    const bool     putt = s.m_type == ShotTypeE::PUTT;
    // Spread as angles: the putt's line, else about a degree per meter window and the curve with it.
    const float spread = putt ? ( 0.9f + 2.0f * miss ) * DegToRad
                              : std::max( 1.2f, 1.8f * directionSigma( s, lie ) + 0.6f ) * DegToRad;
    const float ps = std::max( putt ? 0.05f : 0.03f, powerSigma( s, lie, c.m_power ) );
    float       sum = c.m_value;
    for ( float k : { -1.0f, 1.0f } )
    {
        s.m_aim = aim + k * spread;
        sum += evaluate( play, golfer, s, c.m_power, nullptr );
    }
    s.m_aim = aim;
    for ( float k : { -1.0f, 1.0f } ) sum += evaluate( play, golfer, s, clampf( c.m_power * ( 1.0f + k * ps ), 0.02f, 1.0f ), nullptr );
    if ( putt ) return sum;
    // Full shots: the wider misses too (a ravine or a pond just short or long of the target).
    for ( float k : { -2.0f, 2.0f } ) sum += evaluate( play, golfer, s, clampf( c.m_power * ( 1.0f + k * ps ), 0.02f, 1.0f ), nullptr );
    s.m_aim = aim + 2.0f * spread;
    sum += evaluate( play, golfer, s, c.m_power, nullptr );
    s.m_aim = aim - 2.0f * spread;
    sum += evaluate( play, golfer, s, c.m_power, nullptr );
    return sum * ( 5.0f / 9.0f );   // comparable with the putts' five samples
}

void Autopilot::considerFavourite( const HolePlay &play, const CharacterS &golfer, ShotPlanS &best, float bestV ) const
{
    const FavouriteE f = golfer.m_favourite;
    if ( f == FavouriteE::NONE || m_charge < FavouriteFull ) return;
    const SurfaceE lie = play.lie();
    const float    d = play.distanceToPin();
    if ( f == FavouriteE::CALM_PUTT )
    {
        // The same line, a calmer hand: for the putts that matter, not for the tap-ins and not for a lag from afar.
        if ( best.m_setup.m_type == ShotTypeE::PUTT && favouriteFits( f, best.m_setup.m_club, lie, play.onTee(), d ) && d > 3.0f && d < 9.0f )
            best.m_setup.m_favourite = f;
        return;
    }
    if ( best.m_setup.m_type == ShotTypeE::PUTT ) return;
    const int chosen = favouriteClub( f, best.m_setup.m_club, lie, play.onTee(), d );
    if ( chosen < 0 ) return;
    const Vector3 ball = play.ballPos(), pin = play.terrain().pin();
    const float   toPin = yawTo( ball, { pin.x, pin.z } ), along = play.terrain().alongOf( { ball.x, ball.z } );
    ShotPlanS     own;
    float         ownV = 1e9f;
    std::vector<ShotPlanS> cands;
    for ( int c : { chosen - 1, chosen } )
    {
        if ( c < 0 || !favouriteFits( f, c, lie, play.onTee(), d ) ) continue;
        ShotSetupS s;
        s.m_club = c;
        s.m_favourite = f;
        const float carry = nominalCarry( s, golfer, lie );
        const float centre = carry * 1.05f >= d ? toPin : yawTo( ball, play.terrain().centreAt( along + carry * 1.02f ) );
        // The stinger and the big drive run on, the others are flown near the pin.
        std::vector<float> powers = { 1.0f };
        if ( carry > d * 0.8f )
            for ( powers.clear(); float k : { 0.98f, 0.93f, 0.86f, 0.78f } ) powers.push_back( clampf( d * k / carry, 0.2f, 1.0f ) );
        for ( int side : { 1, -1 } )
        {
            if ( side < 0 && f != FavouriteE::BEND ) break;
            s.m_side = f == FavouriteE::BEND ? side : 0;
            for ( float p : powers )
            {
                s.m_aim = centre;
                s.m_lead = favouriteLead( play.world(), ball, s, golfer, lie, p );   // the same for the fan's few degrees
                for ( float a = -12.0f; a <= 12.0f; a += 3.0f )
                {
                    s.m_aim = centre + a * DegToRad;
                    ShotPlanS q;
                    evaluate( play, golfer, s, p, &q );
                    q.m_value += 0.002f * std::fabs( a );
                    cands.push_back( q );
                }
            }
        }
    }
    std::sort( cands.begin(), cands.end(), []( const ShotPlanS &a, const ShotPlanS &b ) { return a.m_value < b.m_value; } );
    for ( size_t i = 0; i < std::min<size_t>( 4, cands.size() ); ++i )
        if ( const float v = forgiven( play, golfer, cands[i] ); v < ownV ) ownV = v, own = cands[i];
    // Sparingly: only where it is worth a tenth of a stroke. The lob hardly ever is the clever shot, it is the beautiful one: played
    // where it costs next to nothing.
    if ( ownV < bestV - 5.0f * ( f == FavouriteE::FLOP ? -0.06f : 0.1f ) ) best = own;
}

ShotPlanS Autopilot::plan( const HolePlay &play, const CharacterS &golfer )
{
    const Terrain &t = play.terrain();
    const Vector3  ball = play.ballPos();
    const Vector3  pin = t.pin();
    const float    d = play.distanceToPin();
    const SurfaceE lie = play.lie();
    const float    toPin = yawTo( ball, { pin.x, pin.z } );
    m_lastLie = lie;
    m_lastDist = d;
    m_lastAccuracy = golfer.m_accuracy;
    m_lastPutting = golfer.m_putting;
    // A way to follow: the full strokes go at its next spot instead of the pin.
    const Vector2 *spot = m_route && lie != SurfaceE::PUTTING_GREEN ? m_route->next( ball, pin ) : nullptr;
    if ( spot && !play.onTee() )
    {
        ShotSetupS s;
        while ( s.m_club < putterIndex() - 1 && !clubAllowed( s.m_club, lie, play.onTee() ) ) ++s.m_club;
        // The bold spot must be in reach; laying up only makes sense where the green is.
        if ( ( m_route->m_inReach ? Vector2Distance( *spot, { ball.x, ball.z } ) : d ) > nominalCarry( s, golfer, lie ) * 1.1f + 5.0f ) spot = nullptr;
    }
    const float reach = spot ? Vector2Distance( *spot, { ball.x, ball.z } ) : d, toSpot = spot ? yawTo( ball, *spot ) : toPin;
    std::vector<ShotPlanS> cands;
    cands.reserve( 1024 );
    auto add = [&]( const ShotSetupS &s, float pw, float extra )
    {
        ShotPlanS p;
        evaluate( play, golfer, s, clampf( pw, 0.02f, 1.0f ), &p );
        p.m_value += extra;
        if ( spot ) p.m_value += 0.06f * std::max( Vector2Distance( *spot, { p.m_rest.x, p.m_rest.z } ) - 5.0f, 0.0f );
        cands.push_back( p );
    };

    const bool green = lie == SurfaceE::PUTTING_GREEN || ( lie == SurfaceE::FRINGE && d < 12.0f );
    if ( green )
    {
        // Putts: a fan of lines and paces round the direct one.
        ShotSetupS s;
        s.m_club = putterIndex();
        s.m_type = ShotTypeE::PUTT;
        s.m_puttRange = puttRangeFor( d );
        for ( float a = -12.0f; a <= 12.0f; a += 1.0f )
            for ( float k : { 0.9f, 1.0f, 1.1f, 1.2f, 1.35f, 1.55f, 1.8f } )
            {
                s.m_aim = toPin + a * DegToRad * std::min( 1.0f, 4.0f / std::max( d, 1.0f ) + 0.3f );
                add( s, d * k / s.m_puttRange, 0.004f * std::fabs( a ) + ( k < 1.0f ? 0.03f : 0.0f ) );
            }
    }
    else
    {
        const float along = t.alongOf( { ball.x, ball.z } );
        const bool  sand = lie == SurfaceE::BUNKER;
        const int   lw = putterIndex() - 1, sw = putterIndex() - 2, gw = putterIndex() - 3, pw = putterIndex() - 4;
        // Chips near the green: low runners with a few clubs, the power scanned.
        if ( d < 45.0f && !sand )
            for ( int c : { sw, pw, putterIndex() - 5, putterIndex() - 7 } )
            {
                ShotSetupS s;
                s.m_club = c;
                s.m_type = ShotTypeE::CHIP;
                for ( float a = -6.0f; a <= 6.0f; a += 2.0f )
                    for ( float p = 0.12f; p <= 1.0f; p += 0.08f )
                    {
                        s.m_aim = toPin + a * DegToRad;
                        add( s, p, 0.0f );
                    }
            }
        // Pitches and sand shots: the wedges, full and lofted, at the power that carries the distance and round it.
        if ( d < 115.0f || sand )
            for ( int c : { lw, sw, gw, pw } )
                for ( ShotTypeE type : { ShotTypeE::NORMAL, ShotTypeE::LOB } )
                {
                    if ( !clubAllowed( c, lie, play.onTee() ) ) continue;
                    ShotSetupS s;
                    s.m_club = c;
                    s.m_type = type;
                    const float carry = nominalCarry( s, golfer, lie );
                    if ( !sand && carry < d * 0.75f ) continue;
                    const float p0 = d / std::max( carry, 1.0f );
                    if ( sand )
                    {
                        // Out first: a wide fan, from soft to full.
                        for ( float a = -50.0f; a <= 50.0f; a += 10.0f )
                            for ( float k : { 0.55f, 0.75f, 0.9f, 1.0f, 1.15f, 1.35f } )
                            {
                                s.m_aim = toPin + a * DegToRad;
                                add( s, std::max( 0.35f, p0 * k ), 0.002f * std::fabs( a ) );
                            }
                        continue;
                    }
                    for ( float a = -6.0f; a <= 6.0f; a += 2.0f )
                        for ( float k : { 0.86f, 0.93f, 1.0f, 1.06f } )
                        {
                            s.m_aim = toPin + a * DegToRad;
                            add( s, p0 * k, 0.0f );
                        }
                }
        // Full shots: the longest clubs that do not fly much past the pin.
        std::vector<int> clubs;
        for ( int c = 0; c < putterIndex(); ++c )
        {
            if ( !clubAllowed( c, lie, play.onTee() ) ) continue;
            ShotSetupS s;
            s.m_club = c;
            if ( nominalCarry( s, golfer, lie ) <= reach * 1.12f + 8.0f ) clubs.push_back( c );
            if ( clubs.size() >= 3 ) break;
        }
        if ( clubs.empty() ) clubs.push_back( putterIndex() - 1 );
        for ( int c : clubs )
        {
            ShotSetupS s;
            s.m_club = c;
            s.m_type = ShotTypeE::NORMAL;
            const float carry = nominalCarry( s, golfer, lie );
            // Aim at the pin when it is in reach, else at the fairway where the ball comes down.
            const float centre = spot || carry * 1.05f >= d ? toSpot : yawTo( ball, t.centreAt( along + carry * 1.02f ) );
            std::vector<float> powers = { 1.0f };
            if ( carry > reach * 0.8f )
                powers = { clampf( reach * 0.98f / carry, 0.2f, 1.0f ), clampf( reach * 0.92f / carry, 0.2f, 1.0f ), clampf( reach * 0.84f / carry, 0.2f, 1.0f ) };
            for ( float a = -21.0f; a <= 21.0f; a += 3.0f )
                for ( float p : powers )
                {
                    s.m_aim = centre + a * DegToRad;
                    add( s, p, 0.002f * std::fabs( a ) );
                }
            // Under the branches: a punch.
            if ( lie == SurfaceE::FOREST || lie == SurfaceE::ROUGH )
            {
                s.m_type = ShotTypeE::PUNCH;
                for ( float a = -40.0f; a <= 40.0f; a += 8.0f )
                {
                    s.m_aim = centre + a * DegToRad;
                    add( s, 1.0f, 0.0f );
                }
            }
        }
    }
    // The best few once more with the errors this golfer makes: the plan that forgives them wins.
    std::sort( cands.begin(), cands.end(), []( const ShotPlanS &a, const ShotPlanS &b ) { return a.m_value < b.m_value; } );
    ShotPlanS best = cands.empty() ? ShotPlanS{} : cands[0];
    float     bestV = 1e9f;
    const float miss = 1.0f - m_skill;
    for ( size_t i = 0; i < std::min<size_t>( 8, cands.size() ); ++i )
    {
        const ShotPlanS &c = cands[i];
        const float      sum = forgiven( play, golfer, c );
        if ( sum < bestV )
        {
            bestV = sum;
            best = c;
        }
    }
    considerFavourite( play, golfer, best, bestV );
    // On the green: the read. Some of the break is missed, the line is a little off.
    if ( best.m_setup.m_type == ShotTypeE::PUTT && m_skill < 0.999f )
    {
        const float scale = m_style.m_putting * errorScale() * ( 1.15f - 0.3f * golfer.m_putting );
        const float brk = best.m_setup.m_aim - toPin;
        const float read = 1.0f + ( -0.12f * miss + m_rng.normal() * ( 0.08f + 0.4f * miss ) ) * scale;
        const float line = m_rng.normal() * ( 0.9f + 2.0f * miss ) * scale * DegToRad;
        // The calm putt sees the whole line and forgives half of an unsteady hand.
        const float calm = best.m_setup.m_favourite == FavouriteE::CALM_PUTT ? favouriteShape( FavouriteE::CALM_PUTT ).m_error : 1.0f;
        best.m_setup.m_aim = toPin + brk * ( 1.0f + ( read - 1.0f ) * calm ) + line * calm;
        m_lastLine = std::fabs( line ) * RAD2DEG;
    }
    return best;
}

SwingResultS Autopilot::swing( const ShotPlanS &plan, float window )
{
    (void)window;
    SwingResultS r;
    if ( m_skill >= 0.999f )
    {
        r.m_power = plan.m_power;
        r.m_perfect = true;
        return r;
    }
    const ShotSetupS &s = plan.m_setup;
    const float       miss = 1.0f - m_skill;
    const bool        putt = s.m_type == ShotTypeE::PUTT;
    float             power = plan.m_power * ( 1.0f + m_rng.normal() * powerSigma( s, m_lastLie, plan.m_power ) );
    float             error = m_rng.normal() * directionSigma( s, m_lastLie );
    // Now and then a shot goes wrong: fluffed, thinned or pulled. Rougher lies make it likelier.
    if ( !putt )
    {
        const bool  rough = m_lastLie == SurfaceE::ROUGH || m_lastLie == SurfaceE::BUNKER || m_lastLie == SurfaceE::FOREST;
        const float chance = ( 0.003f + 0.09f * miss * miss ) * m_style.m_mistakes * ( rough ? 1.8f : 1.0f ) * errorScale();
        if ( m_rng.uniform() < chance )
        {
            if ( shortShot( s, plan.m_power ) )
                power *= m_rng.uniform() < 0.6f ? m_rng.range( 0.4f, 0.7f ) : m_rng.range( 1.25f, 1.45f );
            else if ( m_rng.uniform() < 0.5f )
            {
                power *= m_rng.range( 0.5f, 0.78f );
                error += m_rng.normal() * 0.5f;
            }
            else
                error = ( m_rng.uniform() < 0.5f ? -1.0f : 1.0f ) * m_rng.range( 1.8f, 2.8f );
        }
    }
    // The favourite shot: its window is wider or narrower, the hand is the same. A clean strike counts for the next one: for a
    // putt, whose line is in the read, that and the pace.
    if ( s.m_favourite != FavouriteE::NONE ) error /= favouriteShape( s.m_favourite ).m_window;
    r.m_power = clampf( power, 0.02f, 1.0f );
    r.m_error = clampf( error, -3.0f, 3.0f );
    if ( s.m_favourite != FavouriteE::NONE ) m_charge = 0;
    else if ( favouriteClean( r, putt, m_lastDist, putt, plan.m_power ) && !( putt && m_lastLine > 0.8f ) ) m_charge = std::min( m_charge + 1, FavouriteFull );
    r.m_perfect = std::fabs( r.m_error ) < 0.25f;
    return r;
}

PilotHoleS pilotPlayHole( const Terrain &t, Autopilot &pilot, const CharacterS &golfer, unsigned seed, float windScale, int limit, int *favourites )
{
    PilotHoleS out;
    HolePlay   play;
    play.start( t, seed, windScale );
    play.setStrokeLimit( limit );
    pilot.beginHole();
    const DifficultyS diff = difficultyFor( 1 );
    while ( !play.finished() )
    {
        const ShotPlanS    plan = pilot.plan( play, golfer );
        const SwingResultS sw = pilot.swing( plan, meterWindow( plan.m_setup, golfer, play.lie(), diff ) );
        play.hit( computeLaunch( plan.m_setup, sw, golfer, play.lie() ) );
        ++out.m_shots;
        if ( favourites && plan.m_setup.m_favourite != FavouriteE::NONE ) ++*favourites;
        OutcomeE o = OutcomeE::NONE;
        for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, nullptr );
        if ( o == OutcomeE::NONE )
        {
            out.m_stuck = true;
            break;
        }
    }
    out.m_score = holeScoreOf( play );
    if ( !play.finished() )
    {
        out.m_score.m_strokes = play.pickupAt();
        out.m_score.m_pickedUp = true;
    }
    return out;
}

}   // namespace evergreen
