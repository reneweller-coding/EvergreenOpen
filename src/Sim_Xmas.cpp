/**
 * @file Sim_Xmas.cpp
 * @brief The Christmas suite (Xmas.h, docs/PLAN_0.6.md A): the date's window, who decides (setting, switch, never the
 *        date in sims and demos), the season rule, the present that stays after Christmas; and on every hole of every
 *        course that nothing Christmassy stands in play, in the line to the flag or near the pin.
 * @author Rene Weller
 */
#include "BallLook.h"
#include "Career.h"
#include "Config.h"
#include "Course.h"
#include "Night.h"
#include "Season.h"
#include "Sim.h"
#include "Terrain.h"
#include "Xmas.h"
#include "XmasDecor.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

/** @return a point's distance from the segment a-b */
float offLine( Vector2 p, Vector2 a, Vector2 b )
{
    const Vector2 d = b - a;
    const float   k = std::clamp( Vector2DotProduct( p - a, d ) / std::max( Vector2DotProduct( d, d ), 1e-6f ), 0.0f, 1.0f );
    return Vector2Distance( p, a + d * k );
}

/** @brief When it is Christmas. */
void whenSuite( SimLog &log )
{
    int days = 0;
    for ( int m = 1; m <= 12; ++m )
        for ( int d = 1; d <= 31; ++d ) days += xmasDate( m, d ) ? 1 : 0;
    log.check( days == 18 && xmasDate( 12, 20 ) && xmasDate( 12, 31 ) && xmasDate( 1, 1 ) && xmasDate( 1, 6 ) && !xmasDate( 12, 19 ) && !xmasDate( 1, 7 ),
               "Christmas time runs from 20 December to 6 January (%d days)", days );
    const int automatic = static_cast<int>( XmasWishE::AUTO ), on = static_cast<int>( XmasWishE::ON ), off = static_cast<int>( XmasWishE::OFF );
    log.check( xmasDecide( automatic, -1, false, 12, 24 ) && !xmasDecide( automatic, -1, false, 7, 24 ), "automatic: by the date" );
    log.check( xmasDecide( on, -1, false, 7, 24 ) && !xmasDecide( off, -1, false, 12, 24 ), "on and off: whatever the date" );
    log.check( !xmasDecide( automatic, -1, true, 12, 24 ) && !xmasDecide( on, -1, true, 12, 24 ), "sims, demos and hidden runs never look at the date or the setting" );
    log.check( xmasDecide( off, 1, true, 7, 24 ) && !xmasDecide( on, 0, false, 12, 24 ), "the switch --xmas beats everything" );
}

/** @brief The season, the locks. */
void rulesSuite( SimLog &log )
{
    const SeasonE before = activeSeason();
    const int     winter = static_cast<int>( SeasonE::WINTER ), summer = static_cast<int>( SeasonE::SUMMER );
    setXmasActive( false );
    log.check( xmasSeasonWish( -1 ) == -1 && xmasSeasonWish( summer ) == summer, "outside Christmas time the season is the player's wish" );
    setXmasActive( true );
    log.check( xmasSeasonWish( -1 ) == winter && xmasSeasonWish( summer ) == summer, "at Christmas it is winter, unless another season is wished for" );
    setActiveSeason( SeasonE::SUMMER );
    const bool summerCourse = xmasCourse();
    setActiveSeason( SeasonE::WINTER );
    log.check( !summerCourse && xmasCourse() && xmasActive(), "the courses are decorated in winter only, the clubhouse always" );

    SettingsS s;
    setUnlockAll( s, false );
    const int cane = static_cast<int>( BallLookE::CANDY_CANE ), stars = static_cast<int>( BallTrailE::XMAS_STARS ), bauble = static_cast<int>( BallLookE::BAUBLE );
    log.check( ballLookOpen( cane, s ) && ballTrailOpen( stars, s ) && !ballLookOpen( bauble, s ), "at Christmas the candy cane and the stars lie in the bag, the bauble is for the full page" );
    setXmasActive( false );
    log.check( !ballLookOpen( cane, s ) && !ballTrailOpen( stars, s ), "without a Christmas seen they stay wrapped" );
    s.m_stats["xmas:gift"] = 1.0f;
    log.check( ballLookOpen( cane, s ) && ballTrailOpen( stars, s ), "once unwrapped they stay after Christmas" );
    setActiveSeason( before );
}

