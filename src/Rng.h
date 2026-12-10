/**
 * @file Rng.h
 * @brief A small, fast, seedable random number generator (xorshift64*), the same on every platform.
 * @author Rene Weller
 */
#pragma once

#include <cmath>
#include <cstdint>

namespace evergreen
{

/** @brief Seedable generator; a seed plays the same on Windows and Linux. */
class Rng
{
public:
    /**
     * @brief Creates a generator.
     * @param[in] seed  any value (0 is replaced)
     */
    explicit Rng( uint64_t seed = 1 ) { reseed( seed ); }

    /**
     * @brief Starts the sequence again.
     * @param[in] seed  any value (0 is replaced)
     */
    void reseed( uint64_t seed )
    {
        m_state = seed ? seed * 0x9E3779B97F4A7C15ull : 0x2545F4914F6CDD1Dull;
        next();
        next();
    }

    /**
     * @brief The next raw value.
     * @return 64 random bits
     */
    uint64_t next()
    {
        m_state ^= m_state >> 12;
        m_state ^= m_state << 25;
        m_state ^= m_state >> 27;
        return m_state * 0x2545F4914F6CDD1Dull;
    }

    /**
     * @brief Uniform in [0, 1).
     * @return the value
     */
    float uniform() { return static_cast<float>( next() >> 40 ) / 16777216.0f; }

    /**
     * @brief Uniform in [lo, hi).
     * @param[in] lo  lower bound
     * @param[in] hi  upper bound
     * @return the value
     */
    float range( float lo, float hi ) { return lo + ( hi - lo ) * uniform(); }

    /**
     * @brief Standard normal (Box-Muller).
     * @return the value
     */
    float normal()
    {
        const float u1 = std::fmax( uniform(), 1e-7f );
        const float u2 = uniform();
        return std::sqrt( -2.0f * std::log( u1 ) ) * std::cos( 6.2831853f * u2 );
    }

    /**
     * @brief Uniform integer in [0, n).
     * @param[in] n  count (> 0)
     * @return the value
     */
    int below( int n ) { return static_cast<int>( ( next() >> 33 ) % static_cast<uint64_t>( n ) ); }

private:
    uint64_t m_state = 1;   ///< generator state
};

}   // namespace evergreen
