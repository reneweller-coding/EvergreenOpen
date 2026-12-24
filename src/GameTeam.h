/**
 * @file GameTeam.h
 * @brief What the game shows of a team round (TeamPlay.h has the rules): the partner who stands by, watches, is glad or
 *        comforts; the high five after holing out; the choice of the best ball. Game keeps one TeamStageS; the
 *        functions that use it are Game's own, in GameTeam.cpp.
 * @author Rene Weller
 */
#pragma once

#include "Golfer.h"
#include "Terrain.h"

#include <string>
#include <vector>

namespace evergreen
{

struct TeamStepS;

/** @brief One ball a team can take (the choice's card). */
struct TeamCardS
{
    int       m_player = 0;       ///< whose ball
    Rectangle m_at{};             ///< its card on the screen (HUD pixels; made when drawn, for a tap or a click)
};

/** @brief The choice of the best ball. */
struct TeamChoiceS
{
    std::vector<TeamCardS> m_cards;     ///< the balls, in the players' order
    int                    m_best = 0;  ///< the one proposed (index into m_cards)
    int                    m_pick = 0;  ///< the one marked now
    float                  m_time = 0;  ///< seconds since it came
};

/** @brief The partner and the high five. */
struct TeamStageS
{
    TeamChoiceS m_choice;                ///< the choice of the best ball
    int         m_partner = -1;          ///< the player who stands by (-1: nobody)
    bool        m_shown = false;         ///< ... and there is a place for them
    Vector3     m_at{};                  ///< where they stand
    float       m_yaw = 0.0f;            ///< facing there
    float       m_look = 0.0f;           ///< the head's turn towards the ball (deg)
    ReactionE   m_reaction = ReactionE::NONE;   ///< what they make of the shot
    float       m_react = 0.0f;          ///< ... its weight now
    float       m_reactTo = 0.0f;        ///< ... and where it goes
    float       m_clock = 0.0f;          ///< seconds into it
    float       m_five = -1.0f;          ///< seconds into the high five (< 0: none)
    bool        m_fivePlanned = false;   ///< one comes at the end of this result
    bool        m_clapped = false;       ///< the hands have met
    bool        m_finale = false;        ///< New Year's fireworks: the two watch them side by side
    float       m_gazeUp = 0.0f;         ///< ... their heads (deg up)
    Vector3     m_meet{};                ///< where they meet
    Vector3     m_camPos{};              ///< the choice's, the high five's camera
    Vector3     m_camTarget{};           ///< ... what it looks at
    float       m_camFov = 34.0f;        ///< ... its opening (deg)
    Vector3     m_strikerAt{};           ///< where the player stands for it
    float       m_strikerYaw = 0.0f;     ///< ... facing the partner
    Vector3     m_partnerAt{};           ///< where the partner stands for it
    float       m_lookUp = 0.0f;         ///< the player's head for it (deg up; the partner's the other way)
    SwingPoseS  m_strikerPose;           ///< the player's pose for it
    Vector3     m_photoAt{};             ///< the photo mode's pose: where the partner stands
    bool        m_photoOn = false;       ///< ... and there is room
    float       m_aimAt = 0.0f;          ///< the aim when the partner's place was chosen
    bool        m_puttAt = false;        ///< ... and whether it was a putt
    FigurePoseS m_figure;                ///< the partner as posed this frame
    std::string m_words;                 ///< what the partner says (a line under the hole's panel)
    float       m_wordsAge = 99.0f;      ///< seconds since
    int         m_speaker = -1;          ///< who said it
    int         m_said = 0;              ///< how many lines were said (they take turns)
};

/**
 * @brief A place for the partner while a shot is played: in the picture, off the line of play, out of the swing, dry,
 *        clear of trees, not where the companion sits.
 * @param[in]  t       the hole
 * @param[in]  ball    the ball
 * @param[in]  golfer  the player's feet
 * @param[in]  aim     the shot's aim (yaw)
 * @param[in]  side    1 a right-handed golfer, -1 a left-handed one
 * @param[in]  putt    a putt
 * @param[out] at      the place
 * @return there is one
 */
bool teamWatchPlace( const Terrain &t, Vector3 ball, Vector3 golfer, float aim, float side, bool putt, Vector3 &at );

/** @brief How two figures stand for a high five (teamFivePlan()). */
struct FivePlanS
{
    float m_apart = 1.0f;     ///< the distance between their feet (m)
    float m_height = 1.2f;    ///< where the palms meet, over the ground of the first figure (m)
    float m_beside = 0.0f;    ///< ... to the first figure's left (m)
    float m_aside = 0.0f;     ///< how far to the first figure's left the second one stands (m; - to the right)
    float m_share = 0.5f;     ///< ... the meeting place's part of m_apart from the first one
};

/**
 * @brief Works out where the hands of two figures can meet.
 * @param[in] a        the first figure's free arm at the clap (Golfer::armOf())
 * @param[in] aLeft    ... a left-hander (drawn mirrored: the free hand is the left one)
 * @param[in] b        the second figure's
 * @param[in] bLeft    ... a left-hander
 * @param[in] higher   the second figure's ground over the first one's (m)
 * @return the plan
 */
FivePlanS teamFivePlan( const Golfer::ArmS &a, bool aLeft, const Golfer::ArmS &b, bool bLeft, float higher );

/// How long the high five lasts before the round goes on (s).
constexpr float TeamFiveTime = 2.3f;

}   // namespace evergreen
