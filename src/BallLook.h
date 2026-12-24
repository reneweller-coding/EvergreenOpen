/**
 * @file BallLook.h
 * @brief The ball's looks (PLAN_0.5 1D): colours and patterns (the white classic, four pastels, a ladybird, a
 *        strawberry, a tennis ball, a snowball) and trails (none, the soft white one, blossoms, leaves, little stars,
 *        soap bubbles, the album's golden trail). Pure looks: chosen per player in the play setup, kept in the
 *        settings (ball0..3, trail0..3); a few free, the rest opened by the album's course pages (ballPageDone(): the
 *        sticker book's stickerPageComplete()) or by "Alles freigeschaltet".
 *
 * Readability: every look is checked against the ground it lies on (ballReadable(), sim suite "joys"); where a look
 * and a ground are too close (a white ball in the snow, a lemon one in a bunker) a soft halo of the opposite
 * lightness is drawn round the ball (ballHalo()).
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Renderer.h"
#include "Season.h"
#include "Surface.h"

#include <vector>

namespace evergreen
{

enum class ThemeE : int;

/** @brief The ball's colours and patterns. */
enum class BallLookE : int
{
    CLASSIC = 0,   ///< white (the default)
    ROSE,          ///< pastel pink (PINK is a raylib colour)
    SKY,           ///< pastel sky blue
    LEMON,         ///< pastel lemon
    LILAC,         ///< pastel lilac
    LADYBIRD,      ///< red with black dots and a little black head (Lindenhain's page)
    STRAWBERRY,    ///< red with golden seeds and a green leaf cap (Kirschgarten's page)
    TENNIS,        ///< felt yellow-green with the white seam (Dünenkamm's page)
    SNOWBALL,      ///< a lumpy snowball (Almwiese's page, or any winter round)
    GLOW,          ///< the glow ball: pale green, shines in the dark (free)
    CANDY_CANE,    ///< red and white swirls, peppermint (Christmas time's present, Xmas.h: kept for good)
    BAUBLE,        ///< a red Christmas bauble with a golden band and cap (the page "Weihnachten")
    EASTER_EGG = 12,   ///< painted bands, zigzags and dots (twelve Easter eggs in the basket, Feasts.h)
    LAMPION = 13,      ///< a round paper lantern with its ribs (a hole at the lantern festival)
    KOI = 14,      ///< a white koi with orange patches, a few ink spots, two eyes (the page "Am Wasser")
    MASTER_GOLD = 15,   ///< brushed gold with a laurel wreath and a star (the page "Meisterlöcher")
    COUNT          ///< how many
};

/** @brief The trail behind the ball in flight. */
enum class BallTrailE : int
{
    NONE = 0,   ///< none
    SOFT,       ///< the soft white ribbon (the default)
    BLOSSOM,    ///< blossom petals (Rebenhang's page)
    LEAVES,     ///< little leaves (Goldbuche's page)
    STARS,      ///< twinkling little stars (Heidekamp's page)
    BUBBLES,    ///< soap bubbles (Silbersee's page)
    GOLDEN,     ///< the golden ribbon (the album's reward for every animal)
    XMAS_STARS, ///< golden four-pointed Christmas stars, sinking slowly (Christmas time's present)
    SNOWFLAKES, ///< six-armed snowflakes, drifting down (the page "Weihnachten")
    SPARKS = 9, ///< golden sparks that glow and go out (a hole at New Year's Eve)
    RIBBON = 10,///< a satin ribbon of two strands that wind about each other (ten favourite shots, Favourite.h)
    COUNT       ///< how many
};

/** @return a look's name (DE/EN by the language) */
const char *ballLookName( int look );

/** @return a trail's name */
const char *ballTrailName( int trail );

/** @return the look exists (a number kept for another branch does not) */
bool ballLookThere( int look );

/**
 * @brief Whether a look may be chosen.
 * @param[in] look  BallLookE
 * @param[in] s     the settings (their "Alles freigeschaltet" and the season wished for)
 * @return it is open
 */
bool ballLookOpen( int look, const SettingsS &s );

/** @return the trail may be chosen (as ballLookOpen()) */
bool ballTrailOpen( int trail, const SettingsS &s );

/** @return how a locked look or trail is opened (a hint for the setup's row), "" for an open one */
const char *ballLockHint( bool trail, int which );

/**
 * @brief The sticker book's page that opens a look's or trail's reward is full (stickerPageComplete(): a course page,
 *        every animal of its landscape; a reward without a page, the golden trail, asks albumRewardEarned()).
 * @param[in] page  AlbumRewardE
 * @return the page is done
 */
bool ballPageDone( int page );

/** @return a player's look as chosen (settings ball0..3; a locked one gives the classic) */
int ballLookOf( const SettingsS &s, int player );

