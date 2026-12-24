/**
 * @file CrashLog.h
 * @brief The run's log in the settings folder: what the game ran on, the holes it built, raylib's warnings; and when it
 *        breaks off, where in the program that was.
 *
 *     evergreen.log   this run (or the last one)
 *     crash.log       the last run that broke off, kept until the next one does
 *
 * Every line goes straight to the file, so nothing is lost with the program. A crash writes "CRASH: ..." and the calls that
 * led there as "Evergreen.exe+0x1234"; tools/crash_lines.py turns them into source lines with the symbols kept beside the
 * packages. Nothing is sent anywhere. The part that needs the system's headers is CrashTrap.cpp.
 *
 * Test runs write no log unless they have a settings folder of their own. EVERGREEN_CRASH=null|abort|throw|stack breaks a run
 * off after a second, to try it.
 *
 * @author Rene Weller
 */
#pragma once

#include <filesystem>
#include <string>

namespace evergreen
{

/**
 * @brief Starts the log: the last run's becomes crash.log if it holds a crash. Sets raylib's log callback and the crash trap.
 * @param[in] folder  the settings folder (made if it is missing)
 * @return the log could be opened
 */
bool logOpen( const std::filesystem::path &folder );

/**
 * @brief A line for the log (nothing without logOpen()).
 * @param[in] format  as printf
 */
void logLine( const char *format, ... );

/** @return the log's folder, empty without one */
std::filesystem::path logFolder();

/** @brief The last line: the run ended as it should. */
void logClose();

/** @return the run before this one broke off (logOpen() found it out) */
bool logLastCrashed();

/** @brief EVERGREEN_CRASH: breaks the run off after a second, to try the trap. Called once a frame. */
void crashTest( double seconds );

// --- CrashTrap.cpp

/**
 * @brief Opens the file that the log and the trap write to, unbuffered.
 * @param[in] file  its path; an older one is replaced
 * @return it is open
 */
bool trapOpen( const std::filesystem::path &file );

/** @brief Writes to the open file; safe in a crash. */
void trapWrite( const char *text, size_t length );

/** @brief From here on a crash is written to the open file. */
void trapInstall();

/**
 * @brief Tells the player that the game cannot start (Windows: a message box; elsewhere on stderr).
 * @param[in] text  UTF-8
 */
void trapMessage( const std::string &text );

/** @return the system's name and version, "" where unknown */
std::string trapSystem();

/** @brief Breaks off on purpose. @param[in] kind  null, abort, throw or stack */
void trapTest( const std::string &kind );

}   // namespace evergreen
