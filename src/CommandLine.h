/**
 * @file CommandLine.h
 * @brief What the command line says back: --help, --version, an option the game does not know.
 *
 * All of it is answered before a window, a settings folder or a save is touched: a mistyped test run must never become
 * the player's own game (parseCommandLine() in Config.h reads the options).
 *
 * @author Rene Weller
 */
#pragma once

#include <string>

namespace evergreen
{

/**
 * @brief Answers --help, --version and a wrong command line.
 * @param[in] help     the list of options is wanted
 * @param[in] version  the version is wanted
 * @param[in] wrong    what is wrong with the command line ("": nothing)
 * @return the exit code (0 answered, 2 wrong), or -1: nothing to answer, the game starts
 */
int commandLineAnswer( bool help, bool version, const std::string &wrong );

/** @return the list of options as --help prints it */
const char *commandLineHelp();

}   // namespace evergreen
