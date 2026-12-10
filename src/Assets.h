/**
 * @file Assets.h
 * @brief Files built into the program (cmake/Embed.cmake writes the definition).
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/**
 * @brief Finds an embedded file by its name.
 * @param[in]  name  the file name without folders, e.g. "Barlow-Regular.ttf"
 * @param[out] size  its size in bytes (0 when not found)
 * @return its bytes, or nullptr
 */
const unsigned char *embeddedAsset( const char *name, int *size );

}   // namespace evergreen