/** @brief The decoration on every hole. */
void placesSuite( SimLog &log )
{
    int holes = 0, inPlay = 0, inLine = 0, nearPin = 0, afloat = 0, snowmen = 0, lines = 0, lit = 0, bridges = 0, more = 0, unstable = 0, badTrees = 0, inLantern = 0;
    for ( int ci = 0; ci < courseCount(); ++ci )
        for ( const HoleSpecS &h : course( ci ).m_holes )
        {
            Terrain t;
            t.build( h );
            ++holes;
            const Vector2   tee = { t.tee().x, t.tee().z }, pin = { t.pin().x, t.pin().z };
            const XmasPlanS full = xmasPlan( t, 2 ), again = xmasPlan( t, 2 ), low = xmasPlan( t, 0 );
            bool            man = false, pole = false;
            const std::vector<Vector3> lanterns = nightLanternSpots( t );
            for ( const XmasPlaceS &p : full.m_things )
            {
                const Vector2  at = { p.m_at.x, p.m_at.z };
                const SurfaceE s = t.surfaceAt( at.x, at.y );
                const bool     rough = s == SurfaceE::ROUGH || s == SurfaceE::SEMIROUGH || s == SurfaceE::FOREST;
                if ( ( !rough || t.fairwayEdgeAt( at.x, at.y ) < 0.8f ) && inPlay++ < 5 ) log.info( "  %s: thing %d on surface %d", h.m_nameEn.c_str(), static_cast<int>( p.m_what ), static_cast<int>( s ) );
                if ( offLine( at, tee, pin ) < 3.0f && inLine++ < 5 ) log.info( "  %s: thing %d %.1f m from the line to the flag", h.m_nameEn.c_str(), static_cast<int>( p.m_what ), offLine( at, tee, pin ) );
                for ( const Vector3 &l : lanterns ) inLantern += Vector2Distance( at, { l.x, l.z } ) < 0.75f ? 1 : 0;
                nearPin += Vector2Distance( at, pin ) < 25.0f ? 1 : 0;
                afloat += std::fabs( p.m_at.y - t.heightAt( at.x, at.y ) ) > 0.02f ? 1 : 0;
                man = man || p.m_what == XmasThingE::SNOWMAN;
                pole = pole || p.m_what == XmasThingE::POLE;
            }
            for ( const std::vector<int> *trees : { &full.m_firs, &full.m_trunks } )
                for ( int i : *trees ) badTrees += i < 0 || i >= static_cast<int>( t.trees().size() ) ? 1 : 0;
            if ( !man ) log.info( "  %s: no snowman", h.m_nameEn.c_str() );
            snowmen += man ? 1 : 0;
            lines += pole ? 1 : 0;
            lit += full.m_firs.empty() && full.m_trunks.empty() ? 0 : 1;
            bridges += static_cast<int>( full.m_bridges.size() );
            const size_t a = full.m_things.size() + full.m_firs.size() + full.m_trunks.size(), b = low.m_things.size() + low.m_firs.size() + low.m_trunks.size();
            more += b > a ? 1 : 0;
            unstable += again.m_things.size() != full.m_things.size() || again.m_firs != full.m_firs || again.m_trunks != full.m_trunks ? 1 : 0;
        }
    log.info( "%d holes: %d with a snowman, %d with pennants, %d with lit trees, %d bridges with lights", holes, snowmen, lines, lit, bridges );
    log.check( inPlay == 0, "nothing stands on a tee, fairway, green, in sand, water or out of bounds (%d)", inPlay );
    log.check( inLine == 0 && nearPin == 0, "nothing stands in the line to the flag (%d) or near the pin (%d)", inLine, nearPin );
    log.check( afloat == 0 && badTrees == 0, "everything stands on the ground, the lit trees are the hole's own" );
    log.check( inLantern == 0, "nothing stands in a lantern of the evening and the night (%d)", inLantern );
    log.check( snowmen == holes, "a snowman greets at every tee (%d of %d)", snowmen, holes );
    log.check( lit * 10 >= holes * 8, "nearly every hole has trees with lights (%d of %d)", lit, holes );
    log.check( more == 0 && unstable == 0, "low graphics never get more, and a hole is decorated the same every time" );
}

void xmasSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    const bool before = xmasActive();
    whenSuite( log );
    rulesSuite( log );
    placesSuite( log );
    setXmasActive( before );
}

const SimSuiteRegistrarS g_suite( "xmas", &xmasSuite );

}   // namespace

}   // namespace evergreen
