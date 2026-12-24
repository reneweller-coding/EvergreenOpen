/**
 * @file Sim_Team.cpp
 * @brief The team suite (TeamPlay.h, docs/PLAN_0.7.md A): who plays with whom, the turn order of alternate shot and best
 *        ball for one team and for two, penalties, take-backs, the stroke limit and holing out with a shared ball, the
 *        choice of the best ball, the honour, the team cards and the team's own records; and whole rounds played by the
 *        computer that keep to all of it.
 * @author Rene Weller
 */
#include "Autopilot.h"
#include "Characters.h"
#include "Clubs.h"
#include "Config.h"
#include "CritterAlbum.h"
#include "Course.h"
#include "GameTeam.h"
#include "GolferPoses.h"
#include "Records.h"
#include "Scorecard.h"
#include "Sim.h"
#include "Stickers.h"
#include "TeamPlay.h"
#include "Terrain.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <sstream>

namespace evergreen
{

namespace
{

/** @brief A hole with everybody's ball on the tee, and shots that end where the check wants them. */
struct TableS
{
    const Terrain &m_terrain;      ///< the hole
    HolePlay       m_plays[4];     ///< every player's ball
    TeamRoundS     m_team;         ///< the teams
    int            m_player = 0;   ///< whose turn it is
    TeamStepS      m_step;         ///< the last step

    /** @brief Tees the balls up. */
    TableS( const Terrain &t, TeamModeE mode, int players, bool split, int hole = 0 ) : m_terrain( t )
    {
        for ( HolePlay &p : m_plays ) p.start( t, 5u, 0.0f );
        teamMake( m_team, mode, players, split );
        m_player = teamHoleStart( m_team, hole );
    }

    /**
     * @brief A shot that ends a distance short of the pin on the line to the tee.
     * @param[in] toPin  metres to the pin
     * @param[in] off    metres beside the line
     */
    void shot( float toPin, float off = 0.0f )
    {
        HolePlay &p = m_plays[m_player];
        p.hit( { { 0.0f, 0.4f, 0.3f }, {} } );
        while ( p.moving() ) p.update( 1.0f / 60.0f, nullptr );
        const Vector3 pin = m_terrain.pin(), tee = m_terrain.tee();
        const Vector2 back = Vector2Normalize( { tee.x - pin.x, tee.z - pin.z } );
        p.placeBall( Vector2{ pin.x, pin.z } + back * toPin + Vector2{ -back.y, back.x } * off );
        done();
    }

    /** @brief A shot far out of bounds: a penalty stroke, the ball back where it was. */
    void lost()
    {
        HolePlay     &p = m_plays[m_player];
        const Vector3 pin = m_terrain.pin(), tee = m_terrain.tee();
        const Vector2 f = Vector2Normalize( { pin.x - tee.x, pin.z - tee.z } );
        p.hit( { { f.y * 70.0f, 40.0f, -f.x * 70.0f }, {} } );
        for ( int i = 0; i < 60 * 60 && p.moving(); ++i ) p.update( 1.0f / 60.0f, nullptr );
        done();
    }

    /** @brief The ball goes in. */
    void hole()
    {
        m_plays[m_player].giveGimmie();
        done();
    }

    /** @brief The rules have their say. */
    void done()
    {
        m_step = teamShotDone( m_team, m_plays, m_player );
        if ( m_step.m_next == TeamNextE::PLAY ) m_player = m_step.m_player;
    }

