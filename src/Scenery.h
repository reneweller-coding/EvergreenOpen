/**
 * @file Scenery.h
 * @brief The meshes of a hole, made from its Terrain: the ground in chunks (finer on and around the green), the
 *        water, the trees (a few prototypes drawn instanced), the flag and the cup, the tee markers, and the
 *        backdrop that closes the horizon (rising wooded hills with their own trees, far blue ridges).
 * @author Rene Weller
 */
#pragma once

#include "Renderer.h"
#include "Terrain.h"

#include <cmath>
#include <vector>

namespace evergreen
{

/** @brief A hole's meshes. */
class Scenery
{
public:
    /**
     * @brief Builds everything for a hole (needs the GPU).
     * @param[in] terrain  the hole
     * @param[in] quality  0 low .. 2 high (the ground's spacing, the backdrop's trees)
     */
    void build( const Terrain &terrain, int quality );

    /** @brief Frees the meshes. */
    void unload();

    /**
     * @brief Draws the hole.
     * @param[in,out] r       the renderer (inside begin()/end() or a shadow pass)
     * @param[in]     camera  where from (chunks behind it are skipped)
     */
    void draw( Renderer &r, const Camera3D &camera ) const;

    /**
     * @brief Draws the water (blended; after everything opaque).
     * @param[in,out] r  the renderer
     */
    void drawWater( Renderer &r ) const;

    /**
     * @brief The wind the flag blows in.
     * @param[in] wind  the air's velocity (m/s)
     */
    void setWind( Vector3 wind ) { m_flagYaw = std::atan2( -wind.z, wind.x ); }

    /** @return the backdrop's height at a point outside the hole's grid (for cameras) */
    float backdropHeight( float x, float z ) const;

    /**
     * @brief The course's mood for the next build(): the sun the tree shade is baked for, and the accent trees
     *        (morning: blossom, midday: golden robinias, afternoon: copper beeches, evening: autumn colours).
     * @param[in] mood  the mood
     */
    void setMood( MoodE mood ) { m_mood = mood; }

    /** @brief The tree and plant prototypes (index into the instance lists). */
    enum ProtoE : int
    {
        BROAD_A = 0, BROAD_B, BROAD_C, CONIFER_A, CONIFER_B, BIRCH, ACCENT, BUSH, TUFT, REED, BROAD_FAR, CONIFER_FAR,
        PROTO_COUNT
    };

private:
    /** @brief A piece of ground. */
    struct ChunkS
    {
        Mesh        m_mesh = {};   ///< indexed
        BoundingBox m_box{};       ///< its extent
    };

    const Terrain      *m_terrain = nullptr;
    std::vector<ChunkS> m_chunks;
    Mesh                m_water = {};
    Mesh                m_backdrop = {};
    Mesh                m_trees[PROTO_COUNT] = {};      ///< see ProtoE
    std::vector<Matrix> m_instances[PROTO_COUNT];       ///< per prototype
    /** @brief Grass tufts of a patch of ground (drawn only near the camera). */
    struct TuftCellS
    {
        Vector2             m_centre{};
        std::vector<Matrix> m_at;
    };
    std::vector<TuftCellS> m_tufts;
    Mesh                m_village = {};                 ///< houses and a church on the backdrop
    Mesh                m_lilies = {};                  ///< water lilies
    Texture2D           m_mask = {};                    ///< the ground's masks (Renderer::setGround)
    MoodE               m_mood = MoodE::AFTERNOON;
    int                 m_quality = 2;
    Mesh                m_pole = {}, m_flag = {}, m_cup = {}, m_marker = {};
    Matrix              m_flagAt{}, m_cupAt{};
    Matrix              m_markers[2]{};
    float               m_flagYaw = 0.0f;   ///< the flag turned to blow downwind
    bool                m_ready = false;

    /** @brief Builds the ground chunks. */
    void buildGround( int quality );
    /** @brief Builds the water. */
    void buildWater();
    /** @brief Builds the backdrop and its trees. */
    void buildBackdrop( int quality );
    /** @brief Builds the tree prototypes. */
    void buildTrees();
    /** @brief Places bushes, grass tufts, reeds and water lilies. */
    void buildPlants();
};

}   // namespace evergreen
