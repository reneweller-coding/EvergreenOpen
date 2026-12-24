/**
 * @file LightTest.cpp
 * @brief The test camera.
 * @author Rene Weller
 */
#include "LightTest.h"

#include "MathUtil.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace evergreen
{

void testCamera( Camera3D &cam, const Terrain &terrain )
{
    static const char *spec = std::getenv( "EVERGREEN_CAM" );
    if ( !spec || !*spec ) return;
    float x = 0.0f, h = 2.0f, z = 0.0f, yaw = 0.0f, pitch = 0.0f, fov = 45.0f;
    if ( std::sscanf( spec, "%f,%f,%f,%f,%f,%f", &x, &h, &z, &yaw, &pitch, &fov ) < 5 ) return;
    const Vector3 at = terrain.tee() + Vector3{ x, 0.0f, z };
    const float   cp = std::cos( pitch * DegToRad );
    cam.position = { at.x, terrain.heightAt( at.x, at.z ) + h, at.z };
    cam.target = cam.position + Vector3{ std::sin( yaw * DegToRad ) * cp, std::sin( pitch * DegToRad ),
                                         std::cos( yaw * DegToRad ) * cp } *
                                    40.0f;
    cam.up = { 0, 1, 0 };
    cam.fovy = fov;
}

}   // namespace evergreen
