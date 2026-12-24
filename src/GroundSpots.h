/**
 * @file GroundSpots.h
 * @brief Where something may stand on a hole for a feast (Xmas.h, Feasts.h): on open ground outside the fairway, off
 *        the line from the tee to the flag, clear of trunks, water and the evening's lanterns (Night.h).
 * @author Rene Weller
 */
#pragma once

#include "Terrain.h"

#include <vector>

namespace evergreen
{

/** @brief Answers for one hole whether a place is free. */
class GroundSpots
{
public:
    /** @brief Remembers the hole's line and lanterns. */
    explicit GroundSpots( const Terrain &t );

    /** @return room for something of radius r here: open ground, outside the fairway, no trunk in the way */
    bool fits( float x, float z, float r ) const;

    /** @return ... and not within `off` metres of the straight line from the tee to the flag, nor where a lantern stands */
    bool clear( float x, float z, float r, float off = 3.3f ) const;

    /** @return the distance from the straight line from the tee to the flag (m) */
    float offLine( float x, float z ) const;

    /** @return the ground under a point */
    Vector3 ground( float x, float z ) const { return { x, m_t.heightAt( x, z ), z }; }

private:
    const Terrain       &m_t;
    std::vector<Vector3> m_lanterns;   ///< where the evening's lanterns stand
};

}   // namespace evergreen
