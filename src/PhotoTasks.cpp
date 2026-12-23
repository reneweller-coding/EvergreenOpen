/**
 * @file PhotoTasks.cpp
 * @brief The twelve photo tasks and what a photo sees (window-free).
 * @author Rene Weller
 */
#include "PhotoTasks.h"

#include "MathUtil.h"

#include <algorithm>
#include <cmath>

namespace evergreen
{

namespace
{

const PhotoTaskS Tasks[PhotoTaskCount] = {
    { "photo_badger", "Fotografiere den Dachs", "Photograph the badger", "Am Waldrand auf Lindenhain, Goldbuche oder Heidekamp.", "At the forest's edge on parkland, autumn and heath courses." },
    { "photo_squirrel", "Fotografiere ein Eichhörnchen", "Photograph a squirrel", "An den Bäumen.", "By the trees." },
    { "photo_duck", "Fotografiere eine Ente", "Photograph a duck", "Am Teich.", "On a pond." },
    { "photo_companion", "Dein Begleiter auf dem Foto", "Your companion in a photo", "Er bleibt beim Ball.", "It stays by the ball." },
    { "photo_pose", "Ein Foto mit Jubelpose", "A photo with a cheer", "Pose an, dann von vorn.", "Pose on, then from the front." },
    { "photo_snow", "Ein Foto im Schnee", "A photo in the snow", "Spiele im Winter.", "Play in winter." },
    { "photo_autumn", "Ein Foto im Herbstlaub", "A photo among autumn leaves", "Spiele im Herbst.", "Play in autumn." },
    { "photo_evening", "Ein Foto am Abend", "A photo in the evening", "Tageszeit Abend oder Nacht.", "Tee time evening or night." },
    { "photo_lantern", "Eine Laterne im Dunkeln", "A lantern in the dark", "Nachts oder auf den letzten Abendlöchern.", "At night or on the last evening holes." },
    { "photo_bridge", "Ein Foto mit Brücke", "A photo with a bridge", "Wo ein Bach den Weg kreuzt.", "Where a brook crosses." },
    { "photo_bench", "Ein Foto mit Bank", "A photo with a bench", "Am Wegrand.", "Beside the way." },
    { "photo_flag", "Die Fahne ganz nah", "The flag up close", "Auf dem Grün.", "On the green." },
};

/** @return the line from a to b runs into the ground or a tree */
bool hidden( const Terrain &t, Vector3 a, Vector3 b )
{
    const Vector3 d = b - a;
    const float   len = Vector3Length( d );
    if ( len < 1.0f ) return false;
    const float end = len - 0.8f;   // the thing itself (a lantern's post, a bench on a slope) is not in its own way
    for ( float u = 0.6f; u < end; u += 0.4f )
    {
        const Vector3 p = a + d * ( u / len );
        if ( p.y < t.heightAt( p.x, p.z ) - 0.05f ) return true;
    }
    for ( const TreeS &tr : t.trees() )
    {
        // The tree's nearest point on the line, seen from above; then the crown's and the trunk's reach there.
        const float mx = tr.m_pos.x + tr.m_crownOff.x, mz = tr.m_pos.z + tr.m_crownOff.y;
        const float dx = d.x, dz = d.z, l2 = dx * dx + dz * dz;
        if ( l2 < 1e-4f ) continue;
        const float u = ( ( mx - a.x ) * dx + ( mz - a.z ) * dz ) / l2;
        if ( u * len < 0.6f || u * len > end ) continue;
        const Vector3 p = a + d * u;
        const float   y = p.y - tr.m_pos.y;
        if ( std::hypot( p.x - mx, p.z - mz ) < crownReach( tr, y ) * 0.85f ) return true;
        if ( y > 0.0f && y < tr.m_trunkTop && std::hypot( p.x - tr.m_pos.x, p.z - tr.m_pos.z ) < tr.m_trunk ) return true;
    }
    return false;
}

/** @return the shot holds such a thing, seen */
bool sees( const PhotoShotS &shot, PhotoThingE thing, const Terrain &t )
{
    return std::any_of( shot.m_subjects.begin(), shot.m_subjects.end(),
                        [&]( const PhotoSubjectS &s ) { return s.m_thing == thing && photoSees( shot, s, t ); } );
}

}   // namespace

const PhotoTaskS &photoTask( int i )
{
    return Tasks[std::clamp( i, 0, PhotoTaskCount - 1 )];
}

bool photoSees( const PhotoShotS &shot, const PhotoSubjectS &s, const Terrain &terrain )
{
    const Vector3 fwd = Vector3Normalize( shot.m_target - shot.m_camera );
    const Vector3 right = Vector3Normalize( Vector3CrossProduct( fwd, { 0.0f, 1.0f, 0.0f } ) );
    const Vector3 up = Vector3CrossProduct( right, fwd );
    const Vector3 mid = s.m_at + Vector3{ 0.0f, s.m_size * 0.5f, 0.0f };
    const Vector3 v = mid - shot.m_camera;
    const float   z = Vector3DotProduct( v, fwd );
    if ( z < 0.4f || z > 60.0f ) return false;
    const float th = std::tan( shot.m_fovy * 0.5f * DegToRad );
    if ( std::fabs( Vector3DotProduct( v, right ) ) > z * th * shot.m_aspect * 0.92f ) return false;
    if ( std::fabs( Vector3DotProduct( v, up ) ) > z * th * 0.9f ) return false;
    if ( s.m_size / ( 2.0f * z * th ) < PhotoMinShare ) return false;
    return !hidden( terrain, shot.m_camera, mid );
}

bool photoTaskMet( int task, const PhotoShotS &shot, const Terrain &terrain )
{
    switch ( task )
    {
    case 0: return sees( shot, PhotoThingE::BADGER, terrain );
    case 1: return sees( shot, PhotoThingE::SQUIRREL, terrain );
    case 2: return sees( shot, PhotoThingE::DUCK, terrain );
    case 3: return sees( shot, PhotoThingE::COMPANION, terrain );
    case 4: return sees( shot, PhotoThingE::POSING, terrain );
    case 5: return shot.m_winter;
    case 6: return shot.m_autumn;
    case 7: return shot.m_dusk > 0.0f;
    case 8: return shot.m_dusk > 0.5f && sees( shot, PhotoThingE::LANTERN, terrain );
    case 9: return sees( shot, PhotoThingE::BRIDGE, terrain );
    case 10: return sees( shot, PhotoThingE::BENCH, terrain );
    case 11: return sees( shot, PhotoThingE::FLAG, terrain );
    default: return false;
    }
}

std::vector<PhotoSubjectS> &photoCritters()
{
    static std::vector<PhotoSubjectS> list;
    return list;
}

}   // namespace evergreen
