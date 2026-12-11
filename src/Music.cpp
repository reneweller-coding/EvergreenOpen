/**
 * @file Music.cpp
 * @brief The scores (tables of chords and melodies in scale degrees) and the band that plays them.
 *
 * Score format. Chords: one token a bar, the diatonic chord on that scale degree (1..7); "5+1" two chords in one bar;
 * a suffix j adds the seventh, a adds the ninth. Melody: tokens "degree[']/eighths" with ' an octave up and , an octave
 * down, "r/n" a rest, and | marking a bar's end (checked). Degrees count in the piece's mode (major or Lydian), degree 1
 * is the root note given in the piece.
 *
 * @author Rene Weller
 */
#include "Music.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace evergreen
{

using namespace synth;

namespace
{

/** @brief One section: its chords (a token a bar) and its melody. */
struct SectionS
{
    const char *m_chords;   ///< chord tokens
    const char *m_melody;   ///< melody tokens
};

/** @brief How the band plays a piece. */
struct StyleS
{
    int   m_guitar = 0;       ///< guitar pattern 0 none, 1..3 4/4 arpeggios, 4 waltz oom-pah, 5 strum, 6 3/4 arpeggio
    int   m_chords = 0;       ///< 0 none, 1 electric piano comping, 2 pad, 3 both
    int   m_lead0 = 0;        ///< the melody's instrument the first time through (0 flute, 1 marimba, 2 bell, 3 e-piano, 4 guitar, 5 flute and marimba)
    int   m_lead1 = 1;        ///< ... the second time
    bool  m_bass = false;     ///< a soft bass under the guitar's root
    bool  m_sparkle = false;  ///< bells at the phrase ends
    bool  m_harmony = false;  ///< the second time a flute in thirds below the melody
    float m_wet = 0.22f;      ///< reverb amount
    float m_room = 0.55f;     ///< reverb size
    int   m_leadOct = 0;      ///< the melody's octaves added to the root
    float m_bright = 0.35f;   ///< the guitar's brightness
    float m_guitarVel = 1.0f; ///< the guitar's level
};

/** @brief A piece: its key, tempo, form and style. */
struct PieceS
{
    const char *          m_name;       ///< file name
    int                   m_root;       ///< MIDI note of degree 1
    bool                  m_lydian;     ///< Lydian (else major)
    float                 m_bpm;        ///< beats a minute
    int                   m_beats;      ///< beats a bar (3 or 4)
    std::vector<SectionS> m_sections;   ///< the form
    int                   m_passes;     ///< times through the form
    bool                  m_loop;       ///< a theme that repeats
    StyleS                m_style;      ///< the band
    float                 m_level;      ///< the RMS the piece is mastered to
};

constexpr int MajorScale[7] = { 0, 2, 4, 5, 7, 9, 11 };
constexpr int LydianScale[7] = { 0, 2, 4, 6, 7, 9, 11 };

/**
 * @param[in] p    the piece
 * @param[in] idx  a scale index (0 is degree 1; 7 is the octave above; negative below)
 * @return its MIDI note
 */
int midiOf( const PieceS &p, int idx )
{
    const int oct = idx >= 0 ? idx / 7 : -( ( -idx + 6 ) / 7 );
    const int deg = idx - oct * 7;
    return p.m_root + ( p.m_lydian ? LydianScale[deg] : MajorScale[deg] ) + 12 * oct;
}

/** @brief The scores. */
const std::vector<PieceS> &pieces()
{
    static const std::vector<PieceS> list = []
    {
        std::vector<PieceS> v( static_cast<size_t>( PieceE::COUNT ) );
        auto set = [&]( PieceE e, PieceS p ) { v[static_cast<size_t>( e )] = std::move( p ); };
        // ---- Title: D major, a lullaby-like flute tune over a fingerpicked guitar ----
        {
            StyleS s;
            s.m_guitar = 1, s.m_chords = 1, s.m_lead0 = 0, s.m_lead1 = 5, s.m_harmony = true, s.m_sparkle = true, s.m_bright = 0.35f;
            set( PieceE::TITLE, { "title", 62, false, 92.0f, 4,
                 { { "1 5 6 4 1 5 4 5",
                     "3/2 5/2 1'/3 7/1 | 7/2 5/2 2'/4 | 1'/3 6/1 3/2 6/2 | 6/2 4/2 5/4 | 3/2 5/2 1'/2 3'/2 | 2'/3 1'/1 7/2 5/2 | 6/2 1'/2 4'/4 | 2'/3 7/1 5/4" },
                   { "4 1 5 6 4 1 4 5",
                     "1'/3 6/1 1'/2 3'/2 | 3'/3 2'/1 1'/4 | 7/3 2'/1 5/2 7/2 | 6/4 3/2 1'/2 | 4'/3 3'/1 2'/2 1'/2 | 5/2 3/2 5/2 1'/2 | 6/3 4/1 1'/2 6/2 | 5/3 7/1 2'/4" } },
                 2, true, s, 0.075f } );
        }
        // ---- Lindenhain (parkland): G major, an easy walk ----
        {
            StyleS s;
            s.m_guitar = 2, s.m_chords = 2, s.m_lead0 = 0, s.m_lead1 = 5, s.m_harmony = true, s.m_bright = 0.4f;
            set( PieceE::PARKLAND, { "parkland", 67, false, 88.0f, 4,
                 { { "1 6 4 5 1 3 4 5",
                     "5/3 3/1 5/2 1'/2 | 6/3 5/1 3/2 1/2 | 4/2 6/2 1'/4 | 2'/3 1'/1 7/2 5/2 | 5/3 3/1 5/2 1'/2 | 7/3 5/1 3/2 5/2 | 6/2 4/2 6/2 1'/2 | 7/2 2'/2 5/4" },
                   { "4 5 6 3 4 1 2 5",
                     "1'/4 6/2 4/2 | 5/2 7/2 2'/4 | 3'/3 1'/1 6/2 1'/2 | 7/2 5/2 3/4 | 4'/3 3'/1 1'/2 6/2 | 5/2 3/2 1'/4 | 2'/3 1'/1 6/2 4/2 | 5/3 7/1 2'/2 7/2" } },
                 2, true, s, 0.07f } );
        }
        // ---- Silbersee (lakes): A Lydian, slow and open ----
        {
            StyleS s;
            s.m_guitar = 3, s.m_chords = 3, s.m_lead0 = 2, s.m_lead1 = 0, s.m_sparkle = true, s.m_wet = 0.32f, s.m_room = 0.75f,
            s.m_leadOct = 12, s.m_bright = 0.3f, s.m_guitarVel = 0.7f;
            set( PieceE::LAKES, { "lakes", 57, true, 80.0f, 4,
                 { { "1 2 6 5 1 2 3 5",
                     "3/4 5/2 1'/2 | 4'/4 2'/2 1'/2 | 3'/4 1'/2 6/2 | 5/3 7/1 2'/4 | 3'/3 2'/1 1'/4 | 6/2 4'/2 2'/4 | 3'/3 5/1 7/2 5/2 | 2'/4 7/2 5/2" },
                   { "6 2 1 5 6 2 1 5",
                     "6/2 1'/2 3'/4 | 4'/3 2'/1 6/4 | 5/2 1'/2 3'/4 | 7/3 5/1 2'/4 | 3'/3 1'/1 6/2 1'/2 | 6/2 4'/2 2'/2 6/2 | 3'/2 1'/2 5/4 | 7/4 5/2 2'/2" } },
                 2, true, s, 0.07f } );
        }
        // ---- Duenenkamm (links): E major, a breezy strum and a marimba tune ----
        {
            StyleS s;
            s.m_guitar = 5, s.m_chords = 0, s.m_lead0 = 1, s.m_lead1 = 5, s.m_bass = true, s.m_bright = 0.55f, s.m_wet = 0.2f, s.m_guitarVel = 0.85f;
            set( PieceE::LINKS, { "links", 64, false, 100.0f, 4,
                 { { "1 5 4 1 1 5 4 5",
                     "5/1 5/1 3/2 5/2 1'/2 | 7/2 5/2 2'/2 7/2 | 6/1 6/1 4/2 6/2 1'/2 | 3/2 5/2 3/4 | 5/1 5/1 3/2 5/2 1'/2 | 2'/2 1'/2 7/2 5/2 | 6/2 1'/2 4'/2 1'/2 | 2'/3 7/1 5/4" },
                   { "6 4 1 5 6 4 1 5",
                     "3'/2 1'/2 6/2 1'/2 | 4'/2 3'/2 1'/4 | 3'/2 5/2 1'/2 3'/2 | 2'/3 1'/1 7/2 5/2 | 3'/3 1'/1 6/2 3/2 | 4'/2 6/2 1'/4 | 5/1 5/1 3/2 5/2 1'/2 | 2'/3 7/1 5/4" } },
                 2, true, s, 0.072f } );
        }
        // ---- Goldbuche (autumn): F major, warm and a little wistful ----
        {
            StyleS s;
            s.m_guitar = 3, s.m_chords = 1, s.m_lead0 = 0, s.m_lead1 = 3, s.m_bass = true, s.m_harmony = true, s.m_bright = 0.25f, s.m_wet = 0.26f;
            set( PieceE::AUTUMN, { "autumn", 65, false, 84.0f, 4,
                 { { "1 3 6 4 2 5 1 5",
                     "5/4 3/2 5/2 | 7/3 5/1 3/2 5/2 | 6/4 1'/2 3'/2 | 4'/3 3'/1 1'/4 | 2'/2 4/2 6/4 | 7/3 2'/1 5/2 7/2 | 5/2 3/2 1'/4 | 7/2 5/2 2'/4" },
                   { "4 5 3 6 4 2 1 5",
                     "6/3 1'/1 4'/4 | 2'/4 7/2 5/2 | 5/2 7/2 3'/4 | 1'/3 6/1 3/4 | 4/2 6/2 1'/2 6/2 | 2'/3 4'/1 6/2 4'/2 | 3'/2 1'/2 5/4 | 7/3 5/1 2'/4" } },
                 2, true, s, 0.07f } );
        }
        // ---- Almwiese (alpine): C major in three, a laendler ----
        {
            StyleS s;
            s.m_guitar = 4, s.m_chords = 0, s.m_lead0 = 0, s.m_lead1 = 1, s.m_bass = true, s.m_bright = 0.6f, s.m_wet = 0.25f, s.m_room = 0.7f, s.m_guitarVel = 0.9f;
            set( PieceE::ALPINE, { "alpine", 60, false, 96.0f, 3,
                 { { "1 1 5 1 4 1 5 1",
                     "3/2 5/2 1'/2 | 5/1 3/1 5/2 3/2 | 2'/2 7/2 5/2 | 5/2 3/4 | 4/2 6/2 1'/2 | 5/2 3/2 5/2 | 7/2 2'/2 5/2 | 1'/4 3/2" },
                   { "4 1 5 1 6 4 5 5",
                     "1'/2 6/2 4/2 | 5/2 1'/2 3'/2 | 2'/2 7/2 2'/2 | 1'/4 5/2 | 6/2 1'/2 3'/2 | 4'/2 3'/2 1'/2 | 2'/2 7/2 5/2 | 7/4 5/2" } },
                 2, true, s, 0.072f } );
        }
        // ---- Kirschgarten (orchard): B flat Lydian, bright marimba ----
        {
            StyleS s;
            s.m_guitar = 2, s.m_chords = 1, s.m_lead0 = 1, s.m_lead1 = 5, s.m_sparkle = true, s.m_harmony = true, s.m_bright = 0.5f, s.m_leadOct = 12, s.m_wet = 0.24f;
            s.m_guitarVel = 0.85f;
            set( PieceE::ORCHARD, { "orchard", 58, true, 108.0f, 4,
                 { { "1 2 1 5 1 2 6 5",
                     "5/2 3/2 5/2 1'/2 | 6/2 4/2 2'/4 | 5/2 3/2 1'/2 3'/2 | 2'/3 7/1 5/4 | 1'/2 5/2 3'/2 5/2 | 4'/2 2'/2 6/2 4/2 | 3'/3 1'/1 6/4 | 7/2 2'/2 5/4" },
                   { "6 2 1 5 3 6 2 5",
                     "6/2 1'/2 3'/4 | 4'/2 6/2 2'/4 | 5/2 3'/2 1'/4 | 7/3 2'/1 5/2 7/2 | 3'/2 5/2 7/4 | 6/2 1'/2 3'/2 1'/2 | 4'/3 2'/1 6/2 4/2 | 2'/3 7/1 5/4" } },
                 2, true, s, 0.07f } );
        }
        // ---- Fanfare: the round won (D major) ----
        {
            StyleS s;
            s.m_guitar = 5, s.m_chords = 1, s.m_lead0 = 5, s.m_lead1 = 5, s.m_bass = true, s.m_sparkle = true, s.m_bright = 0.6f, s.m_wet = 0.28f, s.m_room = 0.7f;
            set( PieceE::FANFARE, { "fanfare", 62, false, 112.0f, 4,
                 { { "1 4 5 1 1",
                     "5/2 5/1 5/1 1'/4 | 6/2 6/1 6/1 4'/4 | 2'/2 5/2 7/2 2'/2 | 3'/3 2'/1 1'/4 | 3'/2 1'/6" } },
                 1, false, s, 0.1f } );
        }
        auto sting = [&]( PieceE e, const char *name, int root, float bpm, const char *chords, const char *melody, StyleS s, float level = 0.1f )
        {
            set( e, { name, root, false, bpm, 4, { { chords, melody } }, 1, false, s, level } );
        };
        {
            StyleS s;
            s.m_lead0 = 5, s.m_chords = 1, s.m_wet = 0.25f;
            sting( PieceE::STING_PAR, "sting_par", 67, 100.0f, "1", "5/2 1'/2 3'/4", s, 0.07f );
        }
        {
            StyleS s;
            s.m_lead0 = 5, s.m_chords = 1, s.m_sparkle = true, s.m_guitar = 5, s.m_wet = 0.28f;
            sting( PieceE::STING_BIRDIE, "sting_birdie", 62, 116.0f, "1 1", "1'/1 3'/1 5'/2 3'/2 1'/2 | 3'/2 5'/6", s );
        }
        {
            StyleS s;
            s.m_lead0 = 5, s.m_chords = 1, s.m_sparkle = true, s.m_guitar = 5, s.m_bass = true, s.m_wet = 0.3f;
            sting( PieceE::STING_EAGLE, "sting_eagle", 62, 120.0f, "1 4 1",
                   "1'/1 3'/1 5'/1 3'/1 1'/2 5/2 | 6/1 1'/1 4'/1 1'/1 6'/4 | 5'/2 3'/1 5'/1 1''/4", s, 0.11f );
        }
        {
            StyleS s;
            s.m_lead0 = 5, s.m_chords = 3, s.m_sparkle = true, s.m_guitar = 5, s.m_bass = true, s.m_wet = 0.34f, s.m_room = 0.75f;
            sting( PieceE::STING_ACE, "sting_ace", 62, 124.0f, "1 4 5 1",
                   "1'/1 3'/1 5'/1 1''/1 5'/2 3'/2 | 6'/1 4'/1 1'/1 6/1 4'/2 6'/2 | 2''/2 7'/2 5'/2 2'/2 | 1''/2 5'/2 1''/4", s, 0.12f );
        }
        {
            StyleS s;
            s.m_lead0 = 5, s.m_chords = 2, s.m_wet = 0.3f, s.m_room = 0.6f;
            sting( PieceE::STING_BOGEY, "sting_bogey", 67, 70.0f, "1", "3/3 2/1 1/4", s, 0.06f );
        }
        {
            StyleS s;
            s.m_lead0 = 2, s.m_chords = 0, s.m_wet = 0.3f;
            sting( PieceE::STING_HOLE, "sting_hole", 67, 96.0f, "1", "5/2 1'/2 3'/4", s, 0.06f );
        }
        {
            StyleS s;
            s.m_lead0 = 2, s.m_chords = 0, s.m_sparkle = true, s.m_wet = 0.32f;
            sting( PieceE::STING_UNLOCK, "sting_unlock", 67, 112.0f, "1 1", "5/1 1'/1 3'/1 5'/1 1''/4 | 5'/2 1''/6", s, 0.09f );
        }
        return v;
    }();
    return list;
}

/** @brief One note of a melody. */
struct NoteS
{
    int m_start;   ///< eighths from the section's start
    int m_len;     ///< eighths
    int m_deg;     ///< 1..7 (0 a rest)
    int m_oct;     ///< octaves above the root's
};

/** @brief One chord of a bar. */
struct ChordS
{
    int  m_deg;       ///< 0..6
    bool m_seventh;   ///< add the seventh
    bool m_ninth;     ///< add the ninth
};

/**
 * @brief Splits a text into tokens at spaces and bar lines (a bar line is a token of its own).
 * @param[in] s  the text
 * @return the tokens
 */
std::vector<std::string> tokens( const char *s )
{
    std::vector<std::string> out;
    std::string              cur;
    for ( const char *c = s; *c; ++c )
    {
        if ( *c == ' ' || *c == '|' )
        {
            if ( !cur.empty() ) out.push_back( cur ), cur.clear();
            if ( *c == '|' ) out.push_back( "|" );
        }
        else
            cur += *c;
    }
    if ( !cur.empty() ) out.push_back( cur );
    return out;
}

/**
 * @brief Reads a melody.
 * @param[in]  s     the text
 * @param[in]  barE  eighths a bar
 * @param[out] err   gets a line for every bar of the wrong length
 * @param[in]  name  for the message
 * @return the notes
 */
std::vector<NoteS> parseMelody( const char *s, int barE, std::string *err, const char *name )
{
    std::vector<NoteS> out;
    int                pos = 0, barSum = 0, bar = 1;
    auto               check = [&]
    {
        if ( barSum != barE && err ) *err += std::string( name ) + ": bar " + std::to_string( bar ) + " has " + std::to_string( barSum ) + " eighths, not " + std::to_string( barE ) + "\n";
    };
    for ( const std::string &t : tokens( s ) )
    {
        if ( t == "|" )
        {
            check();
            barSum = 0;
            ++bar;
            continue;
        }
        NoteS n{ pos, 1, 0, 0 };
        size_t i = 0;
        if ( t[0] != 'r' ) n.m_deg = t[0] - '0';
        ++i;
        for ( ; i < t.size() && t[i] != '/'; ++i ) n.m_oct += t[i] == '\'' ? 1 : t[i] == ',' ? -1 : 0;
        if ( i < t.size() ) n.m_len = std::max( 1, std::atoi( t.c_str() + i + 1 ) );
        out.push_back( n );
        pos += n.m_len;
        barSum += n.m_len;
    }
    if ( barSum > 0 ) check();
    return out;
}

/**
 * @param[in] s  the chord text
 * @return the chords of each bar (one or two)
 */
std::vector<std::vector<ChordS>> parseChords( const char *s )
{
    std::vector<std::vector<ChordS>> bars;
    for ( const std::string &t : tokens( s ) )
    {
        if ( t == "|" ) continue;
        std::vector<ChordS> bar;
        ChordS              c{ 0, false, false };
        bool                have = false;
        for ( char ch : t )
        {
            if ( ch >= '1' && ch <= '7' )
            {
                if ( have ) bar.push_back( c );
                c = { ch - '1', false, false };
                have = true;
            }
            else if ( ch == 'j' )
                c.m_seventh = true;
            else if ( ch == 'a' )
                c.m_ninth = true;
        }
        if ( have ) bar.push_back( c );
        bars.push_back( bar );
    }
    return bars;
}

/**
 * @param[in] note  a MIDI note
 * @param[in] lo    lowest allowed
 * @return the note moved by octaves into [lo, lo + 12)
 */
int foldInto( int note, int lo )
{
    while ( note < lo ) note += 12;
    while ( note >= lo + 12 ) note -= 12;
    return note;
}

const int GuitarPatterns[7][8] = { { -1 }, { 0, 3, 2, 3, 1, 3, 2, 3 }, { 0, 2, 3, 4, 5, 4, 3, 2 }, { 0, -1, 2, 3, 1, -1, 3, 2 },
                                   { 0, -1, 100, -1, 100, -1, 0, 0 }, { 0, -1, 100, -1, 0, -1, 100, 100 }, { 0, 2, 3, 4, 3, 2, 0, 0 } };

/** @brief Plays one melody note on an instrument into the mix. */
void playLead( Stereo &mix, Rng &rng, int inst, int midi, double at, float dur, float vel, float pan )
{
    const float hz = midiHz( static_cast<float>( midi ) );
    switch ( inst )
    {
    case 0: mix.add( flute( rng, hz, dur * 0.96f, vel ), at, 0.95f, pan ); break;
    case 1: mix.add( marimba( rng, hz, std::max( dur * 1.6f, 0.7f ), vel ), at, 1.0f, pan ); break;
    case 2: mix.add( bell( hz, std::max( dur * 1.8f, 1.2f ), vel ), at, 0.9f, pan ); break;
    case 3: mix.add( epiano( hz, dur * 0.95f, vel ), at, 0.95f, pan ); break;
    case 4: mix.add( pluckGuitar( rng, hz, std::max( dur * 1.4f, 0.8f ), vel, 0.5f ), at, 1.0f, pan ); break;
    default:
        mix.add( flute( rng, hz, dur * 0.96f, vel * 0.8f ), at, 0.85f, pan );
        mix.add( marimba( rng, hz, std::max( dur * 1.4f, 0.6f ), vel * 0.8f ), at, 0.6f, pan + 0.04f );
        break;
    }
}

}   // namespace

bool pieceLoops( PieceE p )
{
    return pieces()[static_cast<size_t>( p )].m_loop;
}

const char *pieceName( PieceE p )
{
    return pieces()[static_cast<size_t>( p )].m_name;
}

float pieceSeconds( PieceE p )
{
    const PieceS &pc = pieces()[static_cast<size_t>( p )];
    int           bars = 0;
    for ( const SectionS &s : pc.m_sections ) bars += static_cast<int>( parseChords( s.m_chords ).size() );
    return static_cast<float>( bars * pc.m_passes * pc.m_beats ) * 60.0f / pc.m_bpm;
}

std::string checkScores()
{
    std::string err;
    for ( size_t i = 0; i < pieces().size(); ++i )
    {
        const PieceS &pc = pieces()[i];
        for ( const SectionS &s : pc.m_sections )
        {
            parseMelody( s.m_melody, pc.m_beats * 2, &err, pc.m_name );
            const size_t bars = parseChords( s.m_chords ).size();
            size_t       melodyBars = 1;
            for ( const char *c = s.m_melody; *c; ++c ) melodyBars += *c == '|';
            if ( bars != melodyBars ) err += std::string( pc.m_name ) + ": " + std::to_string( bars ) + " chords but " + std::to_string( melodyBars ) + " bars of melody\n";
        }
    }
    return err;
}

Stereo renderPiece( PieceE which, uint32_t seed, int parts )
{
    const PieceS &p = pieces()[static_cast<size_t>( which )];
    const StyleS &st = p.m_style;
    Rng           rng( seed * 7919u + static_cast<uint32_t>( which ) * 104729u );
    const double  eighth = 30.0 / p.m_bpm;
    const int     barE = p.m_beats * 2;
    // The length of the whole.
    int bars = 0;
    for ( const SectionS &s : p.m_sections ) bars += static_cast<int>( parseChords( s.m_chords ).size() );
    const double total = bars * p.m_passes * barE * eighth;
    Stereo       mix( static_cast<size_t>( total * Rate ) + Rate );
    auto         human = [&]( float ms ) { return static_cast<double>( rng.white() * ms * 0.001f ); };
    int          barIndex = 0;
    for ( int pass = 0; pass < p.m_passes; ++pass )
        for ( const SectionS &sec : p.m_sections )
        {
            const auto chordBars = parseChords( sec.m_chords );
            const auto melody = parseMelody( sec.m_melody, barE, nullptr, p.m_name );
            for ( size_t b = 0; b < chordBars.size(); ++b )
            {
                const auto  &chords = chordBars[b];
                const int    perChord = barE / static_cast<int>( chords.size() );
                const double barT = ( static_cast<double>( barIndex ) + static_cast<double>( b ) ) * barE * eighth;
                for ( size_t ci = 0; ci < chords.size(); ++ci )
                {
                    const ChordS &ch = chords[ci];
                    const double  t0 = barT + static_cast<double>( ci * static_cast<size_t>( perChord ) ) * eighth;
                    const double  len = perChord * eighth;
                    const int     rootIdx = ch.m_deg;
                    const int     rootMidi = midiOf( p, rootIdx );
                    const int     i3 = midiOf( p, rootIdx + 2 ) - rootMidi, i5 = midiOf( p, rootIdx + 4 ) - rootMidi;
                    const int     i7 = midiOf( p, rootIdx + 6 ) - rootMidi, i9 = midiOf( p, rootIdx + 8 ) - rootMidi;
                    const int     bass = foldInto( rootMidi, p.m_root - 26 );
                    // The guitar.
                    if ( st.m_guitar > 0 && ( parts & 1 ) )
                    {
                        const int v[6] = { bass, bass + i5, bass + 12, bass + 12 + i3, bass + 12 + i5, bass + 24 };
                        const int *pat = GuitarPatterns[st.m_guitar];
                        for ( int k = 0; k < perChord && ( static_cast<int>( ci ) * perChord + k ) < barE; ++k )
                        {
                            const int idx = pat[static_cast<int>( ci ) * perChord + k];
                            if ( idx < 0 ) continue;
                            const double at = t0 + k * eighth + human( 5.0f );
                            const bool   down = k == 0;
                            if ( idx == 100 )
                            {
                                for ( int n = 1; n <= 4; ++n )
                                    mix.add( pluckGuitar( rng, midiHz( static_cast<float>( v[n] ) ), 1.5f, ( 0.42f + 0.1f * rng.rnd() ) * st.m_guitarVel, st.m_bright ),
                                             at + 0.012 * ( n - 1 ), 0.9f, 0.40f );
                                continue;
                            }
                            const float vel = ( ( down ? 0.78f : 0.52f ) + 0.12f * rng.rnd() ) * st.m_guitarVel;
                            mix.add( pluckGuitar( rng, midiHz( static_cast<float>( v[idx] ) ), idx == 0 ? 2.2f : 1.7f, vel, st.m_bright ), at, 0.9f, 0.38f );
                        }
                    }
                    if ( st.m_bass && ( parts & 4 ) )
                        for ( int k = 0; k < perChord; k += p.m_beats == 3 ? 6 : 4 )
                            mix.add( softBass( midiHz( static_cast<float>( bass ) ), static_cast<float>( eighth ) * 3.5f, 0.55f ), t0 + k * eighth, 0.7f, 0.5f );
                    // The chords' instruments.
                    if ( st.m_chords > 0 && ( parts & 2 ) )
                    {
                        std::vector<int> notes = { foldInto( rootMidi, p.m_root - 8 ), foldInto( rootMidi + i3, p.m_root - 8 ), foldInto( rootMidi + i5, p.m_root - 8 ) };
                        if ( ch.m_seventh ) notes.push_back( foldInto( rootMidi + i7, p.m_root - 8 ) );
                        if ( ch.m_ninth ) notes.push_back( foldInto( rootMidi + i9, p.m_root - 8 ) );
                        std::sort( notes.begin(), notes.end() );
                        if ( st.m_chords == 2 || st.m_chords == 3 )
                            for ( int n : notes ) mix.add( pad( midiHz( static_cast<float>( n ) ), static_cast<float>( len ), 0.55f ), t0 + human( 8.0f ), 0.5f, 0.62f );
                        if ( st.m_chords == 1 || st.m_chords == 3 )
                        {
                            const int hits[2] = { 0, 3 };
                            for ( int hIdx = 0; hIdx < ( p.m_beats == 4 && chords.size() == 1 ? 2 : 1 ); ++hIdx )
                                for ( size_t ni = 0; ni < notes.size(); ++ni )
                                {
                                    const double at = t0 + hits[hIdx] * eighth + 0.006 * ni + human( 4.0f );
                                    const float  vel = hIdx == 0 ? 0.55f : 0.38f;
                                    mix.add( epiano( midiHz( static_cast<float>( notes[ni] + 12 * 0 ) ), static_cast<float>( hIdx == 0 ? eighth * 3 : eighth * 4 ), vel ), at, 0.42f, 0.66f );
                                }
                        }
                    }
                    // Bells at a phrase end (the last two beats of every fourth bar).
                    if ( ( parts & 16 ) && st.m_sparkle && ci == 0 && ( static_cast<int>( b ) % 4 == 3 || b + 1 == chordBars.size() ) )
                    {
                        const int tops[3] = { rootMidi + 24, rootMidi + i3 + 24, rootMidi + i5 + 24 };
                        for ( int n = 0; n < 3; ++n )
                            mix.add( bell( midiHz( static_cast<float>( foldInto( tops[n], p.m_root + 12 ) ) ), 2.5f, 0.32f ), t0 + ( barE - 3 ) * eighth + n * 0.16 + human( 8.0f ), 0.5f,
                                     0.3f + 0.2f * static_cast<float>( n ) );
                    }
                }
            }
            // The melody.
            const int lead = pass == 0 ? st.m_lead0 : st.m_lead1;
            const double secT = static_cast<double>( barIndex ) * barE * eighth;
            for ( const NoteS &n : melody )
            {
                if ( n.m_deg == 0 || !( parts & 8 ) ) continue;
                const int    idx = n.m_deg - 1 + 7 * n.m_oct;
                const int    midi = midiOf( p, idx ) + st.m_leadOct;
                const double at = secT + n.m_start * eighth + human( 6.0f );
                const float  dur = static_cast<float>( n.m_len * eighth );
                const float  vel = ( n.m_len >= 3 ? 0.8f : 0.68f ) + 0.1f * rng.rnd();
                playLead( mix, rng, lead, midi, at, dur, vel, 0.5f );
                if ( st.m_harmony && pass == 1 && n.m_len >= 2 )
                    mix.add( flute( rng, midiHz( static_cast<float>( midiOf( p, idx - 2 ) + st.m_leadOct ) ), dur * 0.95f, vel * 0.45f, 0.5f ), at + 0.01, 0.8f, 0.4f );
            }
            barIndex += static_cast<int>( chordBars.size() );
        }
    reverb( mix, st.m_room, 0.45f, st.m_wet, 3.5f );
    if ( p.m_loop )
    {
        const size_t loopLen = static_cast<size_t>( std::lround( total * Rate ) );
        for ( size_t i = loopLen; i < mix.size(); ++i )
        {
            mix.m_l[i - loopLen] += mix.m_l[i];
            mix.m_r[i - loopLen] += mix.m_r[i];
        }
        mix.resize( loopLen );
    }
    else
    {
        // Let it ring out, then stop softly.
        const size_t keep = std::min( mix.size(), static_cast<size_t>( ( total + 1.9 ) * Rate ) );
        mix.resize( keep );
        const size_t fade = std::min<size_t>( keep, static_cast<size_t>( 0.9f * Rate ) );
        for ( size_t i = 0; i < fade; ++i )
        {
            const float g = static_cast<float>( fade - i ) / static_cast<float>( fade );
            mix.m_l[keep - fade + i] *= g * g;
            mix.m_r[keep - fade + i] *= g * g;
        }
    }
    // Mastering: a level for the piece's loudness, never above a gentle peak.
    const float rms = mix.rms(), peak = mix.peak();
    if ( parts == 31 && rms > 1e-6f ) mix.scale( std::min( p.m_level / rms, 0.8f / std::max( peak, 1e-6f ) ) );
    return mix;
}

}   // namespace evergreen
