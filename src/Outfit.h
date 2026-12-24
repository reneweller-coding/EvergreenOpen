/**
 * @file Outfit.h
 * @brief What the golfers wear on their round heads and carry: caps (forwards and backwards), visors, bobble hats,
 *        flat caps, bucket hats, ear muffs, round glasses, sunglasses pushed up on the head; the season's dress over the
 *        outfit (seasonDressed()); and the gear beside them: the golf
 *        bag with its club heads in knitted covers and a little towel, the tee peg. The headwear is built into the
 *        figure's skinned mesh on the head bone, fitted to the head's ball and the hair on it; the gear is rigid.
 * @author Rene Weller
 */
#pragma once

#include "Characters.h"
#include "FigureMesh.h"

namespace evergreen
{

/**
 * @brief Adds the headwear.
 * @param[in,out] sb        the builder
 * @param[in]     h         the head (with the hair's scale)
 * @param[in]     bone      the head bone
 * @param[in]     kind      what
 * @param[in]     main      its colour
 * @param[in]     second    the peak's, the band's, the bobble's colour
 * @param[in]     sway      a free bone the bobble hangs on (it sways; < 0: on the head bone)
 * @param[out]    swayRoot  where the bobble sits on the hat (rest space; set only for a bobble)
 * @return true if a bobble was put on the sway bone
 */
bool addHeadwear( fig::SkinMeshBuilder &sb, const HeadBallS &h, int bone, HeadwearE kind, Color main, Color second, int sway = -1,
                  Vector3 *swayRoot = nullptr );

/**
 * @brief Adds round glasses in front of the painted eyes, the temples to the ears.
 * @param[in,out] sb    the builder
 * @param[in]     h     the head
 * @param[in]     bone  the head bone
 */
void addGlasses( fig::SkinMeshBuilder &sb, const HeadBallS &h, int bone );

/**
 * @brief Adds sunglasses pushed up onto the head (over the hair, or on the cap's front).
 * @param[in,out] sb     the builder
 * @param[in]     h      the head (with the hair's scale)
 * @param[in]     bone   the head bone
 * @param[in]     frame  the frame's colour
 * @param[in]     kind   the headwear under them
 */
void addSunglasses( fig::SkinMeshBuilder &sb, const HeadBallS &h, int bone, Color frame, HeadwearE kind );

/**
 * @brief Dresses a golfer for the season over the chosen outfit. Winter: a knitted set in the character's own colours
 *        (a bobble hat, or ear muffs over buns, a visor's band or loose long hair; warm hats stay), a scarf, mittens,
 *        long sleeves under a polo or a vest, tights under shorts and a skirt. Autumn: a light zipped jacket instead of
 *        a polo. Spring and summer: as chosen.
 * @param[in] c       the golfer as chosen
 * @param[in] season  SeasonE as a number (0 spring .. 3 winter; anything else: as chosen)
 * @return the golfer as dressed
 */
CharacterS seasonDressed( const CharacterS &c, int season );

/**
 * @brief Christmas time (Xmas.h): a pointed cap with a bobble instead of the headwear, red, or fir green where red would
 *        drown in the top or the hair. Worn over seasonDressed()'s dress.
 * @param[in] c  the golfer as dressed for the season
 * @return ... with the cap
 */
CharacterS xmasDressed( const CharacterS &c );

/**
 * @brief The player's birthday (Feasts.h): a paper party hat instead of the headwear, its colour apart from the top and the hair.
 * @param[in] c  the golfer as dressed for the season
 * @return ... with the hat
 */
CharacterS partyDressed( const CharacterS &c );

/**
 * @brief Builds the golf bag: a round bag on a foot, a coloured band and pocket, a strap, three club heads in knitted
 *        covers with bobbles, two irons, a little towel hanging from a ring. Stands at the origin, upright (it is
 *        leaned when drawn), its opening up.
 * @param[in] bag    the bag's colour
 * @param[in] trim   the band's, the pocket's and the strap's
 * @param[in] towel  the towel's (and the covers' second colour)
 * @return the mesh (uploaded)
 */
Mesh buildGolfBag( Color bag, Color trim, Color towel );

/**
 * @brief Builds a wooden tee peg: the cup at the origin's height, the point down.
 * @param[in] c  its colour
 * @return the mesh (uploaded)
 */
Mesh buildTeePeg( Color c );

}   // namespace evergreen
