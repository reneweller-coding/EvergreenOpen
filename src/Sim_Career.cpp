/**
 * @file Sim_Career.cpp
 * @brief The career suite: the rules of the competitive modes. The leaderboard's order and shared places, the field's
 *        choice and its simulation (deterministic, the same on the worker thread), match play's scoring ("2 up",
 *        dormie, "3 & 2", concessions), the tour's points and unlocks and the "everything unlocked" option, the
 *        drills' scoring and the daily challenge's seed.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Career.h"
#include "Course.h"
#include "Lang.h"
#include "MatchPlay.h"
#include "Rivals.h"
#include "Sim.h"
#include "Tournament.h"
#include "Training.h"

#include <set>
#include <sstream>

namespace evergreen
{

namespace
{

/** @brief The rivals' registry. */
void rivals( SimLog &log )
{
    log.check( rivalCount() >= 16, "there are sixteen rivals (%d)", rivalCount() );
    std::set<std::string> ids, names;
    int                   perLevel[4] = {}, perStyle[4] = {}, looks = 0;
    for ( int i = 0; i < rivalCount(); ++i )
    {
        const RivalS &r = rival( i );
        ids.insert( r.m_id );
        names.insert( r.m_nameDe );
        ++perLevel[static_cast<int>( r.m_level )];
        ++perStyle[static_cast<int>( r.m_style )];
        looks += characterIndexOf( r.m_look ) >= 0;
        log.check( !r.m_lineDe.empty() && !r.m_lineEn.empty() && !r.m_nameEn.empty(), "%s has a name and a line in both languages", r.m_id.c_str() );
    }
    log.check( static_cast<int>( ids.size() ) == rivalCount() && static_cast<int>( names.size() ) == rivalCount(), "ids and names are unique" );
    log.check( perLevel[0] >= 3 && perLevel[1] >= 3 && perLevel[2] >= 3 && perLevel[3] >= 3, "every level has rivals (%d %d %d %d)", perLevel[0],
               perLevel[1], perLevel[2], perLevel[3] );
    log.check( perStyle[0] >= 2 && perStyle[1] >= 2 && perStyle[2] >= 2 && perStyle[3] >= 2, "every style has rivals" );
    log.check( looks == rivalCount(), "every rival wears one of the characters' looks (%d)", looks );
    const CharacterS c = rivalCharacter( rivalIndex( "bo" ) );
    log.check( c.m_power > character( characterIndexOf( "ole" ) ).m_power && c.m_shirt.b == rival( rivalIndex( "bo" ) ).m_shirt.b,
               "a long hitter hits further than the look's own and wears their colours" );
    log.check( rivalSkill( rivalIndex( "marlene" ) ) > rivalSkill( rivalIndex( "henrike" ) ) &&
                   rivalSkill( rivalIndex( "henrike" ) ) > rivalSkill( rivalIndex( "paula" ) ),
               "pros are stronger than club players, club players than beginners" );
}

