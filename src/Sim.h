/**
 * @file Sim.h
 * @brief The checks without a window: `Evergreen --sim --check --suite <name>`. Suites register themselves from their
 *        own files (src/Sim_*.cpp) with a static SimSuiteRegistrarS; add one to CMakeLists.txt's test list to run it
 *        under ctest.
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/** @brief Collects a suite's results and prints them. */
class SimLog
{
public:
    /**
     * @brief One check.
     * @param[in] ok   it holds
     * @param[in] fmt  printf format of what was checked
     * @param[in] ...  its arguments
     */
    void check( bool ok, const char *fmt, ... );

    /**
     * @brief A line of information.
     * @param[in] fmt  printf format
     * @param[in] ...  its arguments
     */
    void info( const char *fmt, ... );

    /** @return the number of failed checks */
    int failures() const { return m_failures; }

    /** @return the number of checks */
    int checks() const { return m_checks; }

private:
    int m_failures = 0;
    int m_checks = 0;
};

/** @brief A suite: runs its checks into the log. */
using SimSuiteFn = void ( * )( SimLog &log, unsigned seed );

/** @brief Registers a suite from a static object. */
struct SimSuiteRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] name  the suite's name (--suite NAME)
     * @param[in] fn    the suite
     */
    SimSuiteRegistrarS( const char *name, SimSuiteFn fn );
};

/**
 * @brief The slow suites split their work by course, so that several processes share it: EVERGREEN_SIM_COURSES="0,1" names
 *        this run's courses (CMakeLists.txt gives every part its own test; together they are all courses).
 * @param[in] course  a course's index
 * @return this run plays it (without the variable: every course)
 */
bool simCourse( int course );

/**
 * @brief Runs the checks.
 * @param[in] check  return failure when a check fails
 * @param[in] suite  one suite by name (empty: all)
 * @param[in] seed   seed for the suites that play
 * @return the process's exit code
 */
int runSimulation( bool check, const std::string &suite, unsigned seed );

}   // namespace evergreen
