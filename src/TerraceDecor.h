/**
 * @file TerraceDecor.h
 * @brief The player's pieces on the terrace (Terrace.h), as Clubhouse draws them: made on a worker into a few merged meshes
 *        whenever the choice changes (the old picture stays until the new one is ready, a frame or two), the moving parts
 *        and the halos of the lamps apart, the companions in their beds (TerraceMates.h).
 * @author Rene Weller
 */
#pragma once

#include "Terrace.h"
#include "TerraceItems.h"
#include "TerraceMates.h"

#include <raylib.h>

#include <future>
#include <map>
#include <memory>
#include <vector>

namespace evergreen
{

class Renderer;

/** @brief What is to be seen. */
struct TerraceViewS
{
    TerraceLayoutS m_layout;               ///< what stands where
    int            m_season = 1;           ///< SeasonE shown
    bool           m_snowman = false;      ///< Christmas time's snowman stands in the garden
    bool           m_tableTaken = false;   ///< something else needs the table (a birthday cake): its piece steps aside
    unsigned       m_there = 0;            ///< the companions that may lie in their beds (bits by CompanionE)

    bool operator==( const TerraceViewS &o ) const = default;
};

/** @brief The pieces, in the terrace's frame. */
class TerraceDecor
{
public:
    TerraceDecor() = default;
    ~TerraceDecor();
    TerraceDecor( const TerraceDecor & ) = delete;
    TerraceDecor &operator=( const TerraceDecor & ) = delete;

    /** @brief What is to be seen from now on; a change starts the worker. */
    void want( const TerraceViewS &v );

    /** @brief The page "Begleiter": who stands on its stage (TerraceMates::setStage()). */
    TerraceMates &mates() { return m_mates; }

    /**
     * @brief Moves it on and takes over what the worker made.
     * @param[in] dt    seconds
     * @param[in] look  the camera in the terrace's frame (the companion on the stage looks at it)
     */
    void update( float dt, Vector3 look );

    /**
     * @brief Draws the pieces (also in the shadow pass).
     * @param[in,out] r        the renderer
     * @param[in]     world    terrace frame to world
     * @param[in]     evening  the evening's light: the lamps glow
     */
    void draw( Renderer &r, const Matrix &world, bool evening );

    /** @brief Frees the meshes (before the window closes). */
    void unload();

private:
    /** @brief A moving part as drawn. */
    struct MoverS
    {
        TerraceMoverS m_how;       ///< its motion (no triangles)
        Mesh          m_mesh{};    ///< its shape
        Matrix        m_frame{};   ///< the piece's frame to the terrace's
    };
    /** @brief A picture of the terrace. */
    struct BuiltS
    {
        TerraceViewS              m_view;      ///< what it shows
        Mesh                      m_plain{};   ///< all the timber and pots
        Mesh                      m_soft{};    ///< all the soft things
        Mesh                      m_lamp{};    ///< all the glass
        std::vector<MoverS>       m_movers;    ///< what moves
        std::vector<TerraceGlowS> m_glow;      ///< halos (the terrace's frame)
        std::vector<TerraceBedS>  m_beds;      ///< who sleeps where
    };
    using CacheT = std::map<int, std::shared_ptr<const TerraceShapeS>>;

    static std::unique_ptr<BuiltS> build( const TerraceViewS &v, CacheT &cache );
    static int itemAt( const TerraceViewS &v, int place );   ///< the piece there (0: none, or the table is taken)
    static void makeShapes( const TerraceViewS &v, CacheT &cache );   ///< the shapes not made yet, on several threads
    static void release( BuiltS &b );
    void take( bool wait );

    TerraceViewS                         m_want;
    bool                                 m_asked = false;   ///< want() was called
    std::unique_ptr<BuiltS>              m_now;             ///< on the GPU
    std::future<std::unique_ptr<BuiltS>> m_job;             ///< the worker
    TerraceViewS                         m_making;          ///< what it makes
    CacheT                               m_cache;           ///< shapes made before (only the worker touches it)
    TerraceMates                         m_mates;
    float                                m_time = 0.0f;
    bool m_firstNow = false;   ///< asked for with the game's start: the first picture waits
};

}   // namespace evergreen