/** @brief The leaderboard. */
void board( SimLog &log )
{
    TournamentS t;
    t.m_course = 0;
    t.m_holes = { 0, 1, 2 };
    t.m_field = { rivalIndex( "paula" ), rivalIndex( "bo" ), rivalIndex( "greta" ) };
    const int p0 = t.parAt( 0 ), p1 = t.parAt( 1 ), p2 = t.parAt( 2 );
    t.m_player = { p0 - 1, p1, p2 };                   // -1
    t.m_fieldStrokes = { { p0 + 1, p1 + 1, p2 },       // +2
                         { p0, p1 - 1, p2 },           // -1
                         { p0 - 1, p1 - 1, p2 - 1 } }; // -3
    std::vector<LeaderRowS> b = leaderboard( t, 3 );
    log.check( b.size() == 4 && b[0].m_name == rivalName( t.m_field[2] ) && b[0].m_toPar == -3 && b[0].m_pos == 1 && !b[0].m_tied, "the best score leads" );
    log.check( b[1].m_who == -1 && b[1].m_pos == 2 && b[1].m_tied && b[2].m_pos == 2 && b[2].m_tied, "equal scores share the place, the player first" );
    log.check( placeText( b[1] ) == "T2" && placeText( b[0] ) == "1" && b[3].m_pos == 4 && placeText( b[3] ) == "4", "places read 1, T2, T2, 4" );
    log.check( toParText( 0 ) == "E" && toParText( -2 ) == "-2" && toParText( 3 ) == "+3", "scores read E, -2, +3" );
    // After one hole: everybody's first hole only; a rival not yet out shows thru 0.
    t.m_fieldStrokes[1].clear();
    b = leaderboard( t, 1 );
    int thruZero = 0;
    for ( const LeaderRowS &r : b ) thruZero += r.m_thru == 0;
    log.check( b[0].m_toPar == -1 && thruZero == 1, "the board counts the holes played (thru)" );
    log.check( !podiumLines( leaderboard( t, 3 ) ).empty(), "the prize-giving has its lines" );

    // The field.
    for ( int d = 0; d < 3; ++d )
    {
        const std::vector<int> f = pickField( d, 11, 5 );
        std::set<int>          u( f.begin(), f.end() );
        int                    main = 0;
        for ( int r : f ) main += static_cast<int>( rival( r ).m_level ) == d || static_cast<int>( rival( r ).m_level ) == d + 1;
        log.check( f.size() == 11 && u.size() == 11 && main >= 8, "field %d: eleven different rivals, mostly of its levels (%d)", d, main );
        log.check( f == pickField( d, 11, 5 ), "field %d: the same seed picks the same field", d );
    }
    const std::vector<int> locked = pickField( 2, 11, 5, 1 );
    int                    over = 0;
    for ( int r : locked ) over += static_cast<int>( rival( r ).m_level ) > 1;
    log.check( over == 0 && locked.size() == 8, "a locked tier keeps its rivals out of the field" );
}

/** @brief The field's rounds. */
void fieldSim( SimLog &log )
{
    TournamentS t;
    t.m_course = 0;
    t.m_holes = { 1, 2 };
    t.m_seed = 99;
    t.m_field = { rivalIndex( "paula" ), rivalIndex( "marlene" ), rivalIndex( "kalle" ) };
    TournamentS a = t, b = t;
    FieldSim::runAll( a );
    FieldSim::runAll( b );
    log.check( a.m_fieldStrokes == b.m_fieldStrokes && a.m_fieldStrokes.size() == 3 && a.m_fieldStrokes[0].size() == 2, "the field's rounds are the same for the same seed" );
    FieldSim sim;
    sim.start( t );
    sim.waitFor( t.holesTotal() );
    TournamentS c = t;
    sim.copyInto( c );
    sim.stop();
    log.check( c.m_fieldStrokes == a.m_fieldStrokes, "the worker thread plays exactly the same rounds" );
    bool sane = true;
    for ( size_t i = 0; i < a.m_fieldStrokes.size(); ++i )
        for ( size_t k = 0; k < a.m_fieldStrokes[i].size(); ++k ) sane = sane && a.m_fieldStrokes[i][k] >= 1 && a.m_fieldStrokes[i][k] <= 3 * t.parAt( static_cast<int>( k ) );
    log.check( sane, "every rival's score is a real score" );
}

