/**
 * @file Friends.h
 * @brief Friendship with the companions (docs/PLAN_0.7.md C): five hearts each, growing with the holes played together
 *        and with petting (at most once a hole), never sinking. Each heart brings a little trick. Pure affection: no
 *        advantage in the game. Which trick belongs to whom, the points and what they start from are here, without a
 *        window (Sim_Friends.cpp); the tricks' motion is Critter_Tricks.cpp, the page MenuFriends.cpp.
 *
 * Settings (stats): friend:<companion id> the points, friend:petted:<id> petted since the last hole, friend:start the
 * credit for what was played before was given.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

namespace evergreen
{

constexpr int FriendHearts = 5;   ///< hearts per companion

/** @brief The tricks (the numbers are only used inside the program). */
enum class TrickE : int
{
    PAW = 0,    ///< gives a paw, sitting
    BEG,        ///< sits up on its haunches
    ROLL,       ///< rolls over sideways and back
    BRING,      ///< brings a flower (the hedgehog: a leaf)
    DANCE,      ///< a dance on its hind legs
    GREET,      ///< a sniff and a nudge with the nose
    DIG,        ///< digs with both paws
    BELLY,      ///< lies on its back and has its belly tickled
    CHASE,      ///< chases its tail, then is dizzy
    POUNCE,     ///< the fox's leap
    BALL,       ///< curls up, peeks out
    TUMBLE,     ///< a somersault as a ball
    WAVE,       ///< waves with a wing
    BOW,        ///< a deep bow
    FLUTTER,    ///< flutters up and floats down
    WADDLE,     ///< a waddling dance
    RUB,        ///< rubs its head
    BUCK,       ///< bucks and kicks
    TWIST,      ///< a jump with a turn
    RING        ///< prances round in a ring
};

/** @brief A trick of a companion. */
struct FriendTrickS
{
    TrickE      m_trick;               ///< which
    const char *m_nameDe, *m_nameEn;   ///< its name
    const char *m_lineDe, *m_lineEn;   ///< what it does
};

/**
 * @param[in] companion  CompanionE (clamped)
 * @param[in] heart      0 .. FriendHearts - 1 (clamped)
 * @return the trick that heart brings
 */
const FriendTrickS &friendTrick( int companion, int heart );

/** @return the points a companion has */
int friendPoints( const SettingsS &s, int companion );

/** @return the points a number of hearts needs (0 for none) */
int friendNeeds( int hearts );

/** @return the hearts for some points (0 .. FriendHearts) */
int friendHeartsOf( int points );

/** @return a companion's hearts */
inline int friendHearts( const SettingsS &s, int companion ) { return friendHeartsOf( friendPoints( s, companion ) ); }

/** @return how far it is from the last heart to the next (0 .. 1; 1 with all five) */
float friendProgress( const SettingsS &s, int companion );

/**
 * @brief A hole was finished together.
 * @return the heart just won (1 .. FriendHearts), 0 none
 */
int friendHole( SettingsS &s, int companion );

/**
 * @brief It was petted: counts once until the next hole is finished together.
 * @return the heart just won (1 .. FriendHearts), 0 none
 */
int friendPet( SettingsS &s, int companion );

/**
 * @brief What was played before there was friendship counts, once: a share of all the holes for the companion the first
 *        player's golfer has now (the statistics do not know who came along on which hole). Does nothing the second time.
 */
void friendStart( SettingsS &s );

/**
 * @brief The trick to show now: any of those learned, the newest a little more often, never the last one again.
 * @param[in] hearts  hearts won (0: none)
 * @param[in] last    the trick shown before (-1: none)
 * @param[in] dice    0 .. 1
 * @param[in] dance   false: not the fifth heart's dance (that is for a birdie)
 * @return 0 .. FriendHearts - 1, or -1
 */
int friendPick( int hearts, int last, float dice, bool dance );

}   // namespace evergreen
