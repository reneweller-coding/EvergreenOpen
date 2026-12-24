/**
 * @file TerraceMates.h
 * @brief The companions on the terrace: asleep in the beds the player put there, and the one the page "Begleiter" shows on
 *        its stage, doing its tricks. The same rigs as on the course (Critter_Caddie.cpp), made on a worker when needed.
 * @author Rene Weller
 */
#pragma once

#include "Critters.h"

#include <raylib.h>

#include <future>
#include <memory>
#include <vector>

namespace evergreen
{

class Renderer;

/** @brief A bed on the terrace and who lies in it. */
struct TerraceBedS
{
    int     m_companion = 0;   ///< CompanionE
    Vector3 m_at{};            ///< where it lies (the terrace's frame)
    float   m_yaw = 0.0f;      ///< the way the bed's front looks

    bool operator==( const TerraceBedS &o ) const
    {
        return m_companion == o.m_companion && m_yaw == o.m_yaw && m_at.x == o.m_at.x && m_at.y == o.m_at.y &&
               m_at.z == o.m_at.z;
    }
};

/** @brief The companions on the terrace. */
class TerraceMates
{
public:
    /** @brief Who sleeps where. */
    void setBeds( const std::vector<TerraceBedS> &beds );

    /**
     * @brief The page's stage.
     * @param[in] companion  who stands on it (-1: nobody)
     * @param[in] trick      0 .. 4 shown over and over; -1: it sits and looks about
     * @param[in] at         where (the terrace's frame)
     * @param[in] yaw        facing
     */
    void setStage( int companion, int trick, Vector3 at, float yaw );

    /** @return how far the one on the stage has gone from its place (a roll, a prance): the camera goes along */
    Vector3 stageOff() const { return m_stage ? m_stage->m_pos - m_stage->m_home : Vector3{}; }

    /** @brief Winter: the hedgehog's cap and scarf. */
    void setWinter( bool winter ) { m_winter = winter; }

    /**
     * @brief Moves them on.
     * @param[in] dt    seconds
     * @param[in] look  what the one on the stage looks at (the terrace's frame)
     */
    void update( float dt, Vector3 look );

    /**
     * @brief Draws them.
     * @param[in,out] r       the renderer
     * @param[in]     world   terrace frame to world
     * @param[in]     camera  the camera in the terrace's frame
     */
    void draw( Renderer &r, const Matrix &world, Vector3 camera );

    /** @brief Frees the meshes (before the window closes). */
    void unload();

private:
    /** @brief A companion's model, made on a worker. */
    struct RigS
    {
        ModelS            m_model;            ///< its meshes
        ModelS            m_cap;              ///< Christmas time's cap
        int               m_capNode = -1;     ///< ... on this node
        bool              m_winter = false;   ///< dressed for winter
        std::future<void> m_job;              ///< the worker
        bool              m_ready = false;    ///< on the GPU
    };
    /** @return the rig, if it is there (asks for it otherwise; hidden runs wait) */
    RigS *rig( int companion );
    void start( CritterS &c, int companion, Vector3 at, float yaw );

    std::unique_ptr<RigS>     m_rigs[6];
    std::unique_ptr<ModelS>   m_fx;   ///< hearts, flower, crumbs
    std::vector<TerraceBedS>  m_beds;
    std::vector<CritterS>     m_sleepers;   ///< one per bed
    std::unique_ptr<CritterS> m_stage;      ///< the page's
    Mesh                      m_disc{};     ///< ... and its contact shadow
    int                       m_stageTrick = -1;
    bool                      m_winter = false;
};

}   // namespace evergreen
