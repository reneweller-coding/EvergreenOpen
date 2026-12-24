/**
 * @file Sim_Cup.cpp
 * @brief The cup suite: the weekly cup's weeks (Monday to Sunday, over the turn of a year, over the changes of the
 *        clocks), catching up a day without faking the streak, results from before the cup, the three metals, what a
 *        later week leaves alone.
 * @author Rene Weller
 */
#include "Clubhouse.h"
#include "Course.h"
#include "Daily.h"
#include "Events.h"
#include "Lang.h"
#include "Sim.h"
#include "WeekCup.h"

#include <set>
#include <sstream>

namespace evergreen
{

namespace
{

/** @brief The week a day belongs to. */
void weeks( SimLog &log )
{
    log.check( cupMonday( 20261224 ) == 20261221 && cupMonday( 20261221 ) == 20261221 &&
                   cupMonday( 20261227 ) == 20261221 && cupMonday( 20261228 ) == 20261228,
               "a week runs from Monday to Sunday" );
    log.check( cupMonday( 20270101 ) == 20261228 && cupMonday( 20270103 ) == 20261228 &&
                   cupMonday( 20270104 ) == 20270104,
               "the week over the turn of the year stays one week" );
    log.check( cupMonday( 20280229 ) == 20280228 && cupMonday( 20280301 ) == 20280228, "and the one with a leap day" );
    // Twenty years: every Monday begins seven days that all belong to it.
    int wrong = 0;
    for ( int d = 20090; d < 20090 + 7 * 1043; ++d )
    {
        const int date = dateOfDays( d ), monday = cupMonday( date ), off = d - daysOfDate( monday );
        wrong += off < 0 || off > 6 || cupMonday( monday ) != monday || ( off == 0 ) != ( ( d + 3 ) % 7 == 0 );
    }
    log.check( wrong == 0, "every day of twenty years is in the right week (%d wrong)", wrong );
    // The clocks change in the nights to 29 March and 25 October 2026 (Sundays): the weeks around have seven days each.
    for ( int sunday : { 20260329, 20261025 } )
    {
        SettingsS      s;
        const CupWeekS w = cupWeek( s, sunday, sunday );
        std::set<int>  days;
        for ( const CupDayS &d : w.m_days ) days.insert( d.m_date );
        log.check( w.m_days[6].m_date == sunday && days.size() == 7 &&
                       cupMonday( dateOfDays( daysOfDate( sunday ) + 1 ) ) == dateOfDays( daysOfDate( sunday ) + 1 ),
                   "%d, the clocks change: the week ends that Sunday, the next begins on Monday", sunday );
    }
    // Which day can be played.
    log.check( cupPlayDay( 20261221, 20261224 ) == 20261221 && cupPlayDay( 20261224, 20261224 ) == 20261224,
               "an earlier day of the week can be caught up" );
    log.check( cupPlayDay( 20261225, 20261224 ) == 20261224 && cupPlayDay( 20261220, 20261224 ) == 20261224 &&
                   cupPlayDay( 0, 20261224 ) == 20261224 && cupPlayDay( -5, 20261224 ) == 20261224 &&
                   cupPlayDay( 20261299, 20261224 ) == 20261224 && cupPlayDay( 20261231, 20270102 ) == 20261231,
               "a day to come, last week's and no day at all are not" );
    // The same par without building the hole as with it.
    int off = 0;
    for ( int d = 0; d < 5; ++d )
    {
        const int date = dateOfDays( daysOfDate( 20261228 ) + d );
        off += dailyPar( date ) != dailyHole( dailyOf( date ) ).m_par;
    }
    log.check( off == 0, "the par of a day is its hole's" );
    const LangE    was = language();
    SettingsS      s;
    const CupWeekS a = cupWeek( s, 20261224, 20261224 ), b = cupWeek( s, 20270101, 20270101 );
    setLanguage( LangE::DE );
    log.check( cupWeekText( a ) == "21.–27.12." && cupWeekText( b ) == "28.12.–3.1.", "\"%s\", \"%s\"",
               cupWeekText( a ).c_str(), cupWeekText( b ).c_str() );
    setLanguage( LangE::EN );
    log.check( cupWeekText( a ) == "21–27 Dec" && cupWeekText( b ) == "28 Dec – 3 Jan", "\"%s\", \"%s\"",
               cupWeekText( a ).c_str(), cupWeekText( b ).c_str() );
    setLanguage( was );
}

/** @brief Playing on the day and catching up. */
void catchingUp( SimLog &log )
{
    SettingsS s;
    // Results from before there was a cup: only the days' own keys.
    dailyRecord( s, 20261221, dailyPar( 20261221 ) + 1 );
    dailyRecord( s, 20261222, dailyPar( 20261222 ) );
    CupWeekS w = cupWeek( s, 20261224, 20261224 );
    log.check( w.m_played == 2 && w.m_toPar == 1 && w.m_medal == MedalE::NONE && !w.m_days[0].m_late,
               "days played before the cup came count (%d, %+d)", w.m_played, w.m_toPar );
    log.check( w.m_days[3].m_open && w.m_days[2].m_open && !w.m_days[4].m_open,
               "today and the days before it are open, tomorrow is not" );
    // Wednesday was left out and is caught up on Thursday.
    const DailyStreakS before = dailyStreak( s, 20261224 );
    CupTryS            t = cupRecord( s, 20261223, 20261224, 5 );
    log.check( t.m_kept && !t.m_onDay && !t.m_better && cupBest( s, 20261223 ) == 5 && dailyBest( s, 20261223 ) == 0,
               "Wednesday caught up on Thursday counts for the cup, not as that day's best" );
    const DailyStreakS after = dailyStreak( s, 20261224 );
    log.check( before.m_current == 0 && after.m_current == 0 && after.m_days == before.m_days &&
                   after.m_longest == before.m_longest,
               "the streak does not know of it (%d days in a row, %d played)", after.m_current, after.m_days );
    t = cupRecord( s, 20261223, 20261224, 6 );
    log.check( !t.m_kept && cupBest( s, 20261223 ) == 5, "a worse try later changes nothing" );
    t = cupRecord( s, 20261223, 20261226, 3 );
    log.check( t.m_kept && t.m_better && cupBest( s, 20261223 ) == 3, "a better one does" );
    // A day that was played can be made better for the cup later in the week; its own best stays.
    t = cupRecord( s, 20261221, 20261224, 2 );
    w = cupWeek( s, 20261224, 20261224 );
    log.check( t.m_kept && cupBest( s, 20261221 ) == 2 && dailyBest( s, 20261221 ) == dailyPar( 20261221 ) + 1 &&
                   w.m_days[0].m_late,
               "Monday made better on Thursday: for the cup, Monday's own best stays" );
    // Today, as ever.
    t = cupRecord( s, 20261224, 20261224, 4 );
    log.check( t.m_kept && t.m_onDay && dailyBest( s, 20261224 ) == 4 && dailyStreak( s, 20261224 ).m_today,
               "today's try is today's best" );
    // Not a day of the cup.
    const auto n = s.m_best.size();
    log.check( !cupRecord( s, 20261220, 20261224, 3 ).m_kept && !cupRecord( s, 20261225, 20261224, 3 ).m_kept &&
                   !cupRecord( s, 20270104, 20270103, 3 ).m_kept && !cupRecord( s, 20261224, 20261224, 0 ).m_kept &&
                   s.m_best.size() == n,
               "last week's hole, tomorrow's and no strokes at all are kept nowhere" );
    // Begun on Sunday before midnight and finished on Monday: Sunday's.
    t = cupRecord( s, 20261227, 20261227, 4 );
    log.check( t.m_onDay && dailyBest( s, 20261227 ) == 4, "a try begun on Sunday is Sunday's, whenever it ends" );
    std::stringstream io;
    writeSettings( io, s );
    SettingsS back;
    readSettings( io, back );
    const CupWeekS x = cupWeek( s, 20261224, 20261227 ), y = cupWeek( back, 20261224, 20261227 );
    log.check( x.m_played == y.m_played && x.m_toPar == y.m_toPar && cupBest( back, 20261221 ) == 2 &&
                   cupBest( back, 20261223 ) == 3,
               "the cup survives the settings file" );
}

/** @brief Plays a whole week, each day at a score against par. */
void playWeek( SettingsS &s, int monday, const int ( &toPar )[7], CupTryS *last )
{
    for ( int k = 0; k < 7; ++k )
    {
        const int date = dateOfDays( daysOfDate( monday ) + k );
        CupTryS   t = cupRecord( s, date, date, dailyPar( date ) + toPar[k] );
        if ( last ) *last = t;
    }
}

/** @brief The cups. */
void cups( SimLog &log )
{
    log.check( cupMedal( 6, -9 ) == MedalE::NONE && cupMedal( 7, 12 ) == MedalE::BRONZE &&
                   cupMedal( 7, 1 ) == MedalE::BRONZE && cupMedal( 7, 0 ) == MedalE::SILVER &&
                   cupMedal( 7, -2 ) == MedalE::SILVER && cupMedal( 7, -3 ) == MedalE::GOLDEN,
               "all seven days: bronze, par silver, three under gold" );
    SettingsS s;
    CupTryS   t;
    playWeek( s, 20261207, { 1, 0, 2, 0, 1, 0, 0 }, &t );
    log.check( cupWeek( s, 20261207, 20261213 ).m_medal == MedalE::BRONZE && t.m_won == MedalE::BRONZE &&
                   cupsWon( s ) == 1,
               "the seventh day wins it" );
    // On the last day better tries make a better cup of it.
    t = cupRecord( s, 20261209, 20261213, dailyPar( 20261209 ) - 1 );
    log.check( t.m_won == MedalE::NONE, "a better day that does not reach the next metal says nothing" );
    t = cupRecord( s, 20261207, 20261213, dailyPar( 20261207 ) );
    log.check( t.m_won == MedalE::SILVER && cupsWon( s ) == 2, "a better Monday makes it silver" );
    playWeek( s, 20261214, { -1, -1, 0, -1, 0, 0, 0 }, &t );
    log.check( t.m_won == MedalE::GOLDEN && cupsWon( s ) == 6, "the next week gold, the silver one stays" );
    // Later weeks, however they go, take nothing away.
    const std::vector<CupWeekS> was = cupPast( s, 20261221, 9 );
    playWeek( s, 20261221, { 3, 3, 3, 3, 3, 3, 3 }, nullptr );
    cupRecord( s, 20261228, 20261228, 9 );
    const std::vector<CupWeekS> now = cupPast( s, 20270104, 9 );
    log.check( was.size() == 2 && now.size() == 4 && now[2].m_medal == was[0].m_medal &&
                   now[2].m_toPar == was[0].m_toPar && now[3].m_medal == was[1].m_medal && cupsWon( s ) == 7,
               "worse weeks later leave the cups where they are (%d weeks)", static_cast<int>( now.size() ) );
    log.check( now[0].m_monday == 20261228 && now[1].m_monday == 20261221 && now[0].m_played == 1,
               "the weeks before, the last first, over the turn of the year" );
    log.check( cupPast( s, 20270104, 2 ).size() == 2, "as many as asked for" );
    // The clock put back: the weeks after that day are still there.
    log.check( cupPast( s, 20261214, 9 ).size() == 1 && cupsWon( s ) == 7, "with the clock put back the cups stay" );
    // A later version with other holes: the pars were written down.
    SettingsS other = s;
    int       pars = 0;
    for ( auto &[key, value] : other.m_best ) pars += key.compare( 0, 8, "cup_par:" ) == 0;
    log.check( pars == 22, "every day played has its par beside it (%d)", pars );
    other.m_best["cup_par:20261214"] = dailyPar( 20261214 ) == 4 ? 5 : 4;
    log.check( cupWeek( other, 20261214, 20261221 ).m_toPar ==
                   cupWeek( s, 20261214, 20261221 ).m_toPar -
                       ( other.m_best["cup_par:20261214"] - dailyPar( 20261214 ) ),
               "and that par is what counts" );
    // Rubbish in the settings does no harm.
    SettingsS         junk;
    std::stringstream io(
        "best:cup_late:abc=3\nbest:cup_late:20261340=3\nbest:cup_par:20261221=99\nbest:daily:20261221=-4\nbest:cup_late:20261222=-1\n" );
    readSettings( io, junk );
    const CupWeekS w = cupWeek( junk, 20261224, 20261224 );
    log.check( w.m_played == 0 && w.m_days[0].m_par == dailyPar( 20261221 ) && cupsWon( junk ) == 0 &&
                   cupPast( junk, 20270104, 9 ).empty(),
               "rubbish in the settings is no result" );
    log.check( clubhouseTrophies( s ).m_weekCups == 7 && clubhouseTrophies( junk ).m_weekCups == 0,
               "the shelf knows the cups" );
}

/** @brief The round of a day of the week, as the menu asks for it. */
void rounds( SimLog &log )
{
    dailySetToday( 20261224 );
    SettingsS s;
    const struct
    {
        unsigned m_seed;
        int      m_day;
    } asked[] = { { 7, 20261224 }, { 20261222, 20261222 }, { 20261224, 20261224 }, { 99999999, 20261224 } };
    for ( const auto &a : asked )
    {
        RoundS round;
        eventRequestDrill( DrillE::DAILY, 0, a.m_seed );
        const bool    set = eventSetupRound( round, s );
        const DailyS *d = eventDaily();
        log.check( set && d && d->m_date == a.m_day && round.m_holes.size() == 1 && round.m_holes[0] == d->m_hole,
                   "a round asked for with %u plays the hole of %d", a.m_seed, d ? d->m_date : 0 );
        HoleScoreS h;
        h.m_strokes = 4;
        round.m_card[0].push_back( h );
        eventRoundOver( round, s, true );
    }
    log.check( dailyBest( s, 20261224 ) == 4 && dailyBest( s, 20261222 ) == 0 && cupBest( s, 20261222 ) == 4 &&
                   dailyStreak( s, 20261224 ).m_days == 1,
               "its result goes where it belongs" );
    eventAfterPages();
    dailySetToday( 0 );
}

void cupSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    weeks( log );
    catchingUp( log );
    cups( log );
    rounds( log );
}

const SimSuiteRegistrarS g_cup( "cup", &cupSuite );   ///< registers the suite

}   // namespace

}   // namespace evergreen
