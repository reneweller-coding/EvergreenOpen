/**
 * @file SaveBackup.h
 * @brief The save backup: one file `evergreen-save-<date>.evsave` with the settings, the progress, the albums and
 *        stickers, the statistics, the ghosts and the photos; restoring it. No GPU.
 *
 * The file: "EVSAVE\x1a\n", u32 version, u32 flags (0), i64 time written, u32 entries, u64 bytes of the entries, the
 * entries (u16 name length, name, u32 data length, data), u32 CRC-32 of everything before it; all little-endian.
 *
 * What goes in is one table, saveRules() in SaveBackup.cpp: **a new file or folder of the game's belongs there**, or
 * it is not backed up. What belongs to the device (graphics, window, frame rate, key bindings ...: saveDeviceKey()) is
 * left out, and a restore keeps the device's own.
 *
 * Restoring checks the whole file first (mark, version, lengths, checksum, every name), then saves what is there now
 * into `backup/`, and only then replaces; if anything fails, what was there stays.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace evergreen
{

/** @brief Why a backup could not be written or read. */
enum class SaveErrorE : int
{
    NONE = 0,    ///< all well
    NOT_FOUND,   ///< no such file, or it cannot be read
    NOT_SAVE,    ///< not a save file
    NEWER,       ///< written by a newer version of the game
    DAMAGED,     ///< cut short or changed (length, checksum, no settings)
    BAD_PATH,    ///< a name inside points where it must not
    WRITE        ///< a file could not be written
};

/** @brief One line of the table of what is backed up. */
struct SaveRuleS
{
    const char *m_name;        ///< a file in the settings folder ("settings.ini"), or a folder ("ghosts/")
    const char *m_extension;   ///< in a folder: only files with this extension ("" any)
};

/** @return the table of what is backed up */
const std::vector<SaveRuleS> &saveRules();

/** @brief One file in a backup. */
struct SaveEntryS
{
    std::string m_name;   ///< relative to the settings folder, '/' between folders
    std::string m_data;   ///< its bytes
};

/** @brief A backup, read and checked. */
struct SaveArchiveS
{
    std::int64_t            m_written = 0;   ///< when (seconds since 1970)
    std::vector<SaveEntryS> m_entries;       ///< only safe names that the table knows
    int                     m_skipped = 0;   ///< safe names the table does not know (a newer table)
};

/** @brief A backup found in one of the folders. */
struct SaveListS
{
    std::filesystem::path m_path;          ///< the file
    std::int64_t          m_written = 0;   ///< when, from its header
};

/** @return a settings key that belongs to this device, not to the save */
bool saveDeviceKey( const std::string &key );

/**
 * @param[in] name  a name from a backup
 * @return it is a plain relative path: no "..", no drive, no leading '/', no backslash, no odd characters
 */
bool saveSafeName( const std::string &name );

/**
 * @brief Packs the state into a backup's bytes.
 * @param[in] s        the settings as they are now (in memory: newer than the file)
 * @param[in] folder   the settings folder (ghosts, photos)
 * @param[in] written  the time stamp
 * @return the file's bytes
 */
std::string savePack( const SettingsS &s, const std::filesystem::path &folder, std::int64_t written );

/**
 * @brief Reads and checks a backup's bytes, completely.
 * @param[in]  bytes  the file
 * @param[out] out    its contents (only when NONE is returned)
 * @return what is wrong
 */
SaveErrorE saveUnpack( const std::string &bytes, SaveArchiveS &out );

/**
 * @brief Reads and checks a backup file.
 * @param[in]  file  the file
 * @param[out] out   its contents
 * @return what is wrong
 */
SaveErrorE saveRead( const std::filesystem::path &file, SaveArchiveS &out );

/**
 * @return the folders for backups, the preferred one first: Documents/EvergreenOpen (Android: the app's own external
 *         files folder, then Documents/EvergreenOpen), else `saves` in the settings folder; with --settings-dir only the
 *         latter, so tests never write into the player's documents
 */
std::vector<std::filesystem::path> saveFolders();

/** @return the backups in saveFolders(), the newest first */
std::vector<SaveListS> saveList();

/**
 * @brief Writes a backup: first to a temporary file, read back and checked, then renamed; an older backup is never
 *        overwritten.
 * @param[in]  s        the settings
 * @param[in]  folders  where to (the first that works is the answer; on Android the others get a copy if they can)
 * @param[out] written  the file
 * @return what went wrong
 */
SaveErrorE saveExport( const SettingsS &s, const std::vector<std::filesystem::path> &folders, std::filesystem::path &written );

/**
 * @brief Restores a backup into the settings folder.
 * @param[in]     file    the backup
 * @param[in,out] s       the settings in memory: afterwards the restored ones, the device's own kept
 * @param[in]     folder  the settings folder
 * @param[out]    before  where what was there has been saved
 * @return what went wrong; then nothing has changed
 */
SaveErrorE saveRestore( const std::filesystem::path &file, SettingsS &s, const std::filesystem::path &folder, std::filesystem::path &before );

/**
 * @param[in] e  an error
 * @return it, in the player's language
 */
const char *saveErrorText( SaveErrorE e );

/**
 * @param[in] written  seconds since 1970
 * @return the local date and time, in the player's language
 */
std::string saveDateText( std::int64_t written );

/** @return the user's documents folder (empty: none); Android: the shared Documents folder */
std::filesystem::path documentsFolder();

}   // namespace evergreen
