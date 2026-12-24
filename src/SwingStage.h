/**
 * @file SwingStage.h
 * @brief What the game keeps for the swing: the favourite shots' charge, the drawn swing under way, the strike's hold and
 *        nudge. The rules are elsewhere (Favourite.h, SwingStick.h, Impact.h); GameSwing.cpp joins them to the round and
 *        SwingHud.cpp shows them.
 * @author Rene Weller
 */
#pragma once

#include "Favourite.h"
#include "Impact.h"
#include "Shot.h"
#include "SwingStick.h"

namespace evergreen
{

/** @brief The swing's own part of the game. */
struct SwingStageS
{
    // The favourite shot.
    FavouriteChargeS m_charge[4];                        ///< each player's clean strikes since the last one
    float            m_since = 99.0f;                    ///< seconds since a clean strike counted (its dot swells)
    bool             m_can = false;                      ///< it can be chosen from here now
    int              m_clubBefore = -1;                  ///< the club before it was chosen
    ShotTypeE        m_typeBefore = ShotTypeE::NORMAL;   ///< ... and the shot
    bool             m_planned = false;                  ///< the aim is the planned line (the aim assists)
    float            m_planAim = 0.0f;                   ///< ... this one, with the wind allowed for
    float            m_planRest = 0.0f;   ///< ... and the direction to where it ends (the wind reader aims there)

    // The drawn swing.
    SwingStroke m_stroke;            ///< the movement
    bool        m_draws = false;     ///< the drawn swing is on and this is the player's turn
    bool        m_settle = false;    ///< after a strike: the stick is still forward, it does not turn the ball yet
    bool        m_passed = false;    ///< drawn past the mark (one tick of the gamepad)
    bool        m_verdict = false;   ///< the last strike was a drawn one: its tempo and line are shown

    // The strike.
    HoldS   m_hold;                   ///< the moment of contact
    float   m_struck = 99.0f;         ///< seconds since the strike
    float   m_nudge = 0.0f;           ///< the camera's nudge (rad)
    RumbleS m_pulse;                  ///< a second pulse of the gamepad
    float   m_pulseIn = -1.0f;        ///< ... in so many seconds
    bool    m_pure = false;           ///< the last strike was a perfect one (the trail shows it)
    float   m_frame = 1.0f / 60.0f;   ///< a frame's length, smoothed (the flight's trail is as long at every rate)
};

}   // namespace evergreen
