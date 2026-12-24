/**
 * @file Sim_Rules.cpp
 * @brief The rules suite: hot-seat turn order, the scorecard's sums and marks, the stroke limit, gimmies, mulligans,
 *        records and statistics, achievements.
 * @author Rene Weller
 */
#include "Achievements.h"
#include "Album.h"
#include "Characters.h"
#include "Clubs.h"
#include "Config.h"
#include "Records.h"
#include "Round.h"
#include "Scorecard.h"
#include "Sim.h"

#include <sstream>

namespace evergreen
{

namespace
{

/** @brief Turn order: the tee in honour order, then the farthest from the cup. */
void turnOrder( SimLog &log )
{
    RoundS r;
    r.m_players = 3;
    r.m_course = 0;
    r.m_holes = { 0, 1, 2 };
    r.begin( 1 );
    std::vector<TurnS> t( 3 );
    log.check( nextToPlay( t, r.m_honour ) == 0, "the first player has the honour on the first tee" );
    t[0].m_strokes = 1, t[0].m_distance = 120.0f;
    log.check( nextToPlay( t, r.m_honour ) == 1, "the next one tees off" );
    t[1].m_strokes = 1, t[1].m_distance = 90.0f;
    log.check( nextToPlay( t, r.m_honour ) == 2, "and the third" );
    t[2].m_strokes = 1, t[2].m_distance = 150.0f;
    log.check( nextToPlay( t, r.m_honour ) == 2, "then the farthest from the hole plays first" );
    t[2].m_distance = 20.0f;
    log.check( nextToPlay( t, r.m_honour ) == 0, "and then the next farthest" );
    t[0].m_finished = t[1].m_finished = t[2].m_finished = true;
    log.check( nextToPlay( t, r.m_honour ) == -1, "all finished: nobody is next" );

    // The honour goes to the best score of the last hole; ties keep their order.
    const int par0 = course( 0 ).m_holes[0].m_par;
    r.m_card[0].push_back( { par0 + 1 } );
    r.m_card[1].push_back( { par0 } );
    r.m_card[2].push_back( { par0 } );
    r.updateHonour();
    log.check( r.m_honour[0] == 1 && r.m_honour[1] == 2 && r.m_honour[2] == 0, "the honour goes to the best score, ties keep their order" );
    log.check( r.holesDone() == 1, "holes done counts what everybody finished" );
}

/** @brief The card's sums and marks. */
void card( SimLog &log )
{
    log.check( markFor( 3, 4 ) == MarkE::BIRDIE && markFor( 2, 4 ) == MarkE::EAGLE && markFor( 1, 3 ) == MarkE::EAGLE, "birdie and eagle get circles" );
    log.check( markFor( 5, 4 ) == MarkE::BOGEY && markFor( 6, 4 ) == MarkE::DOUBLE && markFor( 4, 4 ) == MarkE::NONE, "bogeys get squares" );
    RoundS r;
    r.m_course = 0;
    r.m_players = 2;
    for ( int i = 0; i < 9; ++i ) r.m_holes.push_back( i );
    r.begin( 0 );
    int par = 0, a = 0, b = 0;
    for ( int i = 0; i < 9; ++i )
    {
        const int p = course( 0 ).m_holes[i].m_par;
        par += p;
        HoleScoreS h;
        h.m_strokes = p + ( i % 3 == 0 ? 1 : 0 );
        a += h.m_strokes;
        r.m_card[0].push_back( h );
        h.m_strokes = p - ( i % 4 == 0 ? 1 : 0 );
        b += h.m_strokes;
        r.m_card[1].push_back( h );
    }
    const CardSumsS s0 = cardSums( r, 0, 0, 9 ), s1 = cardSums( r, 1, 0, 9 ), part = cardSums( r, 0, 0, 4 );
    log.check( s0.m_strokes == a && s1.m_strokes == b && s0.m_par == par && s0.m_complete, "the card's sums are the strokes and the par" );
    log.check( r.total( 0 ) == a && r.total( 1 ) == b && r.parSoFar( 0 ) == par, "the round's totals agree" );
    log.check( part.m_played == 4 && part.m_strokes <= a, "a part of the card sums what was played" );
    log.check( roundWinner( r ) == 1 && roundLength( r ) == "9", "the lower total wins; a front nine is \"9\"" );
    CardViewS match;
    match.m_match = "2 & 1", match.m_matchUp = 2;
    log.check( cardWinner( r, CardViewS{} ) == 1 && cardWinner( r, match ) == 0, "a match's card names who won the holes, whatever the strokes say" );
    r.m_holes.clear();
    for ( int i = 9; i < 18; ++i ) r.m_holes.push_back( i );
    log.check( roundLength( r ) == "9b", "a back nine is \"9b\"" );
    log.check( !verdictFor( -2, 9 ).empty() && !verdictFor( 9, 9 ).empty(), "every result has a friendly verdict" );
}

/** @brief The stroke limit, the gimme, the mulligan. */
void holeRules( SimLog &log )
{
    Terrain t;
    t.build( course( 0 ).m_holes[0] );
    HolePlay play;
    play.start( t, 7u );
    const int par = t.hole().m_par;
    log.check( play.pickupAt() == 3 * par, "a hole is picked up at three times par" );
    play.setStrokeLimit( 5 );
    log.check( play.pickupAt() == 5, "the limit can be set" );

    // A mulligan restores the ball and the count.
    play.start( t, 7u );
    const Vector3    start = play.ballPos();
    const CharacterS g = averageCharacter();
    ShotSetupS       setup;
    setup.m_club = 0;
    SwingResultS sw;
    sw.m_power = 1.0f;
    play.hit( computeLaunch( setup, sw, g, play.lie() ) );
    OutcomeE o = OutcomeE::NONE;
    for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i ) o = play.update( 1.0f / 60.0f, nullptr );
    log.check( play.strokes() >= 1 && Vector3Distance( play.ballPos(), start ) > 10.0f, "a shot flies" );
    log.check( play.canTakeBack(), "the last shot can be taken back" );
    play.takeBack();
    log.check( play.strokes() == 0 && Vector3Distance( play.ballPos(), start ) < 0.01f && !play.canTakeBack(),
               "a mulligan puts the ball and the count back, and only once" );

