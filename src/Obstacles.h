/**
 * @file Obstacles.h
 * @brief Solid things standing on a hole for a while (the feasts' snowmen, presents, posts; Feasts.h): simple bodies the
 *        ball bounces off softly. They belong to the terrain (Terrain::setObstacles()), so every ball that is worked
 *        out on the hole meets them: the shot itself, the preview, the power mark, the putt aim and the computer golfer.
 *
 * Without obstacles the ball's step does nothing new: every path stays the same to the last bit (Ball.cpp asks for the
 * list first; suite "feasts").
 *
 * A body is a rounded upright box: a core (half sizes, turned about y) with a skin of m_round round it. A post or a
 * snowman's ball has no core across (a capsule), a present has a small skin. It reaches into the ground, so a rolling
 * ball is always met from the side. A ball on top is tilted off away from the group's middle: nothing stays up there.
 *
 * @author Rene Weller
 */
#pragma once

#include <raylib.h>

#include <vector>

namespace evergreen
{

class Terrain;

/** @brief What a body is made of: how the ball leaves it, how it sounds, what the layers do. */
enum class ObstacleKindE : int
{
    SNOW = 0,   ///< a snowman: takes nearly all the speed, wobbles
    PARCEL,     ///< a present, the lucky pig: a soft knock
    WOOD,       ///< a post, the sled: as a trunk
    CROWD       ///< a stand of spectators (Crowd.h): takes nearly all the speed, softly
};

/** @brief One body. */
struct ObstacleS
{
    ObstacleKindE m_kind = ObstacleKindE::PARCEL;   ///< what it is made of
    Vector3       m_at{};                           ///< its foot on the ground
    float         m_yaw = 0.0f;                     ///< turned about y
    float         m_halfX = 0.0f;                   ///< the core's half width (without the skin)
    float         m_halfZ = 0.0f;                   ///< ... half depth
    float         m_top = 0.5f;                     ///< the core's top above the foot
    float         m_round = 0.1f;                   ///< the skin's radius
    Vector2       m_group{};     ///< the middle of the things standing together (x, z): off it a ball rolls down
    int           m_thing = 0;   ///< which thing it belongs to (several bodies may make one)

    /** @return a radius round the foot (x, z) that holds it */
    float reach() const;
};

/**
 * @brief A stand of spectators just in front of the ball, between it and the pin: nobody plays over people from there.
 * @param[in] list  the bodies
 * @param[in] from  the ball
 * @param[in] pin   the pin
 * @return the ball is dropped beside them (obstacleRelief())
 */
bool obstacleCrowdInWay( const std::vector<ObstacleS> &list, Vector3 from, Vector3 pin );

/** @brief What a contact did. */
struct ObstacleHitS
{
    int     m_body = -1;      ///< the body met (index into the list), -1 none
    float   m_speed = 0.0f;   ///< how hard (m/s towards it)
    Vector3 m_normal{};       ///< away from it
};

/**
 * @brief Moves a ball along one step past the bodies: at the first one met it stops on its skin and the speed turns.
 * @param[in]     list     the bodies
 * @param[in]     from     where the step began (the ball's centre)
 * @param[in,out] pos      where it would end
 * @param[in,out] vel      its velocity
 * @param[in]     rolling  it rolls on the ground (pushed sideways only)
 * @return what was met
 */
ObstacleHitS obstacleContact( const std::vector<ObstacleS> &list, Vector3 from, Vector3 &pos, Vector3 &vel,
                              bool rolling );

/**
 * @brief How far a point on the ground lies from the nearest body.
 * @param[in]  list  the bodies
 * @param[in]  x, z  the point
 * @param[out] body  which one (may be null)
 * @return metres from its skin (negative inside; 1e9 without any)
 */
float obstacleDistance( const std::vector<ObstacleS> &list, float x, float z, int *body = nullptr );

constexpr float ReliefAt = 1.0f;    ///< a ball resting this near a body is moved: nobody plays out of a snowman
constexpr float ReliefTo = 1.35f;   ///< ... at least this far from every one

/**
 * @brief The free drop from the things on the ground: the nearest good place not nearer the hole, dry, in bounds, off the
 *        sand and the trees, clear of every body.
 * @param[in]  t     the hole with its obstacles
 * @param[in]  from  where the ball lies
 * @param[out] out   the ball's new centre
 * @return there is one, and one is wanted here
 */
bool obstacleRelief( const Terrain &t, Vector3 from, Vector3 &out );

}   // namespace evergreen
