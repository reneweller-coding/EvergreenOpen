/**
 * @file Audio.h
 * @brief The sound: a small event API (play a SoundE), the ambience, the music (generated pieces streamed from
 *        the OGG files in assets/music, the synthesized score as the fallback) and the spoken lines (src/Voice.h), mixed in one
 *        audio callback.
 *
 * Adding a sound: append to SoundE (before COUNT), give it a recipe in Sfx.cpp's renderSfx() and a name in soundName(),
 * call play() where it happens. The sound is built when it is asked for; music pieces in Music.cpp, ambience in
 * Ambience.cpp (see docs/ARCHITECTURE.md, "Sound").
 *
 * @author Rene Weller
 */
#pragma once

#include "Clubs.h"
#include "Course.h"
#include "Surface.h"

#include <string>
#include <vector>

namespace evergreen
{

/** @brief The game's sound events. */
enum class SoundE : int
{
    SWING = 0,     ///< the club's whoosh
    HIT_WOOD,      ///< a driver or wood strikes the ball
    HIT_IRON,      ///< an iron or wedge
    HIT_PUTT,      ///< a putt's tock
    PERFECT,       ///< a perfect strike's chime
    BOUNCE,        ///< the ball lands on grass
    BOUNCE_HARD,   ///< on the path
    SAND,          ///< into a bunker
    SPLASH,        ///< into the water
    LEAVES,        ///< through a tree's crown
    TRUNK,         ///< off a trunk
    FLAGSTICK,     ///< off the flagstick
    CUP,           ///< drops into the cup
    LIP_OUT,       ///< over the lip
    METER,         ///< the meter's click
    MENU_MOVE,     ///< a menu step
    MENU_SELECT,   ///< a menu choice
    CHEER,         ///< friendly applause
    AWW,           ///< a soft, sympathetic sigh (never mocking)
    CHIRP,         ///< a small bird's chirp
    QUACK,         ///< a duck's quack
    PLOP,          ///< a frog or fish into the water
    SQUEAK,        ///< a squirrel's or mole's squeak
    // ---- added by the sound pass (the entries above keep their values) ----
    HIT_WEDGE,       ///< a wedge: a soft thump
    HIT_SAND,        ///< a bunker blast: club, sand splash
    BOUNCE_GREEN,    ///< the ball on the green: a soft bounce
    BOUNCE_ROUGH,    ///< into the rough: a rustle
    ROLL,            ///< the ball rolling (a short stretch; see setRoll() for the continuous one)
    METER_CONFIRM,   ///< the soft confirm of a meter click (strength 0..1 steps the pitch of METER)
    MENU_BACK,       ///< a step back in a menu
    TOAST,           ///< a notice, an unlock, an achievement
    APPLAUSE_S,      ///< a small gallery's polite clapping
    APPLAUSE_M,      ///< a few more hands
    APPLAUSE_L,      ///< a happy gallery
    OOH,             ///< the gallery's sympathetic "ooh" for a near miss
    JINGLE_PAR,      ///< a par: a small chime and polite applause
    JINGLE_BIRDIE,   ///< a birdie
    JINGLE_EAGLE,    ///< an eagle or better
    JINGLE_ACE,      ///< a hole in one
    MOTIF_BOGEY,     ///< a bogey: a soft, kind "aw" motif
    STING_HOLE,      ///< a new hole's little chime
    STING_UNLOCK,    ///< something unlocked
    FANFARE_ROUND,   ///< the round is won
    // ---- 0.5: the companions, the clubhouse, the sticker album, the photo mode, minigolf and the little events ----
    DOG_BARK,          ///< the dachshund: one soft "wuff" (sometimes two); the tip on "easy", a greeting
    DOG_YIP,           ///< the dachshund (or a puppy): one to three short happy yips; a good shot, fetching the ball
    DOG_WHINE,         ///< the dachshund: a happy whine; petted, comforting after a bad hole
    BADGER_HUFF,       ///< the badger: two or three huffs with a little grunt (its bark, its joy)
    FOX_YIP,           ///< the fox cub: one or two squeaky yips
    HEDGEHOG_SNIFF,    ///< the hedgehog: a quick run of sniffs (curious, sniffing the wind)
    HEDGEHOG_HUFF,     ///< the hedgehog: a few soft puffs and snorts (its "bark", its joy)
    DUCK_QUACK,        ///< the duck companion: one to three quacks
    SHEEP_BLEAT,       ///< the sheep companion: a near, soft "baa" (the heath's far flock uses the same voice)
    PET_HAPPY,         ///< petting: a stroke of fur and a little happy wiggle (play the animal's own happy call with it)
    STICKER_PEEL,      ///< a sticker peeled off its sheet
    STICKER_STICK,     ///< a sticker pressed onto the album's page
    PAGE_TURN,         ///< an album or a scorecard page turned
    PHOTO_SHUTTER,     ///< the photo mode: an instant camera's click and its motor pushing the print out
    PHOTO_PIN,         ///< a photo or a note pinned to the clubhouse's cork board
    BALL_PICK,         ///< choosing a ball colour or a trail: a soft round blip
    MINI_RAIL,         ///< minigolf: the ball off a wooden rail (strength: how hard)
    MINI_WINDMILL,     ///< minigolf: a windmill's sail sweeping past, its axle creaking
    MINI_CUP,          ///< minigolf: the ball into the cup in the felt
    MINI_BRIDGE,       ///< minigolf: the ball rolling over the little wooden bridge (strength: speed)
    FROG_JUMP,         ///< a hole-out moment: a frog's croak and its plop into the pond
    VILLAGE_BELL,      ///< a hole-out moment on Rebenhang: the village church bell's ding down the valley
    SQUIRREL_CHITTER,  ///< the squirrel stealing (and bringing back) the ball: a cheeky chitter
    SLEIGH_BELLS,      ///< Christmas time's hole-out moment: small harness bells shaken twice, softly
    SNOW_BUMP,         ///< the ball into a snowman: a muffled crunch (strength)
    PARCEL_BUMP,       ///< the ball off a present: a soft cardboard knock (strength)
    FIREWORK_RISE,     ///< a rocket far off: an airy, falling-away whistle, very soft
    FIREWORK_BURST,    ///< it opens: a soft far puff and a shimmer of sparks, never a bang
    EGG_FOUND,         ///< an Easter egg into the basket: three quick marimba notes up
    TUSCH,             ///< the birthday's little flourish: three pickups and a chord
    // ---- 0.8: the strike's layers (Impact.h) ----
    IMPACT_THUMP,      ///< a clean strike's body: a short deep push under the club's own sound
    IMPACT_SNAP,       ///< ... and the ball's crack leaving the face
    HIT_THIN,          ///< a thin one: the club's edge, a hard clack that rings on in the shaft
    HIT_FAT,           ///< a fat one: the ground first, a dull thud and torn turf
    PUTT_PURE,         ///< a putt from the middle: a warm wooden tone after the tock
    HOLE_GLOW,         ///< holed: a low soft swell and three rising glints over the cup's plunk
    COUNT          ///< how many
};

/** @brief Background music. */
enum class MusicE : int
{
    NONE = 0,   ///< silence
    TITLE,      ///< the menu's gentle tune
    ROUND,      ///< the light piece of the course's theme (see setScene()), for between the holes and the scorecard
    ROUND_SOFT, ///< the same, very quiet and a little darker, for under the play (a gentle bed, never over the swing)
    RESULTS     ///< the round's scorecard (the generated results piece; without it the course's piece)
};

/**
 * @param[in] cue  0..musicCueCount()-1
 * @return the name of a generated piece of music: assets/music/<name>.ogg (title, parkland ... orchard, results, fanfare)
 */
const char *musicCueName( int cue );

/** @return how many generated pieces the game knows */
int musicCueCount();

/**
 * @brief Reads an OGG Vorbis file of the assets whole (through raylib's LoadFileData, so also from an Android APK).
 * @param[in]  path      relative to the assets folder, e.g. "music/title.ogg"
 * @param[out] left      the left channel at the file's rate (a mono file: its only channel)
 * @param[out] right     the right channel (a mono file: the same)
 * @param[out] rate      the file's sample rate
 * @param[out] channels  the file's channels
 * @return false when the file is missing or no Vorbis
 */
bool loadOgg( const std::string &path, std::vector<float> &left, std::vector<float> &right, int &rate, int &channels );

/** @brief The game's sound. */
class Audio
{
public:
    /**
     * @brief Opens the audio device and starts the stream.
     * @return false without a device (the game runs silent)
     */
    bool init();

