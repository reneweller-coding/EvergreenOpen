/**
 * @file GhostPlay.h
 * @brief The "Geist" (ghost) in the game: the ball of the best round on this course and length, or of the day's best
 *        try, flies along as a translucent ball, shot by shot: with the player's second shot goes the ghost's second.
 *        Between the shots it lies where it came to rest, with a little ghost floating over it.
 *
 * Only a picture: it is never aimed at, the camera does not look at it, nothing collides with it, and it fades where
 * it would lie on the player's ball or in front of the camera. It flies in rounds of one player and in the daily
 * round (SettingsS::m_ghost, "Geist" in the play setup and on the daily page). Every counted round is recorded; the
 * best is kept (Ghost.h has the paths and the file).
 *
 * A friend's ghost (GhostShare.h, picked on the page "Geister von Freunden") flies in the own one's place, with the
 * friend's name over the ball; the own best is still recorded and kept.
 *
 * Game calls the hooks below at a handful of places; outside a round they do nothing (the walk, minigolf, the menus).
 * EVERGREEN_GHOST_TEST=1 records and shows it in --demo runs too (use a scratch --settings-dir).
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "GhostShare.h"
#include "Renderer.h"
#include "Round.h"
#include "Terrain.h"

#include <vector>

namespace evergreen
{

/**
 * @brief A round begins: loads its ghost and starts recording.
 * @param[in] round   the round (an event has set it up)
 * @param[in] s       the settings (watched: the ghost can be switched off and on)
 * @param[in] counts  results count in this run (no demo, no screenshot run, no how-to round)
 * @param[in] demo    the computer plays
 */
void ghostRoundStart( const RoundS &round, const SettingsS &s, bool counts, bool demo );

/**
 * @brief The next round is played against a friend's ghost, if it is that round (its course and length, or its day's
 *        hole); any other round forgets it.
 * @param[in] g  the friend's ghost (shareRead() has checked it)
 */
void ghostChallenge( const ShareGhostS &g );

/** @return the next round is against a friend's ghost: one player plays it */
bool ghostChallengeOn();

/**
 * @param[in] round  the round
 * @return how it stands against the friend's ghost ("" when there is none)
 */
std::string ghostFriendLine( const RoundS &round );

/** @brief No round any more (the menu). */
void ghostRoundEnd();

/** @brief A backup was restored (Game::applyRestored()): a round under way takes the ghost from its file again. */
void ghostRestored();

/**
 * @brief A hole begins.
 * @param[in] hole  the course's hole (0-based)
 * @param[in] par   its par
 */
void ghostHoleStart( int hole, int par );

/**
 * @brief A shot is struck: the ghost strikes its own of the same number.
 * @param[in] player  whose
 * @param[in] from    the ball
 */
void ghostStrike( int player, Vector3 from );

/**
 * @brief A frame of the flight.
 * @param[in] player   whose
 * @param[in] dt       the ball's seconds (skipping and slow motion are in it)
 * @param[in] ball     the ball now
 * @param[in] events   what it did
 * @param[in] outcome  how the shot ended (NONE: not yet)
 */
void ghostFlight( int player, float dt, Vector3 ball, const std::vector<BallEventS> &events, OutcomeE outcome );

/**
 * @brief A frame outside the flight: the ghost's ball goes on to its rest.
 * @param[in] dt  seconds
 */
void ghostUpdate( float dt );

/**
 * @brief The last shot was taken back.
 * @param[in] player  whose
 */
void ghostTakeBack( int player );

/**
 * @brief A player's hole is over.
 * @param[in] player   whose
 * @param[in] strokes  the strokes on the card
 */
void ghostHoleDone( int player, int strokes );

/** @brief The round is over: the best of it is kept if it beats the ghost there was. */
void ghostRoundDone();

/**
 * @brief Draws the ghost (inside begin()/end()).
 * @param[in,out] r        the renderer
 * @param[in]     cam      the camera
 * @param[in]     terrain  the hole
 * @param[in]     ball     the player's ball
 * @param[in]     putting  the player putts (the little ghost stays away)
 * @param[in]     time     seconds
 */
void ghostDraw( Renderer &r, const Camera3D &cam, const Terrain &terrain, Vector3 ball, bool putting, float time );

/** @return the ghost flies in this round (its line shows under the hole panel) */
bool ghostShown();

}   // namespace evergreen
