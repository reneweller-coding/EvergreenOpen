/**
 * @file PhotoTasks.h
 * @brief The photo mode's little tasks ("Fotografiere den Dachs"): twelve of them, each a sticker of the book's page
 *        "Fotoaufgaben". Nothing looks at the picture: a task is met by what stands in the scene (which things, seen
 *        by the camera, big enough and not hidden) and by the season and the time of day. The logic is window-free
 *        (the sim suite "photo"); the card is drawn in PhotoCard.cpp.
 * @author Rene Weller
 */
#pragma once

#include "Terrain.h"

#include <raylib.h>

#include <vector>

namespace evergreen
{

/** @brief What a task can ask to see. */
enum class PhotoThingE : int
{
    BADGER = 0,
    SQUIRREL,
    DUCK,
    COMPANION,
    POSING,      ///< the golfer in the pose
    FLAG,
    BRIDGE,
    BENCH,
    LANTERN
};

/** @brief A thing that stands in the scene. */
struct PhotoSubjectS
{
    PhotoThingE m_thing = PhotoThingE::FLAG;
    Vector3     m_at{};            ///< its foot
    float       m_size = 1.0f;     ///< its height or width (m)
};

/** @brief A photo as the tasks see it. */
struct PhotoShotS
{
    Vector3                    m_camera{}, m_target{};
    float                      m_fovy = 45.0f;            ///< degrees
    float                      m_aspect = 16.0f / 9.0f;
    bool                       m_winter = false, m_autumn = false;
    float                      m_dusk = 0.0f;             ///< WeatherNowS::m_dusk
    std::vector<PhotoSubjectS> m_subjects;
};

constexpr int PhotoTaskCount = 12;

/** @brief A task. */
struct PhotoTaskS
{
    const char *m_id;                  ///< the sticker is "moment:<id>"
    const char *m_nameDe, *m_nameEn;   ///< what to do (the card)
    const char *m_hintDe, *m_hintEn;   ///< where to look
};

/** @return task i (0 .. PhotoTaskCount - 1, clamped) */
const PhotoTaskS &photoTask( int i );

/** @return how big the smallest subject must be: its size as a share of the picture's height */
constexpr float PhotoMinShare = 0.045f;

/**
 * @param[in] shot     the photo
 * @param[in] s        a thing
 * @param[in] terrain  the hole (hills and trees hide)
 * @return the thing is in the picture, big enough and not hidden
 */
bool photoSees( const PhotoShotS &shot, const PhotoSubjectS &s, const Terrain &terrain );

/**
 * @param[in] task     0 .. PhotoTaskCount - 1
 * @param[in] shot     the photo
 * @param[in] terrain  the hole
 * @return the photo fulfils the task
 */
bool photoTaskMet( int task, const PhotoShotS &shot, const Terrain &terrain );

// ---- the game's side (PhotoCard.cpp) ----

/**
 * @brief A frame of the photo mode (round, walk, minigolf): the card's choice (4 / a tap on the card / the right
 *        stick's click shows the next open task) and, on a shutter, the stickers of every task the photo fulfils.
 * @param[in] terrain  the hole
 * @param[in] camera   the photo camera
 * @param[in] golfer   the golfer's feet
 * @param[in] posing   the pose is on
 * @param[in] shot     the shutter went this frame
 */
void photoTasksFrame( const Terrain &terrain, const Camera3D &camera, Vector3 golfer, bool posing, bool shot );

/** @brief The critter layer's animals of this photo frame (cleared and filled while the photo mode updates it). */
std::vector<PhotoSubjectS> &photoCritters();

class Ui;

/** @brief Draws the task's card at the top (never while the picture is taken). */
void photoCardDraw( const Ui &ui );

}   // namespace evergreen
