/**
 * @file Clubhouse.h
 * @brief The clubhouse terrace: the title's and the main menu's home. A timber clubhouse with a veranda on a little
 *        knoll beside the course of the last round (its season and tee time), flower boxes, a smoking chimney,
 *        benches, a bird house with sparrows, the cat asleep on a bench, a notice board with notes and polaroids from
 *        the photo mode, a trophy shelf with what was won and earned, the player's golfers and a rival or two on the
 *        terrace, waving now and then. The camera stands on the terrace looking out over the course; the menu's
 *        panels sit on the right, the scene on the left.
 *
 * Cheap and quick: every mesh is made once on a worker thread at the start (MeshBuilder::deferUploads(), no GL
 * there) in the terrace's own frame and uploaded when the first site is chosen; a site is a transform found from the
 * hole's terrain (clear of trees and water, looking at the pin). The photos are decoded and shrunk on a worker too and
 * made textures on the main thread. One static mesh, one glowing mesh, a few small ones and the figures a frame.
 *
 * The window-free part (what the clubhouse remembers, what the trophy shelf shows) is used by the checks.
 *
 * @author Rene Weller
 */
#pragma once

#include "Config.h"
#include "Course.h"
#include "MathUtil.h"
#include "Terrace.h"

#include <raylib.h>

#include <future>
#include <memory>
#include <string>
#include <vector>

namespace evergreen
{

class Audio;
class Golfer;
class Renderer;
class Terrain;
class Ui;

/**
 * @brief Remembers the last round's look for the clubhouse's view (stats "last:season", "last:mood"; stored + 1).
 * @param[in,out] s       the settings
 * @param[in]     season  SeasonE as shown (0 spring .. 3 winter)
 * @param[in]     mood    MoodE as shown (0 morning .. 3 evening)
 */
void clubhouseRemember( SettingsS &s, int season, int mood );

/**
 * @param[in]  s       the settings
 * @param[out] season  the last round's season, -1 none yet
 * @param[out] mood    the last round's tee time, -1 none yet
 */
void clubhouseRecall( const SettingsS &s, int *season, int *mood );

/** @brief What the trophy shelf shows. */
struct ClubTrophiesS
{
    int  m_tournaments = 0;     ///< tournaments won (gold cups, at most three shown)
    int  m_matches = 0;         ///< matches won (silver cups, at most two shown)
    bool m_champion = false;    ///< a season of the tour won (the big cup)
    bool m_tourEvent = false;   ///< an event of the tour finished (a little plaque)
    bool m_daily = false;       ///< a daily round played (a rosette)
    int  m_weekCups = 0;        ///< the weekly cups won (cupsWon(), WeekCup.h)
    std::vector<int> m_rewards; ///< the album rewards earned (AlbumRewardE), in order
    std::vector<int> m_medals;  ///< the medals won, one per course at most (1 bronze .. 3 gold), in the courses' order
};

/**
 * @param[in] s  the settings
 * @return what the shelf shows (from the stats "wins:*" and the achievements)
 */
ClubTrophiesS clubhouseTrophies( const SettingsS &s );

/**
 * @brief Counts a win for the trophy shelf (stats "wins:tournament", "wins:match").
 * @param[in,out] s      the settings
 * @param[in]     match  a match won (else a tournament)
 */
void clubhouseCountWin( SettingsS &s, bool match );

/** @brief A note on the notice board (also the board's page). */
struct ClubNoteS
{
    std::string m_title;    ///< a few words
    std::vector<std::string> m_lines;   ///< what it says
    Color       m_paper;    ///< its colour
    int         m_icon = 0; ///< 0 trophy, 1 calendar, 2 flag
};

/**
 * @param[in] s  the settings
 * @return the notes (records, the daily round, the last round), in the language in use
 */
std::vector<ClubNoteS> clubhouseNotes( const SettingsS &s );

/** @brief The terrace. */
class Clubhouse
{
public:
    Clubhouse();
    ~Clubhouse();
    Clubhouse( const Clubhouse & ) = delete;
    Clubhouse &operator=( const Clubhouse & ) = delete;

    /** @brief Starts making the meshes on a worker thread (once; call early). */
    void startBuild();

    /**
     * @brief Chooses the terrace's site on a hole (waits for the meshes, uploads them the first time).
     * @param[in] terrain  the hole behind the menu
     * @param[in] season   SeasonE shown (flowers, snow)
     * @param[in] evening  the evening's light (the lanterns)
     */
    void place( const Terrain &terrain, int season, bool evening );

    /**
     * @brief Puts the terrace at a given site (the minigolf garden's far end, looking over the lanes).
     * @param[in] terrain  the hole
     * @param[in] site     the house's foot (x, z; y is found)
     * @param[in] yaw      the way the terrace looks (rad from +z towards +x)
     * @param[in] season   SeasonE shown
     * @param[in] evening  the evening's light
     */
    void placeAt( const Terrain &terrain, Vector3 site, float yaw, int season, bool evening );

    /** @brief No terrace (a round is played). */
    void hide() { m_placed = false; }

    /** @return a site is chosen and the meshes are there */
    bool placed() const { return m_placed; }

    /**
     * @brief Moves the life on: the cat, the sparrows, the smoke, the golfers' waves, a new photo being pinned.
     * @param[in]     dt     seconds
     * @param[in]     s      the settings (the golfers, the trophies)
     * @param[in,out] audio  for the sparrows and the pin (may be null)
     */
    void update( float dt, const SettingsS &s, Audio *audio );