    /** @brief Stops it. */
    void shutdown();

    /**
     * @brief Starts the engine without a sound device, for tests: the mix is pulled with pull().
     * @return true
     */
    bool initOffline();

    /**
     * @brief Pulls a block of the mix (only after initOffline()); this is what the audio device's callback does.
     * @param[out] interleaved  frames * 2 floats, left and right
     * @param[in]  frames       how many
     */
    void pull( float *interleaved, unsigned frames );

    /**
     * @brief Plays an event.
     * @param[in] s         the sound
     * @param[in] strength  0..1 (loudness, brightness)
     */
    void play( SoundE s, float strength = 1.0f );

    /**
     * @brief The course's ambience.
     * @param[in] birds  0..1 birdsong
     * @param[in] wind   0..1 a breeze in the trees
     * @param[in] water  0..1 water nearby
     */
    void setAmbience( float birds, float wind, float water );

    /**
     * @brief The course's soundscape: which birds, which water, which wind. Call it when a hole is loaded.
     * @param[in] theme   the landscape (ThemeE)
     * @param[in] mood    the light (MoodE): dawn chorus, midday bees, crickets and an owl in the evening
     * @param[in] wind    0..1 the hole's wind (leaves, gusts)
     * @param[in] pond    0..1 how near ponds (or the sea on a links) are: lapping water
     * @param[in] stream  0..1 how near a stream is: a brook's babble
     */
    void setScene( ThemeE theme, MoodE mood, float wind, float pond, float stream );