/** @return a player's trail as chosen (settings trail0..3; the soft one with the album's golden trail switched on gives the golden one) */
int ballTrailOf( const SettingsS &s, int player );

/**
 * @brief Steps a player's look to the next open one.
 * @param[in,out] s       the settings
 * @param[in]     player  0..3
 * @param[in]     dir     +1 / -1
 */
void ballCycleLook( SettingsS &s, int player, int dir );

/** @brief Steps a player's trail to the next open one (as ballCycleLook()). */
void ballCycleTrail( SettingsS &s, int player, int dir );

/** @brief A look or a trail was picked in the menu (the game plays BALL_PICK). */
void ballPickNote();

/** @return a pick was noted since the last call (and forgets it) */
bool ballPickTake();

/** @return a look's main colours (the share of the ball they cover: sorted, the largest first; for the checks) */
std::vector<Color> ballLookColours( int look );

/**
 * @brief The grounds a ball may lie on, as they look on the screen (a few for a surface: shade and sun, the
 *        landscape's rough, leaves, snow).
 * @param[in] s       the surface
 * @param[in] season  the season shown
 * @param[in] theme   the landscape
 * @return the colours
 */
std::vector<Color> ballGroundColours( SurfaceE s, SeasonE season, ThemeE theme );

/**
 * @brief Whether a colour stands out from a ground: lightness contrast (WCAG ratio) or a clear difference of hue
 *        (CIELAB distance).
 * @param[in] ball    the ball's colour
 * @param[in] ground  the ground's
 * @return it reads
 */
bool ballReadable( Color ball, Color ground );

/**
 * @brief The halo for a look on a surface: none where the look reads on every ground of the surface, else a soft ring
 *        of the opposite lightness.
 * @param[in]  look    BallLookE
 * @param[in]  s       the surface
 * @param[in]  season  the season
 * @param[in]  theme   the landscape
 * @param[out] halo    the ring's colour
 * @return a halo is needed
 */
bool ballHalo( int look, SurfaceE s, SeasonE season, ThemeE theme, Color &halo );

constexpr float EdgeWidest = 0.4f;   ///< the widest edge (ballDrawEdge()), in the ball's radius

/** @brief Builds the balls' meshes (the GPU is there). */
void ballLooksInit();

/** @brief Frees them. */
void ballLooksRelease();

/**
 * @brief Draws a ball in a look.
 * @param[in,out] r      the renderer
 * @param[in]     look   BallLookE
 * @param[in]     at     its centre
 * @param[in]     scale  drawn larger (with the distance, so it can be followed)
 * @param[in]     spin   turned (its roll; identity: as made)
 */
void ballDraw( Renderer &r, int look, Vector3 at, float scale, const Matrix &spin );

/**
 * @brief The fine dark edge of a light ball on mown grass in the sun. There, above all against it, the grass is as light as the
 *        ball's shaded side (in the picture often fewer than twelve steps of lightness apart, on every course): only the
 *        colour sets them apart, and that is little on a ball five pixels wide.
 * @param[in]  look  index into BallLookE
 * @param[in]  s     the ground it rolls or lies on
 * @param[out] edge  the edge's colour
 * @return it gets one
 */
bool ballEdge( int look, SurfaceE s, Color &edge );

/**
 * @brief Draws the halo (ballHalo()): a ring of the halo's colour round the ball's outline.
 * @param[in,out] r      the renderer
 * @param[in]     at     the ball's centre
 * @param[in]     scale  as the ball is drawn
 * @param[in]     rim    the ring's colour
 */
void ballDrawRim( Renderer &r, Vector3 at, float scale, Color rim );

/**
 * @brief Draws the edge (ballEdge()): a flat ring facing the camera, a little before the ball, so that the ground does not
 *        cut its lower half off.
 * @param[in,out] r      the renderer
 * @param[in]     cam    the camera
 * @param[in]     at     the ball's centre
 * @param[in]     scale  as the ball is drawn
 * @param[in]     edge   the ring's colour
 * @param[in]     wide   how wide it is: 0 nothing .. 1 the widest (EdgeWidest of the ball's radius)
 */
void ballDrawEdge( Renderer &r, const Camera3D &cam, Vector3 at, float scale, Color edge, float wide );

/**
 * @brief The player's ball rolls: its turning follows the way it went (pattern balls show it). Call once a frame with
 *        the ball's place.
 * @param[in] at  the ball's centre
 * @return the turning to draw it with
 */
Matrix ballRoll( Vector3 at );

/**
 * @brief The ribbon of a trail (the soft and the golden; the others draw a fainter one under their particles).
 * @param[in]  trail  BallTrailE
 * @param[out] color  its colour
 * @param[out] width  its width (m)
 * @param[out] grow   its widening with the distance
 * @return a ribbon is drawn
 */
bool ballTrailRibbon( int trail, Color &color, float &width, float &grow );

}   // namespace evergreen