    /**
     * @brief What the pages "Terrasse einrichten" and "Begleiter" want to see: the camera goes there (Menu::terraceShow()).
     * @param[in] s  the wish (nothing: the terrace as usual)
     */
    void show( const TerraceShowS &s )
    {
        if ( s.m_place >= 0 || m_show.m_place >= 0 ) m_furnishNow = true;
        m_show = s;
    }

    /**
     * @brief Something else stands on the round table (a birthday cake): the player's piece steps aside meanwhile. Its top is
     *        0.74 m over the floor at TerracePlaceE::TABLE.
     * @param[in] taken  it is needed
     */
    void reserveTable( bool taken )
    {
        if ( taken != m_tableTaken ) m_furnishNow = true;
        m_tableTaken = taken;
    }

    /**
     * @brief The terrace's camera.
     * @param[out] pos     eye
     * @param[out] target  look-at
     * @param[out] fov     vertical field of view (deg)
     */
    void camera( Vector3 *pos, Vector3 *target, float *fov ) const;

    /**
     * @brief Draws the terrace (also in the shadow pass).
     * @param[in,out] r       the renderer
     * @param[in,out] golfer  poses and draws the figures on the terrace
     */
    void draw( Renderer &r, Golfer &golfer ) const;

    /**
     * @brief Draws the notice board's notes and polaroids over the picture (2D, after the scene; the board faces the
     *        camera, nothing stands before it).
     * @param[in] ui   text
     * @param[in] cam  the frame's camera
     */
    void drawBoard( const Ui &ui, const Camera3D &cam ) const;

    /** @brief Looks for new photos (the photo mode saved one): decoded and shrunk on a worker. */
    void refreshPhotos();

    /** @return how many photos are pinned (the last few) */
    int photoCount() const { return static_cast<int>( m_photos.size() ); }

    /**
     * @param[in] i  0 the newest
     * @return its small texture
     */
    const Texture2D &photo( int i ) const { return m_photos[static_cast<size_t>( i )].m_tex; }

    /** @brief Frees the GPU side (before the window closes). */
    void unload();

    /** @brief The meshes and the figures' places (Clubhouse.cpp). */
    struct PartsS;

private:
    std::unique_ptr<PartsS> m_parts;          ///< the meshes, made by the worker
    std::future<void>       m_build;          ///< the worker
    bool                    m_uploaded = false;
    bool                    m_placed = false;
    Matrix                  m_world = MatrixIdentity();   ///< terrace frame to world
    float                   m_yaw = 0.0f;     ///< the frame's turn
    Vector3                 m_origin{};       ///< the frame's origin (the floor under the camera)
    int                     m_season = 1;     ///< SeasonE shown
    bool                    m_evening = false;
    float                   m_time = 0.0f;
    // What the settings say this frame.
    ClubTrophiesS           m_trophies;
    std::vector<int>        m_golfers;        ///< characters on the terrace
    std::vector<ClubNoteS>  m_notes;
    float                   m_notesAge = 99.0f;   ///< seconds since the notes were made
    // The life.
    struct SparrowS
    {
        int     m_perch = 0;      ///< where it sits
        int     m_from = 0;       ///< where it hops from
        float   m_hop = 1.0f;     ///< 0..1 through a hop (1: sitting)
        float   m_wait = 1.0f;    ///< seconds to the next hop
        float   m_peck = 0.0f;    ///< a peck's clock
        float   m_yaw = 0.0f;     ///< facing (frame)
    };
    std::vector<SparrowS>   m_sparrows;
    struct PuffS
    {
        Vector3 m_pos;            ///< frame
        float   m_age;            ///< seconds
    };
    std::vector<PuffS>      m_smoke;
    float                   m_puffClock = 0.0f;
    unsigned                m_rng = 12345u;
    float                   m_catLook = 0.0f, m_catLookTo = 0.0f, m_catClock = 3.0f, m_catBlink = 2.0f;
    std::vector<float>      m_waveAt;         ///< per golfer: seconds since its wave started (< 0: waiting)
    // The photos.
    struct PhotoS
    {
        std::string m_file;
        Texture2D   m_tex{};
    };
    std::vector<PhotoS>     m_photos;
    struct DecodedS
    {
        std::string m_file;
        Image       m_image{};
    };
    std::future<std::vector<DecodedS>> m_photoJob;
    float                   m_pinAge = 99.0f;     ///< seconds since the newest photo was pinned (its little drop)
    std::string             m_newest;             ///< the newest photo's file shown

    // The player's furniture (Terrace.h).
    TerraceShowS            m_show;                ///< the menu's wish
    bool                    m_tableTaken = false;  ///< reserveTable()
    bool                    m_furnishNow = true;   ///< the settings are asked again now (else once a second, with the notes)
    float                   m_lookK = -1.0f;       ///< < 0: the camera has no place yet
    Vector3                 m_lookEye{}, m_lookTarget{};   ///< the camera on its way (frame)

    /** @brief Hands the choice to the decor and moves the camera towards what is shown. */
    void furnish( float dt, const SettingsS &s );
    /** @brief Where the camera is to stand and look (frame). */
    void lookAt( Vector3 *eye, Vector3 *target ) const;

    /** @return a random number 0..1 */
    float rnd();
    /** @return a point of the terrace's frame in the world */
    Vector3 at( Vector3 local ) const;
};

}   // namespace evergreen
