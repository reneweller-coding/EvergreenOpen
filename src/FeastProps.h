/**
 * @file FeastProps.h
 * @brief The feasts' things as geometry (Feasts.h): the lucky pig and its clover, painted eggs in their nests, the Easter
 *        hare with its basket, paper lanterns, balloons, the birthday cake, party hats. Vertex colours only, no
 *        textures; made with the critters' sculpting (CritterSculpt.h) and MeshBuilder. Metres, y up, facing +z.
 * @author Rene Weller
 */
#pragma once

#include "MeshBuilder.h"

#include <vector>

namespace evergreen
{

constexpr int PaperLanterns = 5;    ///< the lanterns' designs
constexpr int EggDesigns = 5;       ///< the eggs' paintings
constexpr int BalloonColours = 5;   ///< the balloons' colours

/**
 * @brief The marzipan pig: sits upright with a four-leaf clover before its belly, a chimney sweep's hat on.
 * @param[in,out] soft   gets the sculpted parts
 * @param[in,out] thin   gets the eyes, the clover's stalk
 * @param[in]     at     its foot
 * @param[in]     yaw    which way it looks (0: +z)
 * @param[in]     scale  1: 0.8 m tall with its hat
 */
void feastPig( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, float yaw, float scale );

/** @brief A tuft of clover on the ground, every one with four leaves (radius: how wide). */
void feastClover( MeshBuilder &thin, Vector3 at, float radius, unsigned seed );

/** @brief A painted egg standing on its thick end (design 0 .. EggDesigns - 1; size: its height). */
void feastEgg( MeshBuilder &mb, Vector3 at, float yaw, float size, int design );

/** @brief A little nest of straw and grass for an egg of that size. */
void feastNest( MeshBuilder &thin, Vector3 at, float size, unsigned seed );

/** @brief The Easter hare, sitting up with an egg in its paws, without its ears (scale 1: 0.62 m to the ears' tips). */
void feastHare( MeshBuilder &soft, MeshBuilder &thin, float scale );

/** @brief One of its ears, from its root at the origin (side -1 or 1). */
void feastHareEar( MeshBuilder &soft, float scale, float side );

/** @return where an ear's root sits on the hare (side -1 or 1) */
Vector3 feastHareEarRoot( float scale, float side );

/** @brief A wicker basket with painted eggs in it (scale 1: 0.36 m wide). */
void feastBasketProp( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, float yaw, float scale );

/**
 * @brief A paper lantern hanging from the origin (its wire's hook), about 0.45 m long.
 * @param[in,out] mb    the builder
 * @param[in]     kind  0 round and orange, 1 a tall blue one with stars, 2 a yellow moon with a face, 3 a red one with
 *                      golden rims, 4 a green and white striped one
 * @param[in]     lit   as it glows from inside (drawn UNLIT); else as paper by day
 */
void feastLantern( MeshBuilder &mb, int kind, bool lit );

/** @return the middle of a lantern's body, below its hook */
constexpr float LanternDrop = 0.27f;

/** @return the colour a lantern glows in */
Color feastLanternGlow( int kind );

/** @brief A shepherd's crook with a hook for a lantern: the hook ends forward (+z) of the foot. */
void feastCrook( MeshBuilder &thin, Vector3 at, float yaw, float height );

/** @return where its lantern hangs */
Vector3 feastCrookHook( Vector3 at, float yaw, float height );

/** @brief A balloon on its string: the string's end is the origin, the balloon's middle `length` above it. */
void feastBalloon( MeshBuilder &mb, int colour, float length );

/** @return a balloon's colour */
Color feastBalloonColour( int i );

/**
 * @brief The birthday cake on its stand: two tiers with icing, strawberries and candles.
 * @param[in,out] soft    gets the cake
 * @param[in,out] thin    gets the candles
 * @param[in]     at      the stand's foot
 * @param[out]    flames  where the candles burn
 */
void feastCake( MeshBuilder &soft, MeshBuilder &thin, Vector3 at, std::vector<Vector3> &flames );

/** @brief A pointed party hat with stripes and a bobble, standing on the origin (radius: of its brim). */
void feastPartyHat( MeshBuilder &mb, Vector3 at, float radius, float height, int colour );

/** @brief A string of small round flags from a to b, in the balloons' colours. */
void feastFlags( MeshBuilder &thin, Vector3 a, Vector3 b, float sag, float size );

}   // namespace evergreen