/** @brief Match play. */
void match( SimLog &log )
{
    const LangE lang = language();
    setLanguage( LangE::DE );
    log.check( matchHoleResult( 3, 4 ) == 1 && matchHoleResult( 5, 4 ) == -1 && matchHoleResult( 4, 4 ) == 0, "the lower score wins the hole" );
    MatchS m;
    m.m_total = 18;
    log.check( matchStatusText( m, "Du", "Greta" ) == "Gleichstand", "all square at the start" );
    for ( int i = 0; i < 14; ++i ) matchAddHole( m, i < 3 ? 3 : 4, 4 );   // three holes won, then halves
    log.check( m.m_up == 3 && m.m_played == 14 && !matchDecided( m ) && !matchDormie( m ), "3 up with 4 to play is not decided" );
    log.check( matchStatusText( m, "Du", "Greta" ) == "Du 3 auf", "\"Du 3 auf\" (%s)", matchStatusText( m, "Du", "Greta" ).c_str() );
    matchAddHole( m, 4, 4 );
    log.check( matchDormie( m ) && matchStatusText( m, "Du", "Greta" ) == "Du 3 auf · dormie", "3 up with 3 to play is dormie" );
    matchAddHole( m, 4, 4 );
    log.check( matchDecided( m ) && matchResultText( m ) == "3 & 2", "won 3 & 2 (%s)", matchResultText( m ).c_str() );
    matchAddHole( m, 3, 4 );
    log.check( m.m_played == 16, "a decided match takes no more holes" );
    MatchS n;
    n.m_total = 9;
    for ( int i = 0; i < 9; ++i ) matchAddHole( n, 4, i == 8 ? 3 : i == 2 ? 5 : 4 );
    log.check( matchDecided( n ) && n.m_up == 0 && matchResultText( n ) == "geteilt", "level after the last hole: halved" );
    MatchS o;
    o.m_total = 9;
    for ( int i = 0; i < 9; ++i ) matchAddHole( o, 4, i == 8 ? 5 : 4 );
    log.check( matchResultText( o ) == "1 auf", "won on the last hole: \"1 auf\"" );
    setLanguage( LangE::EN );
    log.check( matchResultText( o ) == "1 up" && matchStatusText( m, "You", "Greta" ).find( "up" ) != std::string::npos, "and in English: \"1 up\"" );
    MatchS q;
    q.m_total = 18;
    matchAddHole( q, 5, 4 );
    matchAddHole( q, 5, 4 );
    log.check( matchStatusText( q, "You", "Greta" ) == "Greta 2 up", "the rival can lead too (%s)", matchStatusText( q, "You", "Greta" ).c_str() );
    setLanguage( lang );
    log.check( matchConcedes( 0.6f, 0, 5, 3, false ), "a short putt is conceded" );
    log.check( !matchConcedes( 1.6f, 0, 4, 3, false ), "a longer one is not while the hole is open" );
    log.check( matchConcedes( 1.6f, 1, 4, 3, true ), "but kindly when it can at best halve the hole" );
}

