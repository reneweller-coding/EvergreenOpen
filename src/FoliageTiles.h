/**
 * @file FoliageTiles.h
 * @brief Where each picture lies in the leaf texture (Foliage.h makeLeafTexture()).
 * @author Rene Weller
 */
#pragma once

namespace evergreen
{

/// The leaf texture's tiles: this many side by side, this many rows (FoliageShaders.h knows the twigs' place, too).
constexpr int LeafTilesAcross = 4, LeafTilesDown = 8;

/** @brief The tiles of the leaf texture. */
enum LeafTileE : int
{
    TILE_SOLID = 0,
    TILE_BARK,
    TILE_BIRCH_BARK,
    TILE_BROAD = 4,     ///< four clusters of round leaves
    TILE_BIRCH = 8,     ///< two twigs of small leaves
    TILE_WILLOW = 10,   ///< two curtains of long, narrow leaves, hanging
    TILE_FIR = 12,      ///< two boughs
    TILE_FIR_TOP = 14,
    TILE_BLOSSOM = 16,      ///< two clusters of cherry blossom
    TILE_TWIGS = 18,        ///< two fans of bare twigs, growing up; g: where snow lies on them
    TILE_SHADE = 20,        ///< two whole crowns as the sun sees them (the shadow map)
    TILE_SHADE_AIRY = 22,   ///< ... a birch's
    TILE_SHADE_BARE = 23,   ///< ... a bare one's
    TILE_NEEDLES = 24,      ///< two tufts of long needles
    TILE_VINE = 26,         ///< two bunches of big, lobed leaves
    TILE_SPRAY = 28         ///< two upright sprays of small leaves (poplars, junipers)
};

}   // namespace evergreen