    /**
     * @brief The team takes a ball.
     * @param[in] player  whose
     */
    void take( int player )
    {
        m_step = teamChoose( m_team, m_plays, player );
        if ( m_step.m_next == TeamNextE::PLAY ) m_player = m_step.m_player;
    }
};

/** @brief Who plays with whom. */
void teamsSuite( SimLog &log )
{
    TeamRoundS t;
    teamMake( t, TeamModeE::ALTERNATE, 1, false );
    log.check( !t.active(), "one alone makes no team" );
    teamMake( t, TeamModeE::EACH, 4, true );
    log.check( !t.active(), "everybody for themselves makes no team" );
    teamMake( t, TeamModeE::BEST_BALL, 3, true );
    log.check( t.active() && t.m_teams == 1 && t.m_members[0].size() == 3, "three play as one team" );
    teamMake( t, TeamModeE::BEST_BALL, 4, false );
    log.check( t.m_teams == 1 && t.m_members[0].size() == 4, "four can be one team" );
    teamMake( t, TeamModeE::ALTERNATE, 4, true );
    log.check( t.m_teams == 2 && t.m_members[0] == std::vector<int>( { 0, 1 } ) &&
                   t.m_members[1] == std::vector<int>( { 2, 3 } ),
               "or two teams: 1+2 against 3+4" );
}

/**
 * @brief Alternate shot.
 * @param[in,out] log  the log
 * @param[in]     t    a par 4 or 5
 */
void alternateSuite( SimLog &log, const Terrain &t )
{
    {
        TableS a( t, TeamModeE::ALTERNATE, 2, false );
        log.check( a.m_player == 0, "the first player tees off on the first hole" );
        a.shot( 150.0f );
        log.check( a.m_player == 1 && a.m_plays[1].strokes() == 1 &&
                       std::fabs( a.m_plays[1].distanceToPin() - 150.0f ) < 0.1f,
                   "the partner plays the same ball on" );
        a.shot( 20.0f );
        log.check( a.m_player == 0 && a.m_plays[0].strokes() == 2, "then the first again" );
        a.lost();
        log.check( a.m_player == 1 && a.m_plays[0].strokes() == 4 && a.m_plays[1].strokes() == 4 &&
                       std::fabs( a.m_plays[1].distanceToPin() - 20.0f ) < 0.1f,
                   "a penalty counts for the team and changes no order: the partner plays from the drop (%d strokes)",
                   a.m_plays[1].strokes() );
        a.shot( 2.0f );
        log.check( a.m_player == 0, "and so on" );
        a.hole();
        log.check( a.m_step.m_next == TeamNextE::HOLE_DONE && a.m_plays[0].holed() && a.m_plays[1].holed() &&
                       a.m_plays[1].strokes() == 6,
                   "holed for both" );
        TableS b( t, TeamModeE::ALTERNATE, 2, false, 1 );
        log.check( b.m_player == 1, "the partner tees off on the second hole, whoever holed out" );
        TableS c( t, TeamModeE::ALTERNATE, 3, false, 2 );
        log.check( c.m_player == 2, "three partners take turns at the tee" );
        c.shot( 100.0f );
        c.shot( 50.0f );
        log.check( c.m_player == 1, "... and through the hole" );
    }
    {
        // Taking a shot back: the one who struck it strikes again.
        TableS a( t, TeamModeE::ALTERNATE, 2, false );
        a.shot( 150.0f );
        a.shot( 60.0f );
        log.check( a.m_player == 0 && a.m_plays[0].canTakeBack(),
                   "the partner's shot can be taken back before the next one" );
        a.m_player = teamTakeBackShared( a.m_team, a.m_plays, a.m_player );
        log.check( a.m_player == 1 && a.m_plays[1].strokes() == 1 && a.m_plays[0].strokes() == 1 &&
                       std::fabs( a.m_plays[1].distanceToPin() - 150.0f ) < 0.1f,
                   "it is theirs again, from where it was" );
        log.check( !a.m_plays[0].canTakeBack() && !a.m_plays[1].canTakeBack(), "only once" );
        a.shot( 40.0f );
        log.check( a.m_player == 0 && a.m_plays[0].strokes() == 2, "and the order goes on" );
    }
    {
        // The stroke limit.
        TableS a( t, TeamModeE::ALTERNATE, 2, false );
        int    n = 0;
        while ( a.m_step.m_next == TeamNextE::PLAY && n < 40 ) a.lost(), ++n;
        const int limit = 3 * t.hole().m_par;
        log.check( a.m_step.m_next == TeamNextE::HOLE_DONE && a.m_plays[0].finished() && !a.m_plays[1].holed() &&
                       a.m_plays[1].strokes() == limit,
                   "at triple par the team picks its ball up (%d strokes, %d shots)", a.m_plays[1].strokes(), n );
    }
    {
        // Two teams: the honour, then the ball farther from the cup.
        TableS a( t, TeamModeE::ALTERNATE, 4, true );
        a.shot( 120.0f );
        log.check( a.m_player == 2, "the other team tees off before anybody plays on" );
        a.shot( 140.0f );
        log.check( a.m_player == 3, "then the team farther from the cup, its partner" );
        a.shot( 10.0f );
        log.check( a.m_player == 1 && a.m_plays[1].strokes() == 1 && a.m_plays[0].strokes() == 1 &&
                       a.m_plays[2].strokes() == 2,
                   "each team counts its own ball" );
        a.shot( 15.0f );
        a.hole();
        log.check( a.m_player == 2 && a.m_plays[1].holed() && !a.m_plays[2].finished(),
                   "one team is in, the other plays on" );
        a.shot( 1.0f );
        log.check( a.m_player == 3, "... in turn" );
        a.hole();
        log.check( a.m_step.m_next == TeamNextE::HOLE_DONE, "until both are in" );
        RoundS r;
        r.m_players = 4;
        r.m_holes = { 0, 1 };
        r.begin( 0 );
        for ( int p = 0; p < 4; ++p ) r.m_card[p].push_back( holeScoreOf( a.m_plays[p] ) );
        log.check( r.total( 0 ) == 3 && r.total( 1 ) == 3 && r.total( 2 ) == 4 && r.total( 3 ) == 4,
                   "every card says the team's score" );
        teamHoleDone( a.m_team, r );
        log.check( a.m_team.m_honour[0] == 0, "the better team keeps the honour" );
        r.m_card[2].back().m_strokes = r.m_card[3].back().m_strokes = 2;
        teamHoleDone( a.m_team, r );
        log.check( a.m_team.m_honour[0] == 1, "or the other one gets it" );
        log.check( teamHoleStart( a.m_team, 1 ) == 3, "and its second player tees off on the second hole" );
        const RoundS card = teamCards( a.m_team, r );
        log.check( card.m_players == 2 && card.total( 0 ) == 3 && card.total( 1 ) == 2 && roundWinner( card ) == 1,
                   "the team card has a row per team" );
    }
}

/**
 * @brief Best ball.
 * @param[in,out] log  the log
 * @param[in]     t    a par 4 or 5
 */
void bestBallSuite( SimLog &log, const Terrain &t )
{
    {
        TableS a( t, TeamModeE::BEST_BALL, 2, false );
        a.shot( 170.0f );
        log.check( a.m_step.m_next == TeamNextE::PLAY && a.m_player == 1 && a.m_plays[1].strokes() == 0,
                   "the partner strikes from the tee too" );
        a.shot( 140.0f );
        log.check( a.m_step.m_next == TeamNextE::CHOOSE && a.m_team.m_choosing == 0, "then the team chooses" );
        const std::vector<int> c = teamCandidates( a.m_team, 0, a.m_plays );
        log.check( c.size() == 2 && c.front() == 1, "the nearer ball is proposed" );
        a.take( 0 );
        log.check( a.m_step.m_next == TeamNextE::PLAY && a.m_player == 0 &&
                       std::fabs( a.m_plays[1].distanceToPin() - 170.0f ) < 0.1f && a.m_plays[1].strokes() == 1,
                   "whichever they take, both play on from there" );
        log.check( !a.m_plays[0].canTakeBack() && a.m_team.m_takenHole[0] == 1 && a.m_team.m_takenHole[1] == 0,
                   "the choice settles the shot, and it is counted whose ball it was" );
        a.shot( 8.0f );
        a.lost();
        log.check( a.m_step.m_next == TeamNextE::CHOOSE && teamCandidates( a.m_team, 0, a.m_plays ).front() == 0,
                   "a lost ball is never the proposal" );
        a.take( 0 );
        log.check( a.m_plays[1].strokes() == 2 && a.m_plays[1].penalties() == 0 && a.m_team.m_rescue,
                   "and its penalty is forgotten with it: a partner's ball has saved a stroke" );
        a.hole();
        log.check( a.m_step.m_next == TeamNextE::HOLE_DONE && a.m_plays[1].holed() && a.m_plays[1].strokes() == 3,
                   "a holed ball counts at once, nobody has to choose" );
        RoundS r;
        r.m_players = 2;
        r.m_holes = { 0 };
        r.begin( 0 );
        for ( int p = 0; p < 2; ++p ) r.m_card[p].push_back( { 3 } );
        const int hole = a.m_team.m_takenHole[0] + a.m_team.m_takenHole[1];
        teamHoleDone( a.m_team, r );
        log.check( hole == 3 && a.m_team.m_taken[0] + a.m_team.m_taken[1] == hole && a.m_team.m_takenHole[0] + a.m_team.m_takenHole[1] == 0,
                   "every stroke was somebody's ball, counted once (%d of 3)", hole );
    }
    {
        // A take-back while choosing.
        TableS a( t, TeamModeE::BEST_BALL, 2, false );
        a.shot( 170.0f );
        a.shot( 200.0f );
        log.check( a.m_plays[1].canTakeBack() && a.m_plays[0].canTakeBack(),
                   "a ball can be taken back while the team chooses" );
        teamTakeBackBall( a.m_team, a.m_plays, 0 );
        a.m_player = a.m_team.turnOf( 0 );
        log.check( a.m_player == 0 && a.m_plays[0].strokes() == 0 && a.m_plays[1].strokes() == 1,
                   "its player strikes again" );
        a.shot( 120.0f );
        log.check( a.m_step.m_next == TeamNextE::CHOOSE && teamCandidates( a.m_team, 0, a.m_plays ).front() == 0,
                   "and the team chooses again" );
    }
    {
        // Twins, the limit.
        TableS a( t, TeamModeE::BEST_BALL, 3, false );
        a.lost();
        a.lost();
        a.lost();
        log.check( a.m_step.m_next == TeamNextE::PLAY && a.m_plays[0].strokes() == 2 && a.m_player == 0,
                   "three balls on the same spot are no choice" );
        int n = 0;
        while ( a.m_step.m_next == TeamNextE::PLAY && n < 90 ) a.lost(), ++n;
        log.check( a.m_step.m_next == TeamNextE::HOLE_DONE && !a.m_plays[0].holed() &&
                       a.m_plays[2].strokes() == 3 * t.hole().m_par,
                   "at triple par the team picks up (%d)", a.m_plays[2].strokes() );
    }
    {
        // Two teams: a team strikes and chooses before the other one plays.
        TableS a( t, TeamModeE::BEST_BALL, 4, true, 1 );
        log.check( a.m_player == 1, "on the second hole each team's second player begins" );
        a.shot( 150.0f );
        log.check( a.m_player == 0, "the partner follows at once" );
        a.shot( 130.0f );
        log.check( a.m_step.m_next == TeamNextE::CHOOSE && a.m_team.m_choosing == 0, "the first team chooses" );
        a.take( 0 );
        log.check( a.m_player == 3, "then the other team tees off" );
        a.shot( 160.0f );
        a.shot( 110.0f );
        a.take( 2 );
        log.check( a.m_player == 1 && std::fabs( a.m_plays[1].distanceToPin() - 130.0f ) < 0.1f &&
                       std::fabs( a.m_plays[3].distanceToPin() - 110.0f ) < 0.1f,
                   "the team farther away goes on, each from its own ball" );
    }
}

/** @brief The team's records, the settings, the partner. */
void recordsSuite( SimLog &log )
{
    SettingsS s;
    s.m_teamMode = 2;
    s.m_teamSplit = true;
    s.m_teamPartner = 4;
    RoundS r;
    r.m_players = 2;
    r.m_holes = { 0, 1, 2 };
    r.begin( 0 );
    for ( int p = 0; p < 2; ++p )
        for ( int i = 0; i < 3; ++i ) r.m_card[p].push_back( { 4 } );
    TeamRoundS t;
    teamMake( t, TeamModeE::ALTERNATE, 2, false );
    const std::string key = teamKey( TeamModeE::ALTERNATE, 2, course( 0 ).m_id, "3" );
    log.check( !teamRecord( s, t, r, 0 ) && bestOf( s, key ) == 12, "the first team round is kept, it beats nothing" );
    r.m_card[0].back().m_strokes = 5;
    log.check( !teamRecord( s, t, r, 0 ) && bestOf( s, key ) == 12, "a worse one is not" );
    r.m_card[0].back().m_strokes = 2;
    log.check( teamRecord( s, t, r, 0 ) && bestOf( s, key ) == 10, "a better one beats it" );
    log.check( bestOf( s, roundKey( course( 0 ).m_id, "3" ) ) == 0 && s.m_best.size() == 1 && s.m_stats.empty(),
               "nobody's own records or statistics change" );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    log.check( back.m_teamMode == 2 && back.m_teamSplit && back.m_teamPartner == 4 && bestOf( back, key ) == 10,
               "the team's settings and records survive the file" );
    SettingsS fresh;
    log.check( !teamWished( fresh ) && teamSizeWished( fresh ) == 0, "at first everybody plays for themselves" );
    s.m_players = 1;
    log.check( teamSizeWished( s ) == 2, "alone: a team of two with the partner" );
    s.m_players = 4;
    log.check( teamSizeWished( s ) == 2, "four in two teams" );

    // The round that runs.
    s.m_players = 1;
    RoundS alone;
    alone.m_players = 1;
    alone.m_holes = { 0, 1, 2 };
    alone.begin( 2 );
    teamRoundStart( alone, s, true, false, 3u );
    log.check( teamRound().active() && alone.m_players == 2 && alone.m_computer[1] && !alone.m_computer[0] &&
                   alone.m_character[1] == 4 && alone.m_mulligans[1] == 2,
               "somebody alone gets the computer partner" );
    log.check( teamPilot( alone, 1 ) && !teamPilot( alone, 0 ), "who has a mind of their own" );
    for ( int d = 0; d < 3; ++d )
        log.check( teamPartnerSkill( d ) < difficultyFor( d ).m_rivalSkill &&
                       ( d == 0 || teamPartnerSkill( d ) > teamPartnerSkill( d - 1 ) ),
                   "difficulty %d: the partner (%.2f) is no better than the rivals (%.2f)", d, teamPartnerSkill( d ),
                   difficultyFor( d ).m_rivalSkill );
    RoundS event;
    event.m_players = 1;
    event.begin( 0 );
    teamRoundStart( event, s, false, false, 3u );
    log.check( !teamRound().active() && event.m_players == 1 && !teamPilot( event, 1 ),
               "an event or the tutorial is no team round" );
    s.m_teamMode = 0;
    teamRoundStart( event, s, true, false, 3u );
    log.check( !teamRound().active() && event.m_players == 1, "a round for oneself stays what it was" );
    teamRoundEnd();
}

/**
 * @brief The high five's plan for figures of every height and both hands: the palms meet within both arms' reach, beside
 *        the heads and not in them; and the sticker page with its reward.
 * @param[in,out] log  the log
 */
void fiveSuite( SimLog &log )
{
    // The eight golfers' arms as measured in the game (EVERGREEN_TEAM_FIVE=1 prints them), and two extremes.
    struct FigureS
    {
        float m_y, m_z, m_reach, m_hand, m_top, m_front;
    };
    const FigureS Figures[] = { { 0.95f, 0.09f, 0.35f, 1.10f, 1.39f, 0.34f }, { 0.85f, 0.06f, 0.32f, 0.92f, 1.28f, 0.29f }, { 0.84f, 0.07f, 0.32f, 1.00f, 1.25f, 0.31f },
                                { 0.73f, 0.06f, 0.27f, 0.90f, 1.14f, 0.28f }, { 0.80f, 0.07f, 0.31f, 1.00f, 1.23f, 0.28f }, { 0.89f, 0.06f, 0.33f, 1.00f, 1.32f, 0.32f },
                                { 0.92f, 0.10f, 0.35f, 1.15f, 1.34f, 0.31f }, { 0.91f, 0.07f, 0.34f, 1.00f, 1.34f, 0.31f }, { 0.66f, 0.06f, 0.25f, 0.85f, 1.02f, 0.26f },
                                { 1.04f, 0.08f, 0.39f, 1.15f, 1.50f, 0.36f } };
    const auto arm = []( const FigureS &f )
    {
        Golfer::ArmS a;
        a.m_shoulder = { -0.10f, f.m_y, f.m_z };
        a.m_reach = f.m_reach, a.m_hand = f.m_hand, a.m_top = f.m_top, a.m_front = f.m_front;
        return a;
    };
    int   plans = 0, none = 0, odd = 0, far = 0, low = 0, close = 0;
    float least = 9.0f;
    for ( const FigureS &fa : Figures )
        for ( const FigureS &fb : Figures )
            for ( int hands = 0; hands < 4; ++hands )
                for ( float up : { -0.1f, 0.0f, 0.1f } )
                {
                    const bool         la = ( hands & 1 ) != 0, lb = ( hands & 2 ) != 0;
                    const Golfer::ArmS a = arm( fa ), b = arm( fb );
                    const FivePlanS    p = teamFivePlan( a, la, b, lb, up );
                    ++plans;
                    if ( p.m_height <= 0.0f )
                    {
                        ++( &fa - Figures < 8 && &fb - Figures < 8 ? none : odd );
                        continue;
                    }
                    // Each wrist, in its own figure's (mirrored) space.
                    const auto stretch = []( const Golfer::ArmS &m, float forward, float beside, float height )
                    {
                        const Vector3 w = { beside, height - pose::PalmAlong * m.m_hand, forward - pose::PalmOut * m.m_hand };
                        return Vector3Distance( w, m.m_shoulder ) / m.m_reach;
                    };
                    const float sa = stretch( a, p.m_apart * p.m_share, ( la ? -1.0f : 1.0f ) * p.m_beside, p.m_height );
                    const float sb = stretch( b, p.m_apart * ( 1.0f - p.m_share ), ( lb ? -1.0f : 1.0f ) * ( p.m_aside - p.m_beside ), p.m_height - up );
                    if ( std::max( sa, sb ) > 0.97f ) ++far;
                    if ( p.m_height < std::min( a.m_shoulder.y, b.m_shoulder.y + up ) ) ++low;
                    const float gap = std::hypot( p.m_apart, p.m_aside );
                    least = std::min( least, gap );
                    if ( gap < 0.5f ) ++close;
                }
    log.info( "high five: %d pairs, %d without a place, the closest stand %.2f m apart", plans, none, least );
    log.check( none == 0, "every pair of the eight finds a place for the hands (%d do not)", none );
    log.check( odd <= 6, "the smallest with the tallest figure only on level ground (%d pairs do without)", odd );
    log.check( far == 0, "... within both arms' reach (%d are not)", far );
    log.check( low == 0, "... over the lower one's shoulders (%d are not)", low );
    log.check( close == 0, "... and nobody stands inside the other (%d do)", close );

    int page = -1;
    for ( int i = 0; i < stickerPageCount(); ++i )
        if ( stickerPage( i ).m_id == "page:team" ) page = i;
    log.check( page >= 0 && stickerPage( std::max( 0, page ) ).m_stickers.size() == 6, "the page \"Gemeinsam\" has six stickers" );
    log.check( REWARD_TEAM_PENNANT == 14 && page >= 0 && stickerPage( std::max( 0, page ) ).m_reward == REWARD_TEAM_PENNANT, "its reward is the pennant" );
}

/**
 * @brief Whole holes played by the computer: every rule holds after every shot.
 * @param[in,out] log   the log
 * @param[in]     seed  the errors
 */
void roundsSuite( SimLog &log, unsigned seed )
{
    struct CaseS
    {
        TeamModeE m_mode;
        int       m_players;
        bool      m_split;
    };
    const CaseS       Cases[] = { { TeamModeE::EACH, 1, false },      { TeamModeE::ALTERNATE, 2, false },
                                  { TeamModeE::BEST_BALL, 2, false }, { TeamModeE::BEST_BALL, 4, false },
                                  { TeamModeE::ALTERNATE, 4, true },  { TeamModeE::BEST_BALL, 4, true } };
    const int         holes = 6;
    int               total[6] = {};
    const DifficultyS diff = difficultyFor( 1 );
    std::vector<std::unique_ptr<Terrain>> terrains;
    for ( int h = 0; h < holes; ++h )
    {
        terrains.push_back( std::make_unique<Terrain>() );
        terrains.back()->build( course( 0 ).m_holes[h] );
    }
    for ( int k = 0; k < 6; ++k )
    {
        const CaseS &c = Cases[k];
        Autopilot    pilot( teamPartnerSkill( 1 ), seed + 11u );
        TeamRoundS   team;
        teamMake( team, c.m_mode, c.m_players, c.m_split );
        RoundS r;
        r.m_players = c.m_players;
        for ( int h = 0; h < holes; ++h ) r.m_holes.push_back( h );
        r.begin( 0 );
        int  shots = 0, wrong = 0, choices = 0, stuck = 0, last[2] = { -1, -1 };
        bool twice = false;
        for ( int h = 0; h < holes; ++h )
        {
            HolePlay plays[4];
            for ( HolePlay &p : plays ) p.start( *terrains[h], seed * 31u + static_cast<unsigned>( h ), diff.m_wind );
            pilot.beginHole();
            int  player = team.active() ? teamHoleStart( team, h ) : 0;
            bool over = false;
            last[0] = last[1] = -1;
            for ( int n = 0; n < 200 && !over; ++n )
            {
                HolePlay          &p = plays[player];
                const CharacterS  &g = character( player );
                const ShotPlanS    plan = pilot.plan( p, g );
                const SwingResultS sw = pilot.swing( plan, meterWindow( plan.m_setup, g, p.lie(), diff ) );
                p.hit( computeLaunch( plan.m_setup, sw, g, p.lie() ) );
                ++shots;
                OutcomeE o = OutcomeE::NONE;
                for ( int i = 0; i < 60 * 70 && o == OutcomeE::NONE; ++i ) o = p.update( 1.0f / 60.0f, nullptr );
                if ( o == OutcomeE::NONE ) ++stuck;
                if ( !team.active() )
                {
                    over = p.finished();
                    continue;
                }
                const int tm = team.m_teamOf[player];
                twice = twice || ( team.shared() && last[tm] == player );
                last[tm] = player;
                TeamStepS step = teamShotDone( team, plays, player );
                if ( step.m_next == TeamNextE::CHOOSE )
                {
                    ++choices;
                    step = teamChoose( team, plays, teamCandidates( team, team.m_choosing, plays ).front() );
                }
                // The team's balls lie together whenever nobody is in the middle of a best-ball turn.
                for ( int q = 0; q < team.m_players; ++q )
                {
                    const HolePlay &a = plays[q], &b = plays[team.mates( q ).front()];
                    if ( team.m_shots[team.m_teamOf[q]] == 0 &&
                         ( a.strokes() != b.strokes() || a.finished() != b.finished() ||
                           Vector3Distance( a.ballPos(), b.ballPos() ) > 0.001f ) )
                        ++wrong;
                }
                over = step.m_next == TeamNextE::HOLE_DONE;
                player = step.m_player;
            }
            for ( int p = 0; p < c.m_players; ++p )
            {
                r.m_card[p].push_back( holeScoreOf( plays[p] ) );
                if ( !plays[p].finished() ) ++wrong;
            }
            if ( team.active() ) teamHoleDone( team, r );
        }
        total[k] = r.total( 0 );
        log.check( wrong == 0 && stuck == 0 && !twice,
                   "%s, %d players%s: %d holes in %d strokes (%d shots struck, %d choices), every rule held",
                   teamModeName( c.m_mode ), c.m_players, c.m_split ? " in two teams" : "", holes, r.total( 0 ), shots,
                   choices );
        if ( c.m_split )
            log.check( r.total( 0 ) == r.total( 1 ) && r.total( 2 ) == r.total( 3 ), "... the second team in %d",
                       r.total( 2 ) );
    }
    log.check( total[2] <= total[0] && total[3] <= total[2],
               "more balls to choose from do not hurt: alone %d, two %d, four %d", total[0], total[2], total[3] );
}

/** @brief The suite. */
void teamSuite( SimLog &log, unsigned seed )
{
    int h = 0;
    while ( course( 0 ).m_holes[h].m_par != 4 ) ++h;
    Terrain t;
    t.build( course( 0 ).m_holes[h] );
    teamsSuite( log );
    alternateSuite( log, t );
    bestBallSuite( log, t );
    recordsSuite( log );
    fiveSuite( log );
    roundsSuite( log, seed );
}

const SimSuiteRegistrarS g_suite( "team", &teamSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