/** @brief The tour: points, the season, unlocks. */
void career( SimLog &log )
{
    SettingsS s;
    achievementsBind( &s );
    log.check( tourEventCount() >= 6, "a season has its events (%d)", tourEventCount() );
    std::set<std::string> courses;
    bool                  hasMatch = false, has9 = false, final2 = false;
    for ( int i = 0; i < tourEventCount(); ++i )
    {
        courses.insert( tourEvent( i ).m_course );
        hasMatch = hasMatch || tourEvent( i ).m_match;
        has9 = has9 || tourEvent( i ).m_holes == 9;
        final2 = tourEvent( i ).m_points > 1.5f;
    }
    bool every = true;   // every registered course has an event (an event's course may still be on its way: courseByID falls back)
    for ( int c = 0; c < courseCount(); ++c ) every = every && courses.count( course( c ).m_id ) == 1;
    log.check( every && hasMatch && has9 && final2, "every course, a 9-hole opener, a match cup and a final worth double" );
    log.check( tourPoints( 1, 1, 1.0f ) == 25 && tourPoints( 2, 2, 1.0f ) == 17 && tourPoints( 3, 1, 2.0f ) == 30 && tourPoints( 20, 1, 1.0f ) == 0,
               "points by place: 25, a shared second 17 each, the final doubles" );
    log.check( matchPoints( 1, 1.0f ) > matchPoints( 0, 1.0f ) && matchPoints( 0, 1.0f ) > matchPoints( -1, 1.0f ), "a won match gives more than a halved one" );
    // Free play starts with everything open; "unlock by playing" locks courses 3-6 and characters 5-8 behind the tour.
    log.check( unlockAll( s ) && courseUnlocked( s, 5 ) && characterUnlocked( s, 7 ), "everything open by default" );
    setUnlockAll( s, false );
    log.check( courseUnlocked( s, 0 ) && courseUnlocked( s, 1 ) && !courseUnlocked( s, 2 ) && !courseUnlocked( s, 5 ), "the first two courses are open, the rest locked" );
    log.check( characterUnlocked( s, 3 ) && !characterUnlocked( s, 4 ) && tierUnlocked( s ) == 1, "four characters and two rival levels are open" );
    setUnlockAll( s, true );
    log.check( courseUnlocked( s, 5 ) && characterUnlocked( s, 7 ) && tierUnlocked( s ) == 3, "\"everything unlocked\" opens everything" );
    setUnlockAll( s, false );
    // Playing the season.
    log.check( careerNext( s ) == 0, "the season starts with the first event" );
    std::vector<UnlockS> u = careerFinishEvent( s, 0, { { "you", 25 }, { "paula", 18 }, { "fiete", 18 } } );
    log.check( careerNext( s ) == 1 && characterUnlocked( s, 4 ) && !u.empty(), "the opener done: the next event, a fifth character (%d unlocks)", static_cast<int>( u.size() ) );
    u = careerFinishEvent( s, 1, { { "you", 6 }, { "paula", 25 } } );
    log.check( courseUnlocked( s, 2 ) && tierUnlocked( s ) == 2 && u.size() == 2, "then the third course and the good players" );
    const std::vector<StandingS> t = careerStandings( s );
    log.check( t[0].m_who == "paula" && t[0].m_points == 43 && t[1].m_who == "you" && t[1].m_points == 31, "the table adds up the points (%s %d)", t[0].m_who.c_str(),
               t[0].m_points );
    int zero = 0;
    for ( const StandingS &r : t ) zero += r.m_points == 0;
    log.check( static_cast<int>( t.size() ) == rivalCount() + 1 && t.back().m_pos == static_cast<int>( t.size() ) - zero + 1, "everybody is in it, the pointless share the last place" );
    log.check( careerFinishEvent( s, 1, {} ).empty(), "an unlock is announced once" );
    for ( int e = 2; e < tourEventCount(); ++e ) careerFinishEvent( s, e, { { "you", 25 } } );
    log.check( careerNext( s ) == tourEventCount() && careerSeasons( s ) == 1 && achievementDone( "tour_champion" ), "the season is over, the champion is crowned" );
    bool all = true;
    for ( int c = 0; c < courseCount(); ++c ) all = all && courseUnlocked( s, c );
    log.check( all && characterUnlocked( s, 7 ) && tierUnlocked( s ) == 3, "a whole season unlocks everything (%d courses)", courseCount() );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( careerNext( back ) == careerNext( s ) && careerStandings( back )[0].m_points == careerStandings( s )[0].m_points && courseUnlocked( back, 5 ),
               "the tour survives the settings file" );
    careerNewSeason( s );
    log.check( careerNext( s ) == 0 && careerStandings( s )[0].m_points == 0 && courseUnlocked( s, 5 ), "a new season: points back to zero, the unlocks stay" );
    setMenuChoice( s, "tourney:course", 3 );
    log.check( menuChoice( s, "tourney:course", 0 ) == 3 && menuChoice( s, "nothing", 7 ) == 7, "menu choices are kept" );
    achievementsBind( nullptr );
}