    // Gimmies: only on the green, only close.
    const Vector3 pin = t.pin();
    play.start( t, 7u );
    log.check( !play.gimmeAvailable( 0.5f ), "no gimme from the tee" );
    play.placeBall( { pin.x + 0.4f, pin.z } );
    log.check( play.lie() == SurfaceE::PUTTING_GREEN && play.gimmeAvailable( 0.5f ), "a putt inside half a metre is a gimme" );
    play.placeBall( { pin.x + 0.8f, pin.z } );
    log.check( !play.gimmeAvailable( 0.5f ), "a putt of 0.8 m is not" );
    play.placeBall( { pin.x + 0.3f, pin.z } );
    play.giveGimmie();
    const HoleScoreS h = holeScoreOf( play );
    log.check( play.finished() && play.holed() && play.strokes() == 1 && h.m_gimmie && h.m_holedPutt == 0.0f, "a gimme counts one stroke and holes out" );
}

/** @brief Records, statistics, achievements. */
void records( SimLog &log )
{
    SettingsS s;
    achievementsBind( &s );
    const CourseSpecS &c = course( 0 );
    HoleScoreS         h;
    h.m_strokes = 3;
    h.m_putts = 1;
    h.m_fairwayHole = true;
    h.m_fairway = true;
    h.m_gir = true;
    h.m_drive = 255.0f;
    h.m_holedPutt = 11.2f;
    const unsigned f1 = recordHole( s, c, 0, h );
    log.check( bestOf( s, "hole:" + c.m_id + ":1" ) == 3, "the best on a hole is kept" );
    log.check( bestOf( s, "drive:" + c.m_id ) == 2550 && bestOf( s, "putt:" + c.m_id ) == 112, "the longest drive and putt are kept (decimetres)" );
    log.check( achievementDone( "long_drive" ) && achievementDone( "long_putt" ) && achievementDone( "first_birdie" ) == ( 3 < c.m_holes[0].m_par ),
               "long drive and long putt unlock their achievements" );
    h.m_strokes = 2;
    h.m_drive = 200.0f;
    h.m_holedPutt = 0.0f;
    const unsigned f2 = recordHole( s, c, 0, h );
    log.check( ( f2 & REC_HOLE ) && bestOf( s, "hole:" + c.m_id + ":1" ) == 2 && bestOf( s, "drive:" + c.m_id ) == 2550, "a better score is a record, a shorter drive is not" );
    (void)f1;
    h.m_strokes = 1;
    const unsigned f3 = recordHole( s, c, 0, h );
    log.check( ( f3 & REC_ACE ) && bestOf( s, "ace:" + c.m_id ) == 1 && achievementDone( "hole_in_one" ), "a hole in one is counted" );

    RoundS r;
    r.m_course = 0;
    r.m_players = 1;
    for ( int i = 0; i < 3; ++i ) r.m_holes.push_back( i );
    r.begin( 0 );
    for ( int i = 0; i < 3; ++i ) r.m_card[0].push_back( { c.m_holes[i].m_par - 1 } );
    recordRound( s, r, 0 );
    const int best = bestOf( s, roundKey( c.m_id, "3" ) );
    log.check( best == r.total( 0 ) && achievementDone( "first_round" ) && achievementDone( "under_par" ), "a finished round is recorded" );
    const StatsViewS v = statsView( s );
    log.check( v.m_rounds == 1 && v.m_holes == 3 && v.m_fairwayPct > 99.0f && v.m_puttsPerRound > 17.0f, "the statistics derive from the counters" );

    // Settings and records survive the file.
    s.m_players = 3;
    s.m_playerChar[2] = 1;
    s.m_teeMood = 2;
    s.m_practice = true;
    s.m_tutorialSeen = true;
    s.m_assists.m_gimmies = true;
    s.m_assists.m_strokeLimit = false;
    s.m_assists.m_mulligans = 4;
    s.m_discovered.insert( "course:" + c.m_id );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( back.m_players == 3 && back.m_playerChar[2] == 1 && back.m_teeMood == 2 && back.m_practice && back.m_tutorialSeen, "the setup survives a round trip" );
    log.check( back.m_assists.m_gimmies && !back.m_assists.m_strokeLimit && back.m_assists.m_mulligans == 4, "the rules survive a round trip" );
    log.check( back.m_achieved == s.m_achieved && back.m_discovered == s.m_discovered && back.m_best == s.m_best, "achievements, album and records survive a round trip" );
    log.check( achievementCount() >= 20, "there are about twenty achievements" );
    log.check( !achievementUnlock( "first_round" ) && !achievementUnlock( "no_such_thing" ), "an unlock happens once, unknown ids do nothing" );
    log.check( toastsPending() > 0, "an unlock announces itself" );
    achievementsBind( nullptr );
}

void rulesSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    turnOrder( log );
    card( log );
    holeRules( log );
    records( log );
}

const SimSuiteRegistrarS g_rules( "rules", &rulesSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
