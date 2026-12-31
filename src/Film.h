/**
 * @file Film.h
 * @brief `--film SOUND`: a hidden run that films itself for the trailers (tools/make_video.py). Every drawn frame goes raw to the
 *        standard output (RGBA, top row first, 60 a second: a pipe to ffmpeg), the game's own mix beside it into the file SOUND
 *        (32 bit float, stereo). Both advance by the same sixtieth of a second, so they stay together however long a frame takes.
 * @author Rene Weller
 */
#pragma once

#include <cstdio>
#include <string>

namespace evergreen
{

class Audio;

/** @brief Takes the standard output for the pictures, first thing in the program; whatever else it prints goes to the error output. */
void filmTakeOutput();

/** @brief The film of a run. */
class Film
{
public:
    Film() = default;
    ~Film();
    Film( const Film & ) = delete;
    Film &operator=( const Film & ) = delete;

    /**
     * @brief Begins, after filmTakeOutput().
     * @param[in] sound  the file for the sound
     * @return it may begin
     */
    bool open( const std::string &sound );

    /** @return it is running */
    bool active() const { return m_pictures != nullptr; }

    /**
     * @brief One frame: the picture that was just drawn and a sixtieth of a second of sound. Call before the buffers swap.
     * @param[in,out] audio  the sound, started with Audio::initOffline()
     */
    void frame( Audio &audio );

private:
    std::FILE *m_pictures = nullptr;   ///< the pipe (filmTakeOutput())
    std::FILE *m_sound = nullptr;      ///< the sound's file
};

}   // namespace evergreen