/** @brief The drills and the daily challenge. */
void drills( SimLog &log )
{
    // The daily challenge: the date alone decides.
    int      c1, h1, c2, h2;
    unsigned w1, w2;
    Vector2  p1, p2;
    dailyChallenge( 20261211, c1, h1, w1, p1 );
    dailyChallenge( 20261211, c2, h2, w2, p2 );
    log.check( c1 == c2 && h1 == h2 && w1 == w2 && p1.x == p2.x && p1.y == p2.y, "the same date gives the same hole, wind and pin" );
    std::set<long long> seen;
    for ( int d = 1; d <= 10; ++d )
    {
        int      c, h;
        unsigned w;
        Vector2  p;
        dailyChallenge( 20261200 + d, c, h, w, p );
        seen.insert( c * 100000LL + h * 1000LL + ( w % 1000 ) );
        HoleSpecS spec = course( c ).m_holes[h];
        spec.m_green.m_pin = p;
        Terrain t;
        t.build( spec );
        log.check( t.surfaceAt( p.x, p.y ) == SurfaceE::PUTTING_GREEN, "day %d: the pin is on the green", d );
    }
    log.check( seen.size() >= 9, "different days give different challenges (%d of 10)", static_cast<int>( seen.size() ) );
    const int today = todayDate();
    log.check( today > 20200101 && today < 21000101, "today is a date (%d)", today );

    // The range: a ball on the 150 m target scores ten.
    DrillSessionS s = drillSetup( DrillE::RANGE, 0, 3, today );
    Terrain       t;
    t.build( course( 0 ).m_holes[s.m_holes[0]] );
    HolePlay play;
    play.start( t, 1 );
    drillPlaceBall( s, play, 1, 1.0f );
    const Vector2 f = { std::sin( s.m_aimYaw ), std::cos( s.m_aimYaw ) };
    const Vector3 tee = play.ballPos();
    play.placeBall( Vector2{ tee.x, tee.z } + f * 150.0f );
    DrillShotS r = drillScoreShot( s, play, OutcomeE::REST );
    log.check( r.m_points == 10 && std::fabs( r.m_dist - 150.0f ) < 0.5f && std::fabs( r.m_rel.x ) < 0.2f, "a ball on the target scores ten (%d, %.1f m)", r.m_points,
               r.m_dist );
    drillPlaceBall( s, play, 1, 1.0f );
    play.placeBall( Vector2{ tee.x, tee.z } + f * 125.0f );
    r = drillScoreShot( s, play, OutcomeE::REST );
    log.check( r.m_points == 0 && s.m_score == 10 && s.m_shots.size() == 2, "between the targets: nothing" );
    // Putting: every ball on the green, a streak.
    DrillSessionS pt = drillSetup( DrillE::PUTTING, 0, 9, today );
    Terrain       g;
    g.build( course( 0 ).m_holes[pt.m_holes[0]] );
    HolePlay gp;
    gp.start( g, 1 );
    bool on = true;
    for ( int i = 0; i < pt.m_balls; ++i )
    {
        drillPlaceBall( pt, gp, 1, 1.0f );
        on = on && gp.lie() == SurfaceE::PUTTING_GREEN && gp.distanceToPin() >= 1.0f && gp.distanceToPin() <= 12.5f;
        drillScoreShot( pt, gp, i < 3 || i == 5 ? OutcomeE::HOLED : OutcomeE::REST );
    }
    log.check( on, "every putt starts on the green, 1-12 m from the cup" );
    log.check( pt.over() && pt.m_score == 4 && pt.m_bestStreak == 3 && pt.m_streak == 0, "holed 4, the best streak 3" );
    // Approach: 60-150 m out, on the short grass.
    DrillSessionS ap = drillSetup( DrillE::APPROACH, 1, 4, today );
    Terrain       at;
    at.build( course( 1 ).m_holes[ap.m_holes[0]] );
    HolePlay apl;
    apl.start( at, 1 );
    bool fair = true;
    for ( int i = 0; i < 5; ++i )
    {
        drillPlaceBall( ap, apl, 1, 1.0f );
        fair = fair && apl.distanceToPin() >= 55.0f && apl.distanceToPin() <= 160.0f;
        drillScoreShot( ap, apl, OutcomeE::REST );
    }
    log.check( fair, "approach balls lie 60-150 m from the pin" );
    // Records: higher is better, the nearest is lower.
    SettingsS st;
    achievementsBind( &st );
    drillRecord( st, pt );
    log.check( st.m_best["train:putting"] == 4 && st.m_best["train:streak"] == 3, "the putting record and streak are kept" );
    DrillSessionS worse = pt;
    worse.m_score = 2;
    worse.m_bestStreak = 1;
    log.check( !drillRecord( st, worse ) && st.m_best["train:putting"] == 4, "a weaker session is no record" );
    DrillSessionS ne = drillSetup( DrillE::NEAREST, 0, 4, today );
    log.check( ne.m_balls >= 3 && ne.m_holes.size() == static_cast<size_t>( ne.m_balls ), "nearest to the pin: one ball per par 3 (%d)", ne.m_balls );
    DrillShotS a, b;
    a.m_dist = 4.2f, b.m_dist = 2.0f;
    ne.m_shots = { a, b };
    drillRecord( st, ne );
    const std::string key = "ntp:" + course( 0 ).m_id;
    ne.m_shots = { a };
    log.check( !drillRecord( st, ne ) && st.m_best[key] == 200, "nearest to the pin keeps the nearest ball (%d cm)", st.m_best[key] );
    log.check( achievementDone( "practice" ), "a finished session is an achievement" );
    achievementsBind( nullptr );
}

void careerSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    rivals( log );
    board( log );
    match( log );
    career( log );
    drills( log );
    fieldSim( log );
}

const SimSuiteRegistrarS g_career( "career", &careerSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
