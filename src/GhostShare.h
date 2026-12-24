/**
 * @file GhostShare.h
 * @brief Sending ghosts to friends: the own best round on a course, or the try at a daily hole, as one file
 *        `<name>-<course>-<length>-<strokes>.evghost`; reading the files friends have sent. No network, no window.
 *
 * The file: "EVGHOST\x1a", u32 version, u32 the sender's number (a random one, so that the player's own files are told
 * from the friends'), u16 name length, the name (UTF-8), u32 ghost length, the ghost (Ghost.h ghostPack()), u32 CRC-32
 * of everything before it; all little-endian.
 *
 * **A file from a friend is untrusted.** Its size is looked at before it is read, every length before anything is
 * taken; after the checksum and Ghost.h's own limits the round itself is checked: a course and a length this version
 * has, exactly that stretch's holes with their par, strokes that a card can hold, paths near the hole and no faster than
 * a ball. The name is broken down to letters that the game's font has, 12 at most. Nothing inside the file ever names a
 * file or a folder: the ghost gets its key from the game's own list of courses.
 *
 * Both ways use one folder, Documents/EvergreenOpen/Geister (shareFolders()); a run with a settings folder of its own
 * (every test) uses `Geister` in there. The page is MenuGhosts.cpp, the game's side GhostPlay.h (ghostChallenge()).
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Ghost.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace evergreen
{

constexpr size_t ShareMaxBytes = GhostMaxBytes + 256;   ///< the largest file that is read
constexpr int    ShareMaxFiles = 60;                    ///< how many files the page lists at most (the newest)

/** @brief What is wrong with a file. */
enum class ShareErrorE : int
{
    NONE = 0,     ///< nothing
    UNREADABLE,   ///< it cannot be read, or it is far too large
    NOT_GHOST,    ///< another kind of file
    NEWER,        ///< written by a newer version of the game
    DAMAGED,      ///< cut short or changed
    FOREIGN,      ///< sound, but no round of this version's courses
    WRITE         ///< it could not be written
};

/** @brief A ghost to send or from a friend. */
struct ShareGhostS
{
    std::string   m_name;         ///< whose (shareName(): safe to show)
    std::uint32_t m_sender = 0;   ///< the sender's number
    GhostRunS     m_run;          ///< the round; its key is one of this version's
};

/** @brief A file in the folder. */
struct ShareFileS
{
    std::filesystem::path m_path;                        ///< where it is
    ShareErrorE           m_error = ShareErrorE::NONE;   ///< what is wrong with it
    ShareGhostS           m_ghost;                       ///< what is in it (NONE only)
    bool                  m_own = false;                 ///< the player's own
};

/**
 * @brief Makes a name safe: valid UTF-8 only, letters, digits, space, '-' and '.' that the font has, 12 at most.
 * @param[in] raw  any bytes
 * @return the name, "Freund" / "Friend" when nothing is left
 */
std::string shareName( const std::string &raw );

/**
 * @param[in] g  a ghost to send
 * @return the file's bytes
 */
std::string sharePack( const ShareGhostS &g );

/**
 * @brief Reads and checks a file's bytes, completely.
 * @param[in]  bytes  the file
 * @param[out] g      what is in it (empty unless NONE is returned)
 * @return what is wrong
 */
ShareErrorE shareUnpack( const std::string &bytes, ShareGhostS &g );

/**
 * @brief Checks that a round is one of this version's: the course, the length, the holes, the par, the strokes, the paths.
 * @param[in,out] run  the round; its key is set anew from the course list
 * @return it is
 */
bool shareCheckRun( GhostRunS &run );

/**
 * @brief Reads and checks a file.
 * @param[in]  file  the file
 * @param[out] g     what is in it
 * @return what is wrong
 */
ShareErrorE shareRead( const std::filesystem::path &file, ShareGhostS &g );

/**
 * @return the folders for ghosts, the preferred one first: Documents/EvergreenOpen/Geister (Android: the app's own
 *         external files folder, then the shared documents); with --settings-dir only `Geister` in there, and in any
 *         other hidden run (shareTestRun()) one among the system's temporary files
 */
std::vector<std::filesystem::path> shareFolders();

/** @brief This run is a test or a screenshot: shareFolders() stays away from the player's documents. */
void shareTestRun();

/** @return shareTestRun() was called: no other program is opened either */
bool shareTesting();

/** @return openFolder() works on this system */
bool canOpenFolder();

/**
 * @brief Shows a folder in the system's file manager (Documents.cpp).
 * @param[in] folder  the folder
 */
void openFolder( const std::filesystem::path &folder );

/**
 * @brief Looks through the folders (made if they are missing, so that there is a place to put a friend's file).
 * @param[in] sender  the player's own number (0: none yet)
 * @return the files, friends' before the player's own, broken ones last, the newest first
 */
std::vector<ShareFileS> shareList( std::uint32_t sender );

/** @return the player's own ghosts there are to send: the courses' (in their order), today's hole, one caught up */
std::vector<GhostRunS> shareOwn();

/**
 * @brief Writes a ghost: to a temporary file, read back and checked, then renamed. A file with the same bytes is used
 *        again, another one is never overwritten.
 * @param[in]  g        the ghost
 * @param[in]  folders  where to (the first that works is the answer; on Android the others get a copy if they can)
 * @param[out] written  the file
 * @return what went wrong
 */
ShareErrorE shareExport( const ShareGhostS &g, const std::vector<std::filesystem::path> &folders,
                         std::filesystem::path &written );

/**
 * @param[in] run  a round
 * @return the course's index (a daily hole's too)
 */
int shareCourse( const GhostRunS &run );

/**
 * @param[in] run  a round
 * @return "Silbersee, 9 Loch" / "Tagesrunde 24.12."
 */
std::string shareRoundText( const GhostRunS &run );

/**
 * @param[in] run  a round
 * @return "40 (+4)"
 */
std::string shareScoreText( const GhostRunS &run );

/**
 * @param[in] e  an error
 * @return it, in the player's language
 */
const char *shareErrorText( ShareErrorE e );

/** @return the name that goes with the player's ghosts: the one chosen, else the first player's golfer */
std::string shareOwnName( const SettingsS &s );

/** @return the player's number, drawn once (SettingsS::m_shareId) */
std::uint32_t shareOwnId( SettingsS &s );

}   // namespace evergreen
