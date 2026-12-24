/**
 * @file MeshBuilder.h
 * @brief Collects triangles (position, normal, colour, texture coordinates) and uploads them as a raylib mesh.
 *
 * The meshes are not indexed, so a mesh may hold more than 65536 vertices (the terrain, the forest).
 *
 * @author Rene Weller
 */
#pragma once

#include "MathUtil.h"

#include <vector>

namespace evergreen
{

/** @brief Builds a mesh triangle by triangle. */
class MeshBuilder
{
public:
    /**
     * @brief Adds a triangle with a flat normal.
     * @param[in] a      corner (counter-clockwise seen from the front)
     * @param[in] b      corner
     * @param[in] c      corner
     * @param[in] color  colour
     * @param[in] uv     texture coordinates of all three corners
     */
    void triangle( Vector3 a, Vector3 b, Vector3 c, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds one vertex (three make a triangle).
     * @param[in] p      position
     * @param[in] n      normal
     * @param[in] color  colour
     * @param[in] uv     texture coordinates
     */
    void vertex( Vector3 p, Vector3 n, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds one vertex with second texture coordinates of its own.
     * @param[in] p      position
     * @param[in] n      normal
     * @param[in] color  colour
     * @param[in] uv     texture coordinates
     * @param[in] uv2    second texture coordinates
     */
    void vertex2( Vector3 p, Vector3 n, Color color, Vector2 uv, Vector2 uv2 );

    /**
     * @brief From now on every vertex carries its offset from this point (x and y) as its second texture
     *        coordinates: a shader can turn it about the point (the crowd's arms about their shoulders).
     * @param[in] pivot  the point
     */
    void setPivot( Vector3 pivot )
    {
        m_pivot = pivot;
        m_hasPivot = true;
    }

    /** @brief The second texture coordinates are zero again. */
    void clearPivot() { m_hasPivot = false; }

    /**
     * @brief Adds a quad (two triangles) with a flat normal.
     * @param[in] a      corner (counter-clockwise seen from the front)
     * @param[in] b      corner
     * @param[in] c      corner
     * @param[in] d      corner
     * @param[in] color  colour
     * @param[in] uv     texture coordinates of all corners
     */
    void quad( Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds a box.
     * @param[in] centre  centre
     * @param[in] axisX   half extent and direction of the first axis
     * @param[in] axisY   half extent and direction of the second axis
     * @param[in] axisZ   half extent and direction of the third axis
     * @param[in] color   colour
     * @param[in] uv      texture coordinates of all corners
     */
    void box( Vector3 centre, Vector3 axisX, Vector3 axisY, Vector3 axisZ, Color color, Vector2 uv = { 0.0f, 0.0f } );

    /**
     * @brief Adds an axis-aligned box.
     * @param[in] centre  centre
     * @param[in] size    full extents
     * @param[in] color   colour
     */
    void cube( Vector3 centre, Vector3 size, Color color );

    /**
     * @brief Adds a cone or a cylinder (a frustum) standing on its base.
     * @param[in] base       centre of the base
     * @param[in] height     height (along +y)
     * @param[in] radiusLow  radius at the base
     * @param[in] radiusTop  radius at the top
     * @param[in] sides      sides
     * @param[in] color      colour of the base
     * @param[in] colorTop   colour of the top
     * @param[in] capped     close the top
     */
    void frustum( Vector3 base, float height, float radiusLow, float radiusTop, int sides, Color color, Color colorTop,
                  bool capped = false );

    /**
     * @brief Adds a cylinder between two points.
     * @param[in] a       one end
     * @param[in] b       the other end
     * @param[in] radius  radius
     * @param[in] sides   sides
     * @param[in] color   colour
     */
    void tube( Vector3 a, Vector3 b, float radius, int sides, Color color );

    /**
     * @brief Adds another builder's triangles, moved and turned (things made in their own frame, merged into one mesh).
     * @param[in] other  the other builder
     * @param[in] at     its place (turned and moved, not sheared)
     */
    void append( const MeshBuilder &other, const Matrix &at );

    /** @return how many vertices so far */
    size_t size() const { return m_pos.size() / 3; }

    /** @return the vertices' positions so far (x, y, z after each other) */
    const std::vector<float> &positions() const { return m_pos; }

    /** @return the vertices' second texture coordinates so far (the leaf clusters' corners, Foliage.h) */
    const std::vector<float> &offsets() const { return m_uv2; }

    /** @return nothing added */
    bool empty() const { return m_pos.empty(); }

    /**
     * @brief Uploads the mesh to the GPU (or, on a thread that deferUploads(), only makes it: uploadPending() later).
     * @return the mesh (vertexCount 0 when empty)
     */
    Mesh build() const;

    /**
     * @brief For a worker thread: build() makes the meshes without touching the GPU (the GL context belongs to the
     *        main thread); the main thread hands them to uploadPending() before they are drawn.
     * @param[in] on  for the calling thread
     */
    static void deferUploads( bool on );

private:
    std::vector<float>         m_pos;   ///< xyz per vertex
    std::vector<float>         m_nrm;   ///< xyz per vertex
    std::vector<float>         m_uv;    ///< uv per vertex
    std::vector<unsigned char> m_col;   ///< rgba per vertex
    std::vector<float>         m_uv2;   ///< second uv per vertex (offset from the pivot)
    Vector3                    m_pivot{};          ///< see setPivot()
    bool                       m_hasPivot = false; ///< a pivot is set
    bool                       m_anyPivot = false; ///< some vertex had one (the mesh gets texcoords2)
};

/**
 * @brief Uploads a mesh that a worker thread built with deferred uploads (no-op for an uploaded or empty one).
 * @param[in,out] mesh  the mesh
 */
void uploadPending( Mesh &mesh );

}   // namespace evergreen
