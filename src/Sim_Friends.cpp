/**
 * @file Sim_Friends.cpp
 * @brief The friends suite: the hearts (a point a hole, a pat once a hole, never less, what was played before once, also
 *        after a restore), the tricks' table and texts, and every trick of every companion as it moves: nothing through the
 *        floor, nothing hanging in the air, no jump at its start or its end. (Where and when the tricks happen on the course:
 *        the companions suite.)
 * @author Rene Weller
 */
#include "Characters.h"
#include "Companion.h"
#include "CompanionRig.h"
#include "Critters.h"
#include "Friends.h"
#include "MeshBuilder.h"
#include "Sim.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>
#include <string>

namespace evergreen
{

namespace
{

/** @return the settings written to a file and read again */
SettingsS roundTrip( const SettingsS &s )
{
    std::stringstream io;
    writeSettings( io, s );
    SettingsS out;
    readSettings( io, out );
    return out;
}

/** @return the lowest point of a posed companion; node: whose */
float lowest( const CritterS &c, const ModelS &m, int &node )
{
    Matrix       at[MaxNodes];
    bool         on[MaxNodes];
    const float  size = c.m_scale;
    const Matrix root = MatrixMultiply( MatrixMultiply( MatrixScale( size, size, size ), MatrixRotateY( c.m_yaw ) ),
                                        MatrixTranslate( c.m_pos.x, c.m_pos.y, c.m_pos.z ) );
    const int    n = static_cast<int>( std::min<size_t>( m.m_nodes.size(), MaxNodes ) );
    float        low = 1e9f;
    for ( int i = 0; i < n; ++i )
    {
        const NodeS &nd = c.m_pose[i];
        Matrix       l =
            MatrixMultiply( MatrixScale( nd.m_scale.x, nd.m_scale.y, nd.m_scale.z ), MatrixRotateX( nd.m_rot.x ) );
        l = MatrixMultiply(
            MatrixMultiply( MatrixMultiply( l, MatrixRotateY( nd.m_rot.y ) ), MatrixRotateZ( nd.m_rot.z ) ),
            MatrixTranslate( nd.m_pos.x, nd.m_pos.y, nd.m_pos.z ) );
        at[i] = MatrixMultiply( l, nd.m_parent >= 0 ? at[nd.m_parent] : root );
        on[i] = nd.m_on && ( nd.m_parent < 0 || on[nd.m_parent] );
        if ( !on[i] || nd.m_mesh < 0 ) continue;
        const Mesh &mesh = m.m_meshes[static_cast<size_t>( nd.m_mesh )];
        for ( int v = 0; v < mesh.vertexCount; v += 3 )
        {
            const float y =
                Vector3Transform( { mesh.vertices[v * 3], mesh.vertices[v * 3 + 1], mesh.vertices[v * 3 + 2] }, at[i] )
                    .y;
            if ( y < low ) low = y, node = i;
        }
    }
    return low;
}

/** @brief Every trick on the terrace's stage, thirty pictures a second. */
void tricksMove( SimLog &log )
{
    int deep = 0, high = 0, jumps = 0, broken = 0, seen = 0, reported = 0;
    for ( int k = 0; k < companionCount(); ++k )
    {
        ModelS m;
        MeshBuilder::deferUploads( true );
        buildCompanion( m, k, false );
        MeshBuilder::deferUploads( false );
        for ( int h = -1; h < FriendHearts; ++h )
        {
            CritterS c;
            c.m_companion = k, c.m_scale = companionScale( k ), c.m_model = &m;
            c.m_yaw = c.m_prevYaw = c.m_caddie.m_demoYaw = 0.4f;
            const float           dt = 1.0f / 30.0f, len = h >= 0 ? companionTrickLen( k, h ) : 4.0f;
            std::vector<NodeS>    before;
            Vector3               where{};
            const CompanionStageE mode = h >= 0 ? CompanionStageE::TRICK : CompanionStageE::SLEEP;
            for ( float t = 0.0f; t < 1.0f; t += dt )
                companionStage( c, h >= 0 ? CompanionStageE::SIT : mode, 0, dt, { 1, 0.5f, 3 } );
            float lowMost = 1e9f, floatMost = 0.0f, lowAt = 0.0f;
            int   node = 0, lowNode = 0;
            for ( float t = 0.0f; t < len + 1.0f; t += dt )
            {
                companionStage( c, mode, std::max( 0, h ), dt, { 1, 0.5f, 3 } );
                const float low = lowest( c, m, node );
                if ( !std::isfinite( low + c.m_pos.x + c.m_pos.z ) ) ++broken;
                if ( low < lowMost ) lowMost = low, lowNode = node, lowAt = t;
                if ( c.m_lift <= 0.001f && c.m_airK < 0.0f ) floatMost = std::max( floatMost, low );
                // from picture to picture no limb jumps
                const size_t n = m.m_nodes.size();
                if ( before.size() == n && t > dt * 1.5f )
                    for ( size_t i = 0; i < n; ++i )
                        if ( std::fabs( c.m_pose[i].m_rot.x - before[i].m_rot.x ) > 1.15f ||
                             std::fabs( c.m_pose[i].m_rot.z - before[i].m_rot.z ) > 1.15f ||
                             Vector3Distance( c.m_pose[i].m_pos, before[i].m_pos ) > 0.09f )
                        {
                            ++jumps;
                            if ( reported++ < 12 )
                                log.info( "  %s, trick %d: node %d jumps at %.2f s (%.2f %.2f, %.3f)",
                                          companionInfo( k ).m_id, h + 1, static_cast<int>( i ), t,
                                          c.m_pose[i].m_rot.x - before[i].m_rot.x,
                                          c.m_pose[i].m_rot.z - before[i].m_rot.z,
                                          Vector3Distance( c.m_pose[i].m_pos, before[i].m_pos ) );
                            break;
                        }
                before.assign( c.m_pose, c.m_pose + n );
                where = c.m_pos;
            }
            ++seen;
            const float size = c.m_scale;
            if ( lowMost < -0.028f * size )
                ++deep, log.info( "  %s, trick %d: %.3f m under the floor (node %d at %.2f s)", companionInfo( k ).m_id,
                                  h + 1, -lowMost, lowNode, lowAt );
            if ( floatMost > 0.03f * size )
                ++high, log.info( "  %s, trick %d: %.3f m over the floor, not jumping", companionInfo( k ).m_id, h + 1,
                                  floatMost );
        }
        for ( Mesh &mesh : m.m_meshes )   // never on a GPU: only the main memory to give back
        {
            MemFree( mesh.vertices ), MemFree( mesh.normals ), MemFree( mesh.texcoords ), MemFree( mesh.texcoords2 ),
                MemFree( mesh.colors ), MemFree( mesh.indices );
            mesh = Mesh{};
        }
    }
    log.check( broken == 0, "%d movements (thirty tricks, six ways of sleeping) stay finite (%d broken)", seen,
               broken );
    log.check( deep == 0, "no paw, nose or tail goes through the floor (%d movements)", deep );
    log.check( high == 0, "nobody hangs in the air without jumping (%d movements)", high );
    log.check( jumps == 0, "no limb jumps from one picture to the next (%d)", jumps );
}

void friendsSuite( SimLog &log, unsigned seed )
{
    (void)seed;
    // The hearts.
    bool rises = friendNeeds( 0 ) == 0;
    for ( int h = 1; h <= FriendHearts; ++h )
        rises = rises && friendNeeds( h ) > friendNeeds( h - 1 ) && friendHeartsOf( friendNeeds( h ) ) == h &&
                friendHeartsOf( friendNeeds( h ) - 1 ) == h - 1;
    log.check( rises, "five hearts, each a little further than the last (%d, %d, %d, %d, %d points)", friendNeeds( 1 ),
               friendNeeds( 2 ), friendNeeds( 3 ), friendNeeds( 4 ), friendNeeds( 5 ) );
    SettingsS s;
    int       won = 0, holesTo[FriendHearts + 1] = {};
    bool      never = true, once = true;
    int       last = 0;
    for ( int hole = 1; hole <= 80; ++hole )
    {
        const int p = friendPoints( s, 2 );
        const int a = friendPet( s, 2 ), b = friendPet( s, 2 ),
                  c = friendPet( s, 2 );   // petted three times: it counts once
        once = once && friendPoints( s, 2 ) == p + 1 && b == 0 && c == 0;
        const int d = friendHole( s, 2 );
        once = once && friendPoints( s, 2 ) == p + 2;
        never = never && friendHearts( s, 2 ) >= last;
        for ( int got : { a, d } )
            if ( got > 0 ) never = never && got == last + 1, last = got, ++won, holesTo[got] = hole;
    }
    log.check( once, "a hole together is a point, petting one more, once a hole however often" );
    log.check( never && won == FriendHearts && last == FriendHearts,
               "the hearts come one after the other and never go" );
    log.check(
        holesTo[1] <= 3 && holesTo[2] <= 9 && holesTo[5] >= 36 && holesTo[5] <= 72,
        "with a pat each hole: the first heart at hole %d, the second at %d, the third at %d, the fourth at %d, the fifth at %d",
        holesTo[1], holesTo[2], holesTo[3], holesTo[4], holesTo[5] );
    bool apart = true;
    for ( int i = 0; i < companionCount(); ++i ) apart = apart && ( i == 2 ) == ( friendPoints( s, i ) > 0 );
    log.check( apart, "each companion has its own hearts" );
    // What was played before.
    SettingsS old;
    old.m_stats["holes"] = 163.0f;
    const int who = companionOf( old, character( old.m_playerChar[0] ).m_id );
    friendStart( old );
    const int start = friendPoints( old, who );
    friendStart( old );
    SettingsS back = roundTrip( old );
    friendStart( back );
    friendHole( back, who );
    SettingsS again = roundTrip( back );
    friendStart( again );
    log.check( start > friendNeeds( 3 ) && start < friendNeeds( FriendHearts ) && friendPoints( old, who ) == start &&
                   friendPoints( again, who ) == start + 1,
               "163 holes from before count once (%d points, %d hearts), also when saved, restored and started again",
               start, friendHeartsOf( start ) );
    bool family = true;   // a hot seat's: every player's companion, and nobody else's
    for ( int i = 0; i < companionCount(); ++i )
    {
        bool theirs = false;
        for ( int c : old.m_playerChar ) theirs = theirs || companionOf( old, character( c ).m_id ) == i;
        family = family && friendPoints( old, i ) == ( theirs ? start : 0 );
    }
    log.check( family, "... for the companions of all four players' golfers, for no other" );
    SettingsS backup;   // an older save's backup, restored over the present one: its own holes, once
    backup.m_stats["holes"] = 40.0f;
    SettingsS restored = roundTrip( backup );
    friendStart( restored ), friendStart( restored );
    log.check( friendPoints( restored, who ) == 20,
               "a backup from before the friendship starts with its own holes (%d points)",
               friendPoints( restored, who ) );
    SettingsS fresh;
    friendStart( fresh );
    log.check( friendPoints( fresh, who ) == 0, "a new player starts without hearts" );
    // The tricks.
    bool texts = true, brings = true, lengths = true;
    for ( int k = 0; k < companionCount(); ++k )
    {
        std::set<int> kinds;
        int           gifts = 0;
        for ( int h = 0; h < FriendHearts; ++h )
        {
            const FriendTrickS &t = friendTrick( k, h );
            texts = texts && *t.m_nameDe && *t.m_nameEn && *t.m_lineDe && *t.m_lineEn;
            kinds.insert( static_cast<int>( t.m_trick ) );
            gifts += companionTrickBrings( k, h ) ? 1 : 0;
            lengths = lengths && companionTrickLen( k, h ) >= 1.5f && companionTrickLen( k, h ) <= 6.0f;
        }
        texts = texts && kinds.size() == FriendHearts;
        brings = brings && gifts == 1 && companionTrickBrings( k, 3 );
    }
    log.check(
        texts && brings && lengths,
        "each companion has five different tricks with names and lines, the fourth brings something, none takes longer than six seconds" );
    bool picks = friendPick( 0, -1, 0.5f, true ) == -1;
    int  count[FriendHearts] = {};
    for ( int h = 1; h <= FriendHearts; ++h )
        for ( int was = -1; was < h; ++was )
            for ( int i = 0; i < 100; ++i )
            {
                const int t = friendPick( h, was, i / 100.0f, true ), q = friendPick( h, was, i / 100.0f, false );
                picks =
                    picks && t >= 0 && t < h && ( h == 1 || t != was ) && q >= 0 && q < std::min( h, FriendHearts - 1 );
                if ( h == FriendHearts ) ++count[t];
            }
    for ( int c : count ) picks = picks && c > 0;
    log.check( picks, "a trick is one of those learned and not twice the same" );
    tricksMove( log );
}

const SimSuiteRegistrarS g_friends( "friends", &friendsSuite );

}   // namespace

}   // namespace evergreen