    /**
     * @brief The weather's sound (call it every frame; the levels glide): rain patter, quieter birds, livelier wind.
     * @param[in] rain     0..1 how hard it rains
     * @param[in] drizzle  a fine drizzle rather than a shower
     * @param[in] breeze   0..1 breezy weather
     * @param[in] rainbow  0..1 a rainbow shows (the birds return)
     */
    void setWeather( float rain, bool drizzle, float breeze, float rainbow );

    /**
     * @brief The ball rolling (call it every frame while the ball moves; 0 stops it).
     * @param[in] speed  0..1 (0 at rest, 1 about 12 m/s)
     * @param[in] lie    the ground under the ball
     */
    void setRoll( float speed, SurfaceE lie );

    /**
     * @brief The club meeting the ball.
     * @param[in] kind     the club's family
     * @param[in] lie      the ball's lie (a bunker blast, a bit of turf)
     * @param[in] power    0..1
     * @param[in] perfect  the perfect-impact sparkle
     * @param[in] body     factor on the club's own sound (under 1: a thin or a fat strike, Impact.h)
     */
    void playImpact( ClubKindE kind, SurfaceE lie, float power, bool perfect, float body = 1.0f );

    /**
     * @brief The ball landing or bouncing.
     * @param[in] surface   the ground
     * @param[in] strength  0..1 (the impact's speed)
     */
    void playLanding( SurfaceE surface, float strength );

    /**
     * @brief The jingle and the gallery for a finished hole: ace, eagle, birdie, par, a soft motif for a bogey or worse.
     * @param[in] strokes  the strokes taken
     * @param[in] par      the hole's par
     */
    void playScore( int strokes, int par );

    /**
     * @brief The unseen small gallery's reaction to where a shot ended.
     * @param[in] distanceToPin  metres to the cup
     * @param[in] onGreen        the ball lies on the green or its fringe
     * @param[in] putt           the shot was a putt
     */
    void playShotReaction( float distanceToPin, bool onGreen, bool putt );

    /**
     * @brief Where the spectators stand (CrowdLayer.cpp): their applause and sighs come from there.
     * @param[in] pan       -1 left .. 1 right, as the camera sees it
     * @param[in] nearness  1 close by .. 0 nobody is there (the unseen gallery all around)
     */
    void setGallery( float pan, float nearness );

    /**
     * @brief The three mixer volumes (each also scaled by the master volume).
     * @param[in] music    0..1
     * @param[in] effects  0..1 (the shots, bounces, reactions, UI)
     * @param[in] ambience 0..1 (birds, wind, water)
     */
    void setMixer( float music, float effects, float ambience );

    /**
     * @brief The music.
     * @param[in] m  which
     */
    void setMusic( MusicE m );

    /**
     * @brief Master volume.
     * @param[in] v  0..1
     */
    void setVolume( float v );

    /**
     * @brief The spoken lines (src/Voice.h): on or off, and their volume. Off forgets the lines waiting.
     * @param[in] on      voices on
     * @param[in] volume  0..1
     */
    void setVoice( bool on, float volume );

    /**
     * @brief Where the music comes from: the generated pieces (the OGG files in assets/music, the synthesized score where a file is
     *        missing) or always the synthesized score (the setting "musicsynth=1").
     * @param[in] synth  always the synthesized score
     */
    void setMusicSynth( bool synth );

private:
    bool m_ready = false;     ///< the stream runs
    bool m_offline = false;   ///< no device (initOffline())
};

}   // namespace evergreen
