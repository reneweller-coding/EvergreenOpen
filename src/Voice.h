/**
 * @file Voice.h
 * @brief The spoken lines: a warm announcer (hole calls, results, shot comments, round verdicts, the welcome, animals
 *        found) and the golfers' little exclamations, in German and English (switching with Lang). The lines are OGG
 *        files made by tools/make_voices.py: assets/voice/<lang>/<who>/<category>_<n>.ogg, listed in
 *        assets/voice/voices.txt. A missing file or list makes the voice silent, never an error.
 *
 * VoiceQueue is the logic alone (which line next, which variant): it never talks over itself (one line at a time, a
 * short gap between lines), lets the more important line go first, forgets a line that waited too long (a comment
 * about a shot two shots ago), picks variants without repeating one and keeps routine comments from piling up. Audio
 * plays what it picks (loads the file lazily, ducks the music a little while a line is spoken).
 *
 * The game's hooks are the free functions below (voiceHole(), voiceShotEnded() ...): they do nothing until Audio has
 * started the voice, and nothing with the voices switched off.
 *
 * @author Rene Weller
 */
#pragma once

#include "Round.h"
#include "Surface.h"

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace evergreen
{

/** @brief How much a line matters: the higher one goes first when several wait. */
enum class VoicePrioE : int
{
    COMMENT = 1,    ///< a shot comment ("on the fairway"): skipped when another comment was just said
    RESULT = 2,     ///< a hole's result, an animal found, the round's verdict, the welcome
    CALL = 3,       ///< the hole's call ("Hole seven, par three")
    REACTION = 4    ///< a golfer's exclamation: right away or never (a short wait)
};

/** @brief A line to say: speaker, category and variant (1..n). */
struct VoiceLineS
{
    std::string m_who;            ///< "announcer" or a character id
    std::string m_category;       ///< e.g. "result_birdie"
    int         m_variant = 0;    ///< 1..n (0: none)
    int         m_lang = 0;       ///< 0 de, 1 en
    VoicePrioE  m_prio = VoicePrioE::COMMENT;
};

/** @brief Which lines exist: per language, speaker and category the number of variants (assets/voice/voices.txt). */
class VoiceCatalogue
{
public:
    /**
     * @brief Reads the list's text ("de announcer result_birdie 3" lines, '#' comments).
     * @param[in] text  the file's contents
     * @return how many categories were read
     */
    int parse( const std::string &text );

    /**
     * @brief Sets a category by hand (tests).
     * @param[in] lang      0 de, 1 en
     * @param[in] who       speaker
     * @param[in] category  category
     * @param[in] variants  how many
     */
    void set( int lang, const std::string &who, const std::string &category, int variants );

    /** @return the variants of a category (0: none) */
    int variants( int lang, const std::string &who, const std::string &category ) const;

    /** @return how many categories there are */
    int size() const { return static_cast<int>( m_count.size() ); }

    /** @return every category as "lang who category" keys with its variants */
    const std::map<std::string, int> &all() const { return m_count; }

private:
    std::map<std::string, int> m_count;   ///< "de announcer result_birdie" -> 3
};

/** @brief Which line is said next. No sound, no clock of its own: the caller passes the time, so tests can run it. */
class VoiceQueue
{
public:
    /** @param[in] seed  the random seed (variant choice, how often routine comments are said) */
    explicit VoiceQueue( uint32_t seed = 1u ) : m_rng( seed ) {}

    /** @param[in] c  the lines that exist */
    void setCatalogue( const VoiceCatalogue &c ) { m_cat = c; }

    /** @return the lines that exist */
    const VoiceCatalogue &catalogue() const { return m_cat; }

    /**
     * @brief Asks for a line.
     * @param[in] who       speaker ("announcer" or a character id)
     * @param[in] category  category
     * @param[in] prio      how much it matters
     * @param[in] now       the time (s)
     * @param[in] lang      0 de, 1 en
     * @param[in] delay     not before now + delay (lets the cup's rattle or a jingle start first)
     * @param[in] maxWait   forgotten when it could not start by now + delay + maxWait
     * @return false when there is no such line (silent) or a comment was turned down
     */
    bool request( const std::string &who, const std::string &category, VoicePrioE prio, double now, int lang,
                  float delay = 0.0f, float maxWait = 3.0f );

    /**
     * @brief The line to start now, if any.
     * @param[in]  now   the time (s)
     * @param[in]  busy  a line is still playing
     * @param[out] out   the line (with its variant)
     * @return a line starts
     */
    bool next( double now, bool busy, VoiceLineS &out );

    /**
     * @brief The line that started ends (the gap to the next one counts from here).
     * @param[in] now  the time (s)
     */
    void finished( double now ) { m_endedAt = now; }

    /** @brief Forgets every waiting line (a new round, the voices switched off). */
    void clear() { m_pending.clear(); }

    /** @return how many lines wait */
    int pending() const { return static_cast<int>( m_pending.size() ); }

    /**
     * @brief A random chance (the same generator as the variants).
     * @param[in] p  0..1
     * @return true with probability p
     */
    bool chance( float p );

    static constexpr float Gap = 0.25f;            ///< silence between two lines (s)
    static constexpr float CommentPause = 5.0f;    ///< a routine comment waits this long after the last one (s)
    static constexpr int   MaxPending = 4;         ///< lines that may wait

private:
    /** @brief A line asked for. */
    struct PendingS
    {
        std::string m_who, m_category;
        VoicePrioE  m_prio;
        double      m_from, m_until;   ///< it may start from .. until
        int         m_lang;
        uint64_t    m_seq;
    };

    /** @return a variant 1..n of the category, not the one said last (a shuffled bag) */
    int pick( int lang, const std::string &who, const std::string &category );

    /** @return the next random number */
    uint32_t rnd();

    VoiceCatalogue                          m_cat;
    std::vector<PendingS>                   m_pending;
    std::map<std::string, std::vector<int>> m_bags;      ///< per category the variants still to come
    std::map<std::string, int>              m_last;      ///< per category the variant said last
    uint32_t                                m_rng;
    uint64_t                                m_seq = 0;
    double                                  m_endedAt = -1e9, m_commentAt = -1e9;
};

/** @brief What the voice needs to know about a shot that came to rest (the same facts Game::shotEnded() reads). */
struct VoiceShotS
{
    OutcomeE    m_outcome = OutcomeE::REST;   ///< how it ended
    SurfaceE    m_lie = SurfaceE::FAIRWAY;    ///< where the ball lies now
    float       m_toPin = 0.0f;               ///< metres to the cup
    bool        m_putt = false;               ///< the shot was a putt
    int         m_strokes = 0;                ///< strokes so far on the hole
    int         m_par = 4;                    ///< the hole's par
    bool        m_gimme = false;              ///< holed by a gimme
    bool        m_chipIn = false;             ///< holed from off the green
    float       m_holedPutt = 0.0f;           ///< the length of the putt that went in (m)
    std::string m_golfer;                     ///< the character id of who played it
};

/**
 * @brief The voice's choice for a finished shot: the announcer's category and the golfer's, empty for none. The same
 *        classification as Game::shotEnded()'s banners and reactions.
 * @param[in]     s      the shot
 * @param[in,out] q      the queue's random chances (routine comments are said now and then, not every time)
 * @param[out]    caller  the announcer's category ("" none)
 * @param[out]    callerPrio  its priority
 * @param[out]    golfer  the golfer's category ("" none)
 */
void voiceClassify( const VoiceShotS &s, VoiceQueue &q, std::string &caller, VoicePrioE &callerPrio, std::string &golfer );

/**
 * @param[in] relative  strokes relative to par over the round
 * @param[in] holes     holes played
 * @return the verdict's category (round_under, round_even, round_over, round_long), as Scorecard's verdictFor()
 */
const char *voiceRoundCategory( int relative, int holes );

/**
 * @param[in] line  a line
 * @return its file ("voice/de/announcer/result_birdie_2.ogg", relative to the assets folder)
 */
std::string voiceFile( const VoiceLineS &line );

/**
 * @return every speaker and category the hooks can ask for (the announcer's calls and comments, the hole calls for
 *         holes 1-18 at par 3-5, the animals with a line, each registered golfer's exclamations): the sim suite
 *         "voices" checks that each has files in both languages
 */
std::vector<std::pair<std::string, std::string>> voiceKeysUsed();

// ---- the engine's side (Audio.cpp) ----

/**
 * @brief Starts the voice with the list of lines (Audio::init()).
 * @param[in] listText  assets/voice/voices.txt's contents ("" when missing: the voice stays silent)
 * @return how many categories there are
 */
int voiceStart( const std::string &listText );

/** @brief Stops it (Audio::shutdown()): the hooks do nothing again. */
void voiceStop();

/**
 * @brief The voices on or off (the setting); off forgets what waits.
 * @param[in] on  on
 */
void voiceEnable( bool on );

/** @return the voice runs and is switched on */
bool voiceActive();

/**
 * @brief The line to start now (the engine's builder thread asks every few ms).
 * @param[in]  busy  a line still plays
 * @param[out] out   the line
 * @return a line starts
 */
bool voiceNext( bool busy, VoiceLineS &out );

/** @brief The line that played ends. */
void voiceFinished();

/** @return the voice's clock (s, steady) */
double voiceClock();

/**
 * @brief Runs the queue's rules with a made-up clock and the hooks' classification (--audio-test, the sim suite):
 *        no sound, no files.
 * @param[out] report  what happened, line by line
 * @return the number of rules broken (0: all well)
 */
int voiceSelfTest( std::string &report );

// ---- the game's hooks (thread: the game's; no-ops until the voice runs) ----

/** @brief The title screen's welcome. */
void voiceWelcome();

/**
 * @brief A hole begins: "Hole seven, par three".
 * @param[in] number  the hole's number (1..18)
 * @param[in] par     its par
 */
void voiceHole( int number, int par );

/**
 * @brief A perfect strike (not a putt).
 * @param[in] golfer  the character id
 */
void voicePerfect( const std::string &golfer );

/** @brief The ball lipped out. */
void voiceLipOut();

/**
 * @brief A shot came to rest, went in, into the water or out.
 * @param[in] s  the shot
 */
void voiceShotEnded( const VoiceShotS &s );

/**
 * @brief The round is over: a kind verdict.
 * @param[in] relative  strokes relative to par
 * @param[in] holes     holes played
 */
void voiceRoundEnd( int relative, int holes );

/**
 * @brief An animal found for the first time ("Oh, a squirrel!"); silent for kinds without a line.
 * @param[in] kind  the critter's id (squirrel, hedgehog ...)
 */
void voiceCritter( const std::string &kind );

}   // namespace evergreen
