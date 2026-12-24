/**
 * @file Characters.h
 * @brief The golfers: names, stats and colours, in a registry that every character file adds to.
 *
 * Adding a character: in any .cpp (e.g. src/Characters_<Name>.cpp), define a function returning a CharacterS and a
 * static CharacterRegistrarS with it. The order field sorts the select screen.
 *
 * @author Rene Weller
 */
#pragma once

#include "Favourite.h"

#include <raylib.h>

#include <string>
#include <vector>

namespace evergreen
{

/** @brief Hair styles (meshes riding on the head). */
enum class HairE : int
{
    NONE = 0,   ///< bald
    BUZZED,     ///< cropped short
    PARTED,     ///< short with a side parting
    LONG,       ///< long, to the shoulders
    BUNS,       ///< two buns
    PONYTAIL    ///< cropped (the female crop) with a ponytail
};

/** @brief What is on the head. */
enum class HeadwearE : int
{
    NONE = 0,   ///< nothing
    CAP,        ///< a baseball cap
    VISOR,      ///< a sun visor (the hair shows on top)
    BOBBLE,     ///< a knitted hat with a bobble
    FLATCAP,    ///< a flat tweed cap
    BUCKET,     ///< a soft bucket hat with a brim all round (rain, sun)
    CAPBACK,    ///< a baseball cap worn backwards
    EARHAT,     ///< album reward (Lindenhain): a knitted hat with squirrel ears and a tufted tip
    SOUWESTER,  ///< album reward (Silbersee): a duck-yellow rain hat, its brim long at the back
    SKIPPER,    ///< album reward (Dünenkamm): a gull-white skipper's cap with a dark peak and a little gull
    WOOLHAT,    ///< album reward (Heidekamp): a soft sheep-wool beanie, a heather sprig pinned to its side
    STRAWHAT,   ///< album reward (Rebenhang): a straw hat, a band of vine leaves and a little bunch of grapes
    EARMUFFS,   ///< fluffy ear muffs on a band over the crown (winter's own over buns and loose long hair)
    POINTED,    ///< a soft pointed cap, its tip flopped to one side with a bobble (Christmas time, xmasDressed())
    ANGLER,     ///< album reward (the page "Am Wasser"): a soft tweed hat, bright flies and a feather in its band
    COUNT,      ///< how many can be chosen
    PARTY = 40  ///< a striped paper cone with a bobble on the crown: on the terrace on the player's birthday only (partyDressed())
};

/** @brief The top. */
enum class TopE : int
{
    POLO = 0,   ///< short sleeves and a collar
    SWEATER,    ///< long sleeves
    VEST,       ///< a sleeveless pullover over a polo
    JACKET      ///< a rain jacket: long sleeves, a zip, a rolled hood at the collar
};

/** @brief Little extras worn (bits, any mix). */
enum AccessoryE : unsigned
{
    ACC_NONE = 0,         ///< none
    ACC_SCARF = 1u,       ///< a striped knitted scarf round the neck, its ends hanging
    ACC_BOWTIE = 2u,      ///< a bow tie at the collar
    ACC_SUNGLASSES = 4u,  ///< sunglasses pushed up on the head (or the cap)
    ACC_BANDANA = 8u,     ///< a neckerchief knotted at the throat
    ACC_EDELWEISS = 16u,  ///< album reward (Almwiese): an edelweiss pin on the chest
    ACC_BLOSSOM = 32u     ///< album reward (Kirschgarten): a cherry-blossom hair clip over the left ear
};

/// The top's patterns (FigureS::m_pattern, OutfitS::m_pattern): 0 plain, 1 stripes, 2 argyle, 3 gingham checks, 4 cable
/// knit, 5 acorns (album reward, Goldbuche).
constexpr int PatternCount = 6;

/** @brief The shape of the painted eyes. */
enum class EyeE : int
{
    OVAL = 0,   ///< tall ovals
    ROUND,      ///< big round buttons
    BEADY       ///< small round beads
};

/** @brief The painted mouth's style. */
enum class MouthE : int
{
    SOFT = 0,   ///< a soft little arc
    WIDE,       ///< a wide, generous one
    CAT,        ///< a ":3" (two little arcs)
    GAP,        ///< a toothy grin with a gap in the front teeth
    BUD         ///< a small rosebud with rosy lips
};

/**
 * @brief A face of its own, all in the same painted style (FigureShaders.h): the eyes, the brows, the mouth, cheeks,
 *        nose and ears, lines of age.
 */
struct FaceS
{
    EyeE   m_eye = EyeE::OVAL;      ///< the eyes' shape
    float  m_lids = 0.0f;           ///< 0..1: sleepy upper lids over the eyes
    bool   m_lashes = false;        ///< lashes at the eyes' outer corners
    float  m_eyeGap = 0.0f;         ///< the eyes further apart (+) or closer (-) (rad)
    float  m_browThick = 1.0f;      ///< the brows' thickness
    float  m_browArch = 0.0f;       ///< arched up in the middle (+) or straight
    float  m_browTilt = 0.0f;       ///< the outer ends up (+) or down (-)
    float  m_browLen = 1.0f;        ///< the brows' length
    float  m_browY = 0.0f;          ///< the brows higher (+) over the eyes (rad)
    Color  m_brow = { 0, 0, 0, 0 }; ///< the brows' colour (alpha 0: from the hair)
    MouthE m_mouth = MouthE::SOFT;  ///< the mouth's style
    float  m_mouthW = 1.0f;         ///< the mouth's width
    float  m_smile = 0.4f;          ///< the smile at rest (-1 .. 1)
    float  m_grin = 0.0f;           ///< the mouth a little open at rest (0..1; the teeth show)
    bool   m_dimples = false;       ///< dimples by the mouth when smiling
    float  m_blush = 1.0f;          ///< the rosy cheeks' strength
    float  m_wrinkles = 0.0f;       ///< 0..1: laugh lines and crow's feet
    float  m_nose = 1.0f;           ///< the button nose's size
    float  m_noseLong = 1.0f;       ///< the nose's length out of the face
    float  m_ears = 1.0f;           ///< the ears' size
};

/** @brief Little habits and moves of a character (Golfer: idle at address, birdie celebration, "oh well"). */
enum class HabitE : int
{
    NONE = 0,     ///< none
    TUG_HAT,      ///< tugs the hat down at the brim
    GLASSES,      ///< pushes the glasses up the nose
    BOUNCE,       ///< bounces on the toes
    BEARD,        ///< strokes the beard
    TUCK_HAIR,    ///< tucks the hair behind the ear
    NECK_ROLL,    ///< rolls the neck and the shoulders
    PAT_TUMMY,    ///< pats the tummy
    WIND_FINGER   ///< holds a finger up to the wind
};

/** @brief A birdie (or better) celebration. */
enum class CelebrateE : int
{
    HOP = 0,      ///< three hops, arms up (the shared one)
    WOBBLE,       ///< a happy belly-wobble dance, the club up high
    TWIRL,        ///< a twirl on the spot
    BOW,          ///< a deep, courteous bow
    HEEL_CLICK,   ///< a jump with a heel click
    STEP_DANCE,   ///< a little side-step dance
    LEAP,         ///< a leap with a fist pump
    LAUGH,        ///< both fists up, a big belly laugh
    CHAMPION      ///< the club held up over the head with both hands
};

/** @brief A sweet "oh well" after a bad shot. */
enum class OhWellE : int
{
    SHRUG = 0,    ///< the shared shrug
    SIGH,         ///< a big, slow, belly-deep sigh
    CHEEK,        ///< a hand to the cheek, the head tilted
    GLASSES,      ///< pushes the glasses up, a wise little nod
    KICK,         ///< kicks at the turf
    HEAD_SHAKE,   ///< shakes the head with a smile, a hand on the heart
    PUFF,         ///< puffs the cheeks, the head back
    NECK_RUB,     ///< rubs the back of the neck, a sheepish grin
    HANDS_HIPS    ///< a hand on the hip, a wry shake of the head
};

/** @brief The legs. */
enum class LegwearE : int
{
    TROUSERS = 0,   ///< long trousers
    SHORTS,         ///< above the knee, with socks
    SKIRT,          ///< a flared skirt, with socks
    PLUSFOURS       ///< knee breeches with long socks
};

/**
 * @brief How a golfer looks: a round toy figure (FigureBody.h) on the shared skeleton, its joints moved to these
 *        proportions ("length" factors on the skeleton's bones, "girth" across), and the outfit.
 */
struct FigureS
{
    float     m_head = 1.0f;      ///< the head's size (1: a ball of 0.2 m radius)
    float     m_hands = 1.0f;     ///< the mittens' size
    float     m_feet = 0.9f;      ///< the shoes' size
    float     m_legs = 0.46f;     ///< the legs' length (on the skeleton's)
    float     m_arms = 0.76f;     ///< the arms' length
    float     m_torso = 0.68f;    ///< the spine's length
    float     m_build = 1.0f;     ///< the torso's and limbs' girth (round > 1)
    float     m_belly = 0.0f;     ///< 0..1: a round tummy
    HairE     m_hair = HairE::PARTED;            ///< hair style
    float     m_beard = 0.0f;                    ///< a beard: 0 none .. 1 a full one from ear to ear
    Color     m_hairColor = { 92, 62, 40, 255 };  ///< hair, brows, beard
    HeadwearE m_headwear = HeadwearE::CAP;       ///< on the head
    Color     m_headwear2 = { 250, 250, 250, 255 }; ///< second colour of the headwear (bobble, peak, band)
    TopE      m_top = TopE::POLO;                ///< the top
    int       m_pattern = 0;                     ///< the top's pattern: 0 plain, 1 stripes, 2 argyle, 3 gingham, 4 cable knit, 5 acorns
    Color     m_top2 = { 250, 250, 250, 255 };    ///< the second colour of the top (collar, stripes, the polo under a vest)
    LegwearE  m_legwear = LegwearE::TROUSERS;    ///< the legs
    Color     m_socks = { 250, 250, 250, 255 };   ///< socks (with shorts, a skirt, plus fours)
    Color     m_glove = { 252, 252, 248, 255 };   ///< the glove on the lead hand
    Color     m_iris = { 92, 64, 40, 255 };       ///< the eyes
    bool      m_glasses = false;                 ///< round glasses
    bool      m_freckles = false;                ///< freckles on the cheeks
    float     m_eyes = 1.0f;                     ///< the eyes' size
    FaceS     m_face;                            ///< the face's own features
    unsigned  m_accessories = ACC_NONE;          ///< AccessoryE bits
    Color     m_accessory = { 200, 60, 56, 255 };   ///< the accessories' colour (scarf, bow tie, neckerchief, sunglasses' frame)
    Color     m_accessory2 = { 250, 246, 236, 255 }; ///< ... their second colour (the scarf's stripes, the bandana's dots)
    Color     m_bag = { 60, 90, 140, 255 };        ///< the golf bag
    Color     m_bag2 = { 240, 236, 226, 255 };     ///< ... its trim, pocket and strap
    Color     m_towel = { 250, 250, 246, 255 };    ///< the little towel on the bag, the tee peg
    Color     m_mittens = { 0, 0, 0, 0 };          ///< knitted mittens on both hands (alpha 0: none; winter, seasonDressed())
    bool      m_warm = false;                      ///< dressed for the cold: long sleeves under a polo or a vest, tights
                                                   ///< under shorts and a skirt (winter, seasonDressed())
};

/**
 * @brief One outfit of a character: what changes between outfits (the colours, the garments, the headwear, the
 *        accessories). The proportions, the hair and the face stay.
 */
struct OutfitS
{
    std::string m_nameDe;                          ///< shown name (German)
    std::string m_nameEn;                          ///< ... (English)
    Color       m_shirt = { 70, 130, 200, 255 };     ///< the top
    Color       m_trousers = { 230, 225, 210, 255 }; ///< trousers, shorts, skirt
    Color       m_cap = { 240, 240, 240, 255 };      ///< the headwear
    Color       m_shoes = { 245, 245, 245, 255 };    ///< shoes
    HeadwearE   m_headwear = HeadwearE::CAP;       ///< on the head
    Color       m_headwear2 = { 250, 250, 250, 255 }; ///< its second colour
    TopE        m_top = TopE::POLO;                ///< the top's kind
    int         m_pattern = 0;                     ///< 0 plain, 1 stripes, 2 argyle, 3 gingham checks, 4 cable knit, 5 acorns
    int         m_reward = -1;                     ///< an album reward's outfit (AlbumRewardE, CritterAlbum.h), else -1
    Color       m_top2 = { 250, 250, 250, 255 };    ///< the top's second colour
    LegwearE    m_legwear = LegwearE::TROUSERS;    ///< the legs
    Color       m_socks = { 250, 250, 250, 255 };   ///< socks
    Color       m_glove = { 252, 252, 248, 255 };   ///< the glove
    unsigned    m_accessories = ACC_NONE;          ///< AccessoryE bits
    Color       m_accessory = { 200, 60, 56, 255 };   ///< the accessories' colour
    Color       m_accessory2 = { 250, 246, 236, 255 }; ///< ... their second colour
};

/** @brief How a character swings and moves: small touches on the shared swing, the habits. */
struct StyleS
{
    float      m_tempo = 1.0f;       ///< the waggle's and the habits' tempo (> 1 brisk)
    float      m_backswing = 1.0f;   ///< the backswing's length (0.85 short .. 1.08 long)
    float      m_finish = 1.0f;      ///< the finish's height (0.7 low and wrapped .. 1.1 high)
    HabitE     m_habit = HabitE::NONE;            ///< the idle habit at address
    CelebrateE m_celebrate = CelebrateE::HOP;     ///< the birdie celebration
    OhWellE    m_ohWell = OhWellE::SHRUG;         ///< the "oh well"
};

/** @brief A golfer. */
struct CharacterS
{
    std::string m_id;                        ///< short id (settings, unlocks)
    std::string m_name;                      ///< shown name (the same in both languages)
    std::string m_blurbDe;                   ///< a line about them (German)
    std::string m_blurbEn;                   ///< ... (English)
    int         m_order = 0;                 ///< sorts the registry
    bool        m_female = false;            ///< which body
    float       m_power = 0.5f;              ///< 0..1: distance (0.5 average: the driver carries 230 m)
    float       m_accuracy = 0.5f;           ///< 0..1: the meter's window
    float       m_spin = 0.5f;               ///< 0..1: how much spin the impact point gives
    float       m_putting = 0.5f;            ///< 0..1: the putting window
    FavouriteE  m_favourite = FavouriteE::NONE;      ///< the shot of its own (Favourite.h)
    Color       m_shirt = { 70, 130, 200, 255 };     ///< shirt
    Color       m_trousers = { 230, 225, 210, 255 }; ///< trousers
    Color       m_cap = { 240, 240, 240, 255 };      ///< cap
    Color       m_shoes = { 245, 245, 245, 255 };    ///< shoes
    Color       m_skin = { 224, 178, 140, 255 };     ///< skin
    FigureS     m_figure;                            ///< proportions, hair, outfit
    StyleS      m_style;                             ///< swing touches and habits
    int         m_outfit = 0;                        ///< which outfit it wears (0: its first)
    unsigned    m_rev = 0;                           ///< the look's revision: a custom golfer changed in the editor is
                                                     ///< built anew (Golfer's figure cache)
    bool        m_custom = false;                    ///< made in the editor (CharacterEditor.h), not built in
    std::vector<OutfitS> m_outfits;                  ///< its outfits (the first is the one in the fields above)
};

/** @brief Registers a character from a static object. */
struct CharacterRegistrarS
{
    /**
     * @brief Registers.
     * @param[in] make  builds the character
     */
    explicit CharacterRegistrarS( CharacterS ( *make )() );
};

/** @return how many characters there are: the built-in ones, then the custom golfers (setCustomCharacters()) */
int characterCount();

/** @return how many built-in characters there are (the custom golfers follow them in the registry) */
int builtinCharacterCount();

/**
 * @brief Puts the custom golfers into the registry after the built-in ones (index builtinCharacterCount() + k for the
 *        k-th). Their outfit choice is kept by id.
 * @param[in] custom  the custom golfers (ids "custom0" ...)
 */
void setCustomCharacters( const std::vector<CharacterS> &custom );

/**
 * @param[in] c  a character (registry index, clamped)
 * @return its own outfits (without the album rewards' outfits that follow them)
 */
int baseOutfitCount( int c );

/**
 * @param[in] c       a character (registry index)
 * @param[in] outfit  one of its outfits
 * @return the album reward the outfit shows (AlbumRewardE), or -1 for one of its own
 */
int outfitReward( int c, int outfit );

/**
 * @param[in] c       a character (registry index)
 * @param[in] outfit  one of its outfits
 * @return it may be worn: its own, or an album reward that is open (albumRewardOpen())
 */
bool outfitAvailable( int c, int outfit );

/**
 * @param[in] c     a character (registry index)
 * @param[in] from  the outfit now
 * @param[in] d     -1, 0 (= +1), +1
 * @return the next outfit that may be worn in that direction
 */
int nextOutfit( int c, int from, int d );

/**
 * @brief Dresses an outfit in an album reward: its piece put on (a hat, the acorn jumper, a pin, a clip).
 * @param[in,out] o       the outfit
 * @param[in]     reward  AlbumRewardE (CritterAlbum.h)
 */
void wearReward( OutfitS &o, int reward );

/**
 * @param[in] i  0 .. characterCount() - 1 (clamped)
 * @return the character
 */
const CharacterS &character( int i );

/** @return the average golfer, for the checks */
CharacterS averageCharacter();

/**
 * @param[in] c  a character (registry index, clamped)
 * @return how many outfits it has (at least 1)
 */
int outfitCount( int c );

/**
 * @param[in] c       a character (registry index)
 * @param[in] outfit  0 .. outfitCount( c ) - 1
 * @param[in] german  the German name, else the English one
 * @return the outfit's shown name
 */
const std::string &outfitName( int c, int outfit, bool german );

/**
 * @brief Picks the outfit character( c ) wears from now on (the registry keeps one per character).
 * @param[in] c       a character (registry index)
 * @param[in] outfit  0 .. outfitCount( c ) - 1 (clamped)
 */
void setCharacterOutfit( int c, int outfit );

/**
 * @param[in] c  a character (registry index)
 * @return the outfit it wears
 */
int characterOutfit( int c );

/**
 * @brief The outfit a hot-seat player wears: player 1 the character's own (characterOutfit()); a later player their
 *        wish, or by default the next outfit when an earlier player has the same character (so two Miras differ).
 * @param[in] chars  each player's character
 * @param[in] wish   each player's outfit wish (-1 automatic; player 1's is ignored)
 * @param[in] p      the player 0..3
 * @return the outfit
 */
int playerOutfit( const int chars[4], const int wish[4], int p );

/**
 * @param[in] base    a character
 * @param[in] outfit  one of its outfits (clamped)
 * @return the character in that outfit
 */
CharacterS dressed( const CharacterS &base, int outfit );

/**
 * @param[in] c  a character
 * @return its current clothes as an outfit (named as its first)
 */
OutfitS outfitOf( const CharacterS &c );

}   // namespace evergreen
