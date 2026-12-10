/**
 * @file Clubs.cpp
 * @brief The club table and its calibration.
 * @author Rene Weller
 */
#include "Clubs.h"

#include "Ball.h"
#include "Lang.h"

#include <algorithm>
#include <array>
#include <mutex>
#include <vector>

namespace evergreen
{

namespace
{

/// The set. The carries are arcade golf's: long, but still a golfer's (an average character drives 230 m).
const ClubS Clubs[] = {
    { "1W", "Driver", "Driver", ClubKindE::WOOD, 230, 11.5f, 2700, 1.12f, 56 },
    { "3W", "3er-Holz", "3 wood", ClubKindE::WOOD, 210, 12.5f, 3400, 1.06f, 57 },
    { "5W", "5er-Holz", "5 wood", ClubKindE::WOOD, 195, 13.5f, 4000, 1.03f, 58 },
    { "4", "4er-Eisen", "4 iron", ClubKindE::IRON, 182, 14.5f, 4500, 0.98f, 60 },
    { "5", "5er-Eisen", "5 iron", ClubKindE::IRON, 172, 15.5f, 5000, 0.97f, 61 },
    { "6", "6er-Eisen", "6 iron", ClubKindE::IRON, 161, 17.0f, 5700, 0.955f, 61.5f },
    { "7", "7er-Eisen", "7 iron", ClubKindE::IRON, 150, 18.5f, 6400, 0.94f, 62 },
    { "8", "8er-Eisen", "8 iron", ClubKindE::IRON, 138, 20.5f, 7200, 0.93f, 62.5f },
    { "9", "9er-Eisen", "9 iron", ClubKindE::IRON, 126, 22.5f, 8000, 0.915f, 63 },
    { "PW", "Pitching Wedge", "Pitching wedge", ClubKindE::WEDGE, 112, 25.0f, 8800, 0.905f, 63.5f },
    { "GW", "Gap Wedge", "Gap wedge", ClubKindE::WEDGE, 97, 28.0f, 9400, 0.9f, 64 },
    { "SW", "Sand Wedge", "Sand wedge", ClubKindE::WEDGE, 82, 31.0f, 9800, 0.895f, 64 },
    { "LW", "Lob Wedge", "Lob wedge", ClubKindE::WEDGE, 64, 35.0f, 10200, 0.89f, 64 },
    { "P", "Putter", "Putter", ClubKindE::PUTTER, 0, 0.0f, 0, 0.86f, 71 } };

constexpr int Count = static_cast<int>( sizeof( Clubs ) / sizeof( Clubs[0] ) );
constexpr int Samples = 26;   ///< speeds per club in the calibration

/** @brief Carry by speed for each club: speeds from 10 % to 130 % of a guess, their carries. */
struct TableS
{
    std::array<float, Samples> m_speed{};
    std::array<float, Samples> m_carry{};
};

/** @return the calibration (flown once, on first use) */
const std::vector<TableS> &tables()
{
    static std::vector<TableS> t;
    static std::once_flag      once;
    std::call_once( once,
                    []()
                    {
                        t.resize( Count );
                        for ( int c = 0; c < Count; ++c )
                        {
                            if ( Clubs[c].m_kind == ClubKindE::PUTTER ) continue;
                            for ( int s = 0; s < Samples; ++s )
                            {
                                const float f = static_cast<float>( s ) / ( Samples - 1 );
                                const float v = 3.0f + ( 90.0f - 3.0f ) * f * ( 0.4f + 0.6f * f );
                                t[c].m_speed[s] = v;
                                t[c].m_carry[s] = flatCarry( v, Clubs[c].m_launch, Clubs[c].m_spin );
                            }
                        }
                    } );
    return t;
}

}   // namespace

int clubCount()
{
    return Count;
}

const ClubS &club( int i )
{
    return Clubs[std::clamp( i, 0, Count - 1 )];
}

int putterIndex()
{
    return Count - 1;
}

const char *clubName( int i )
{
    const ClubS &c = club( i );
    return L( c.m_nameDe, c.m_nameEn );
}

float launchSpeed( int i, float share )
{
    const ClubS &c = club( i );
    if ( c.m_kind == ClubKindE::PUTTER ) return 0.0f;
    const TableS &t = tables()[std::clamp( i, 0, Count - 1 )];
    const float   want = c.m_carry * std::clamp( share, 0.02f, 1.3f );
    for ( int s = 1; s < Samples; ++s )
        if ( t.m_carry[s] >= want )
        {
            const float f = ( want - t.m_carry[s - 1] ) / std::max( t.m_carry[s] - t.m_carry[s - 1], 1e-3f );
            return t.m_speed[s - 1] + ( t.m_speed[s] - t.m_speed[s - 1] ) * std::clamp( f, 0.0f, 1.0f );
        }
    return t.m_speed[Samples - 1];
}

bool clubAllowed( int i, SurfaceE lie, bool tee )
{
    const ClubS &c = club( i );
    if ( lie == SurfaceE::PUTTING_GREEN ) return c.m_kind == ClubKindE::PUTTER;
    if ( i == 0 ) return tee;   // the driver only from the tee
    switch ( lie )
    {
    case SurfaceE::BUNKER: return c.m_kind == ClubKindE::IRON || c.m_kind == ClubKindE::WEDGE;
    case SurfaceE::FOREST:
    case SurfaceE::ROUGH: return c.m_kind != ClubKindE::PUTTER && i >= 2;
    case SurfaceE::FRINGE: return true;
    default: return c.m_kind != ClubKindE::PUTTER || lie == SurfaceE::FRINGE;
    }
}

}   // namespace evergreen
