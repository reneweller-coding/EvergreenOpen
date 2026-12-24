/**
 * @file Favourite.cpp
 * @brief The eight favourite shots: their shapes and texts, where they fit, their ball speeds, the lead.
 * @author Rene Weller
 */
#include "Favourite.h"

#include "Ball.h"
#include "Characters.h"
#include "Clubs.h"
#include "Lang.h"
#include "Shot.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <mutex>

namespace evergreen
{

namespace
{

constexpr int Favourites = static_cast<int>( FavouriteE::COUNT );
constexpr int MaxClubs = 16;   ///< room for the clubs in the speed tables
constexpr int Samples = 26;    ///< speeds per club in a table (as in Clubs.cpp)

/// By FavouriteE.
const FavouriteShapeS Shapes[Favourites] = {
    // launch, add, spin, carry, window, error, side
    { 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f },    { 0.55f, 0.0f, 0.55f, 0.94f, 1.0f, 1.0f, 0.0f },   // STINGER
    { 1.4f, 0.0f, 1.9f, 0.97f, 1.0f, 1.0f, 0.0f },                                                      // STOPPER
    { 1.0f, 0.0f, 1.0f, 0.95f, 1.35f, 0.5f, 0.0f },                                                     // STRAIGHT
    { 1.0f, 25.0f, 0.95f, 0.66f, 1.0f, 1.0f, 0.0f },                                                    // FLOP
    { 1.0f, 0.0f, 1.0f, 1.0f, 1.35f, 0.5f, 0.0f },                                                      // CALM_PUTT
    { 1.0f, 0.0f, 1.0f, 0.93f, 1.0f, 1.0f, 0.75f },                                                     // BEND
    { 1.05f, 0.0f, 0.8f, 1.09f, 0.8f, 1.0f, 0.0f },                                                     // BIG_DRIVE
    { 1.0f, 0.0f, 1.0f, 1.0f, 1.1f, 1.0f, 0.0f }
};   // WIND_READER

/** @return how far a launch carries over a flat fairway in calm air: flatCarry(), with the favourite's own curve */
float carryOf( float speed, float launch, float backRpm, float side )
{
    const float a = launch * DegToRad;
    BallS       b;
    launchBall( b, { 0, BallRadius, 0 }, { 0.0f, speed * std::sin( a ), speed * std::cos( a ) },
                spinVector( { 0, 0, 1 }, backRpm * 2.0f * Pi / 60.0f, side ) );
    b.m_phase = BallPhaseE::FLIGHT;
    const BallWorldS w;
    while ( b.m_phase == BallPhaseE::FLIGHT && !b.m_landed && b.m_time < 20.0f ) stepBall( b, w, PhysicsStep, nullptr );
    return std::hypot( b.m_landing.x, b.m_landing.z );
}

/** @brief Carry by ball speed for one club and favourite. */
struct TableS
{
    std::once_flag             m_once;
    std::array<float, Samples> m_speed{};
    std::array<float, Samples> m_carry{};
};

/** @return a favourite's table for a club, flown when it is first asked for */
const TableS &table( FavouriteE f, int c )
{
    static std::array<std::array<TableS, MaxClubs>, Favourites> all;
    TableS &t = all[static_cast<size_t>( std::clamp( static_cast<int>( f ), 0, Favourites - 1 ) )]
                   [static_cast<size_t>( std::clamp( c, 0, MaxClubs - 1 ) )];
    std::call_once( t.m_once,
                    [&]()
                    {
                        const FavouriteShapeS &s = favouriteShape( f );
                        const ClubS           &k = club( c );
                        for ( int i = 0; i < Samples; ++i )
                        {
                            const float u = static_cast<float>( i ) / ( Samples - 1 ),
                                        v = 3.0f + 87.0f * u * ( 0.4f + 0.6f * u );
                            t.m_speed[static_cast<size_t>( i )] = v;
                            t.m_carry[static_cast<size_t>( i )] =
                                carryOf( v, k.m_launch * s.m_launch + s.m_add, k.m_spin * s.m_spin,
                                         s.m_side * favouriteCurve( c ) );
                        }
                    } );
    return t;
}

}   // namespace

const FavouriteShapeS &favouriteShape( FavouriteE f )
{
    return Shapes[std::clamp( static_cast<int>( f ), 0, Favourites - 1 )];
}

float favouriteCurve( int c )
{
    return std::max( club( c ).m_spin, 4200.0f ) * 2.0f * Pi / 60.0f;
}

const char *favouriteName( FavouriteE f )
{
    switch ( f )
    {
    case FavouriteE::STINGER: return L( "Der flache Lange", "The stinger" );
    case FavouriteE::STOPPER: return L( "Der Stopper", "The stopper" );
    case FavouriteE::STRAIGHT: return L( "Der sichere Gerade", "The safe straight one" );
    case FavouriteE::FLOP: return L( "Der Zauber-Lob", "The magic lob" );
    case FavouriteE::CALM_PUTT: return L( "Der ruhige Putt", "The calm putt" );
    case FavouriteE::BEND: return L( "Der Bogen", "The curve" );
    case FavouriteE::BIG_DRIVE: return L( "Der weite Drive", "The big drive" );
    case FavouriteE::WIND_READER: return L( "Der Windleser", "The wind reader" );
    default: return L( "keiner", "none" );
    }
}

const char *favouriteLine( FavouriteE f )
{
    switch ( f )
    {
    case FavouriteE::STINGER:
        return L( "Bleibt flach unter dem Wind und rollt lange aus.", "Stays low under the wind and runs on." );
    case FavouriteE::STOPPER:
        return L( "Kommt steil herunter, beißt auf dem Grün und rollt kaum noch.",
                  "Comes down steeply, bites on the green and hardly rolls." );
    case FavouriteE::STRAIGHT:
        return L( "Verzeiht fast alles und bleibt gerade, nur etwas kürzer.",
                  "Forgives almost everything and stays straight, just a little shorter." );
    case FavouriteE::FLOP:
        return L( "Steigt steil auf und fällt weich aufs Grün.", "Goes up steeply and drops softly on the green." );
    case FavouriteE::CALM_PUTT:
        return L( "Zeigt die ganze Linie und verzeiht eine unruhige Hand.",
                  "Shows the whole line and forgives an unsteady hand." );
    case FavouriteE::BEND:
        return L( "Fliegt um Bäume herum und kommt aufs Ziel zurück.",
                  "Flies round the trees and comes back to your aim." );
    case FavouriteE::BIG_DRIVE: return L( "Vom Abschlag ein gutes Stück weiter.", "A good bit further from the tee." );
    case FavouriteE::WIND_READER:
        return L( "Rechnet den Seitenwind ein und landet, wo du hinzielst.",
                  "Allows for the crosswind and lands where you aim." );
    default: return "";
    }
}

const char *favouriteWhere( FavouriteE f )
{
    switch ( f )
    {
    case FavouriteE::STOPPER: return L( "mit Eisen und Wedges", "with irons and wedges" );
    case FavouriteE::FLOP: return L( "höchstens 45 m vor der Fahne", "within 45 m of the pin" );
    case FavouriteE::CALM_PUTT: return L( "auf dem Grün", "on the green" );
    case FavouriteE::BEND: return L( "mit Hölzern und Eisen", "with woods and irons" );
    case FavouriteE::BIG_DRIVE: return L( "am Abschlag, mit Hölzern", "from the tee, with woods" );
    default: return L( "mit jedem vollen Schlag", "with every full shot" );
    }
}

bool favouriteFits( FavouriteE f, int c, SurfaceE lie, bool tee, float toPin )
{
    const ClubKindE k = club( c ).m_kind;
    if ( !clubAllowed( c, lie, tee ) ) return false;
    if ( f == FavouriteE::CALM_PUTT )
        return k == ClubKindE::PUTTER && ( lie == SurfaceE::PUTTING_GREEN || lie == SurfaceE::FRINGE );
    if ( k == ClubKindE::PUTTER ) return false;
    switch ( f )
    {
    case FavouriteE::STINGER:
    case FavouriteE::STRAIGHT:
    case FavouriteE::WIND_READER: return true;
    case FavouriteE::STOPPER: return k != ClubKindE::WOOD;
    case FavouriteE::FLOP: return !tee && toPin <= 45.0f && c == putterIndex() - 1;
    case FavouriteE::BEND: return c != 0 && k != ClubKindE::WEDGE;
    case FavouriteE::BIG_DRIVE: return tee && k == ClubKindE::WOOD;
    default: return false;
    }
}

int favouriteClub( FavouriteE f, int c, SurfaceE lie, bool tee, float toPin )
{
    if ( favouriteFits( f, c, lie, tee, toPin ) ) return c;
    // On the green nothing but the putter is meant, and only the calm putt leaves the others' clubs for it.
    if ( f != FavouriteE::CALM_PUTT && lie == SurfaceE::PUTTING_GREEN ) return -1;
    int best = -1;
    for ( int i = 0; i < clubCount(); ++i )
        if ( favouriteFits( f, i, lie, tee, toPin ) && ( best < 0 || std::abs( i - c ) < std::abs( best - c ) ) )
            best = i;
    return best;
}

float favouriteSpeed( FavouriteE f, int c, float share )
{
    if ( club( c ).m_kind == ClubKindE::PUTTER ) return 0.0f;
    const TableS &t = table( f, c );
    const float   want = club( c ).m_carry * std::clamp( share, 0.02f, 1.3f );
    for ( size_t i = 1; i < static_cast<size_t>( Samples ); ++i )
        if ( t.m_carry[i] >= want )
        {
            const float u = ( want - t.m_carry[i - 1] ) / std::max( t.m_carry[i] - t.m_carry[i - 1], 1e-3f );
            return t.m_speed[i - 1] + ( t.m_speed[i] - t.m_speed[i - 1] ) * std::clamp( u, 0.0f, 1.0f );
        }
    return t.m_speed[static_cast<size_t>( Samples - 1 )];
}

float favouriteLead( const BallWorldS &world, Vector3 ball, const ShotSetupS &setup, const CharacterS &golfer,
                     SurfaceE lie, float power )
{
    if ( setup.m_favourite != FavouriteE::BEND && setup.m_favourite != FavouriteE::WIND_READER ) return 0.0f;
    BallWorldS w = world;
    w.m_trees = false;
    w.m_flagstick = false;
    w.m_rng = nullptr;
    w.m_pin = { world.m_pin.x + 1e5f, world.m_pin.y, world.m_pin.z + 1e5f };
    if ( setup.m_favourite == FavouriteE::BEND ) w.m_windScale = 0.0f;
    ShotSetupS   s = setup;
    SwingResultS r;
    r.m_power = clampf( power, 0.05f, 1.0f );
    s.m_lead = 0.0f;
    const Vector3 f = { std::sin( s.m_aim ), 0.0f, std::cos( s.m_aim ) },
                  left = { f.z, 0.0f, -f.x };   // the aim turns towards the left
    for ( int k = 0; k < 4; ++k )
    {
        const BallLaunchS l = computeLaunch( s, r, golfer, lie );
        BallS             b;
        launchBall( b, ball, l.m_vel, l.m_spin );
        while ( b.m_phase == BallPhaseE::FLIGHT && !b.m_landed && b.m_time < 15.0f )
            stepBall( b, w, 1.0f / 120.0f, nullptr );
        const Vector3 d = ( b.m_landed ? b.m_landing : b.m_pos ) - ball;
        const float   along = std::max( Vector3DotProduct( d, f ), 1.0f ), off = Vector3DotProduct( d, left );
        s.m_lead = clampf( s.m_lead - std::atan2( off, along ), -0.6f, 0.6f );
        if ( std::fabs( off ) < 0.05f ) break;
    }
    return s.m_lead;
}

bool favouriteClean( const SwingResultS &r, bool putt, float toPin, bool twoClick, float mark )
{
    if ( r.m_missed || ( putt && toPin < 1.5f ) ) return false;
    return twoClick ? std::fabs( r.m_power - mark ) <= 0.04f : std::fabs( r.m_error ) <= 0.5f;
}

}   // namespace evergreen
