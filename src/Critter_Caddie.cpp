/**
 * @file Critter_Caddie.cpp
 * @brief The caddie companions (Companion.h, PLAN_0.5 1A): the dachshund, the badger, the fox cub, the hedgehog, the
 *        duck and the lamb. Each walks its own way without sliding feet (the dachshund's walk and trot, the badger's
 *        rolling shuffle, the fox cub's bouncy trot, the hedgehog's scurry and, for the long way, its roll as a ball,
 *        the duck's waddle and short flights, the lamb's trot), sits, shows joy, comforts, shakes off the rain and
 *        wiggles when petted (hearts puff up). Its jobs: heel beside the player (never on the line of play, never in
 *        the swing, never in water), holding the flag on putts (it steps aside before the ball comes), sitting by a
 *        ball in the rough, a sniff into the wind while aiming, one call as a hint on "easy". Also the wild badger at
 *        the forest's edge (an album kind that brings the badger companion).
 * @author Rene Weller
 */
#include "Career.h"
#include "Companion.h"
#include "CompanionRig.h"
#include "CritterQuad.h"
#include "Feasts.h"
#include "Friends.h"
#include "Stickers.h"
#include "Xmas.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace evergreen
{

// ---- The companions' table and the settings ------------------------------------------------------------------

namespace
{

const CompanionInfoS g_info[static_cast<int>( CompanionE::COUNT )] = {
    { "dachshund", "Dackel", "Dachshund", "Treu an deiner Seite: hält die Fahne, sitzt bei deinem Ball und wedelt, wenn du ihn streichelst.",
      "Always at your side: holds the flag, sits by your ball and wags when you pet him.", nullptr },
    { "badger", "Dachs", "Badger", "Gemütlich und gründlich: beschnuppert jeden Halm und tanzt vor Freude.",
      "Cosy and thorough: sniffs every blade of grass and dances for joy.", "critter:badger" },
    { "foxcub", "Fuchswelpe", "Fox cub", "Verspielt und flink: verbeugt sich zum Spielen und springt vor Freude.",
      "Playful and quick: bows to play and pounces for joy.", "critter:fox" },
    { "hedgehog", "Igel", "Hedgehog", "Klein, aber eifrig: rollt sich für weite Wege zur Kugel und kugelt dir hinterher.",
      "Small but keen: curls into a ball for the long way and rolls after you.", "critter:hedgehog" },
    { "duck", "Ente", "Duck", "Watschelt neben dir her, flattert für weite Wege und quakt dir einen Tipp zu.",
      "Waddles beside you, flutters for the long way and quacks you a tip.", "critter:duck" },
    { "lamb", "Lamm", "Lamb", "Weich wie eine Wolke: springt vor Freude mit allen vier Beinen in die Luft.",
      "Soft as a cloud: leaps for joy with all four feet off the ground.", "critter:sheep" },
};

/** @return the album entry was found */
bool foundInAlbum( const SettingsS &s, const char *key )
{
    if ( !key ) return true;
    const auto it = s.m_stats.find( key );
    return ( it != s.m_stats.end() && it->second > 0.0f ) || s.m_discovered.count( key ) > 0;
}

}   // namespace

const CompanionInfoS &companionInfo( int i )
{
    return g_info[std::clamp( i, 0, companionCount() - 1 )];
}

bool companionUnlocked( const SettingsS &s, int i )
{
    if ( i <= 0 || i >= companionCount() ) return i == 0;
    return foundInAlbum( s, companionInfo( i ).m_album ) || unlockAll( s );
}

bool companionFromUnlockAll( const SettingsS &s, int i )
{
    return i > 0 && i < companionCount() && !foundInAlbum( s, companionInfo( i ).m_album ) && unlockAll( s );
}

int companionOf( const SettingsS &s, const std::string &characterId )
{
    const auto it = s.m_companions.find( characterId );
    const int  i = it == s.m_companions.end() ? 0 : it->second;
    return i >= 0 && i < companionCount() && companionUnlocked( s, i ) ? i : 0;
}

void setCompanionOf( SettingsS &s, const std::string &characterId, int i )
{
    s.m_companions[characterId] = std::clamp( i, 0, companionCount() - 1 );
}

int nextCompanion( const SettingsS &s, int cur, int dir )
{
    const int n = companionCount();
    int       i = std::clamp( cur, 0, n - 1 );
    for ( int k = 0; k < n; ++k )
    {
        i = ( i + ( dir < 0 ? n - 1 : 1 ) ) % n;
        if ( companionUnlocked( s, i ) ) return i;
    }
    return cur;
}

SoundE companionVoice( int i, CompanionCallE call, float *strength )
{
    float  k = 0.7f;
    SoundE s = SoundE::DOG_BARK;
    switch ( static_cast<CompanionE>( std::clamp( i, 0, companionCount() - 1 ) ) )
    {
    case CompanionE::DACHSHUND:
        s = call == CompanionCallE::TIP ? SoundE::DOG_BARK : call == CompanionCallE::HAPPY ? SoundE::DOG_YIP : SoundE::DOG_WHINE;
        if ( call == CompanionCallE::SNIFF ) k = 0.0f;
        break;
    case CompanionE::BADGER: s = SoundE::BADGER_HUFF, k = call == CompanionCallE::SNIFF ? 0.0f : 0.7f; break;
    case CompanionE::FOX_CUB: s = SoundE::FOX_YIP, k = call == CompanionCallE::SNIFF || call == CompanionCallE::COMFORT ? 0.0f : 0.7f; break;
    case CompanionE::HEDGEHOG: s = call == CompanionCallE::SNIFF ? SoundE::HEDGEHOG_SNIFF : SoundE::HEDGEHOG_HUFF, k = 0.75f; break;
    case CompanionE::DUCK: s = SoundE::DUCK_QUACK, k = call == CompanionCallE::SNIFF ? 0.0f : 0.65f; break;
    case CompanionE::LAMB: s = SoundE::SHEEP_BLEAT, k = call == CompanionCallE::SNIFF ? 0.0f : 0.6f; break;
    default: break;
    }
    if ( call == CompanionCallE::PET || call == CompanionCallE::COMFORT ) k *= 0.8f;
    if ( strength ) *strength = k;
    return s;
}

// ---- Shapes ------------------------------------------------------------------------------------------------------

namespace
{

/** @brief What the companion does for the player. */
enum CaddieJobE : int { CJ_HEEL = 0, CJ_FLAG, CJ_ASIDE, CJ_FETCH, CJ_BALL };

/** @brief What it shows. */
enum CaddieActE : int { CA_NONE = 0, CA_PET, CA_COMFORT, CA_HAPPY, CA_SHAKE, CA_BARK, CA_SNIFF, CA_TRICK, CA_TRICK_LAST = CA_TRICK + FriendHearts - 1 };

/** @brief The close-up's acts (--critter-closeup caddie:<id>, EVERGREEN_CADDIE_ACT). */
enum CaddieDemoE : int { CD_WALK = 0, CD_TROT, CD_SIT, CD_HAPPY, CD_PET, CD_COMFORT, CD_SHAKE, CD_SNIFF, CD_FLAG, CD_BARK, CD_TRICK1, CD_TRICK2, CD_TRICK3, CD_TRICK4, CD_TRICK5, CD_COUNT };
const char *DemoNames[CD_COUNT] = { "walk", "trot", "sit", "happy", "pet", "comfort", "shake", "sniff", "flag", "bark", "trick1", "trick2", "trick3", "trick4", "trick5" };

/** @brief How long an act lasts (s). */
constexpr float ActLen[] = { 0.0f, 2.8f, 3.4f, 2.4f, 1.5f, 0.7f, 2.4f };
constexpr float TrickEase = 0.22f;   ///< seconds out of a trick's pose when it is broken off

/** @return the act is one of the friends' tricks */
bool isTrick( int act )
{
    return act >= CA_TRICK && act <= CA_TRICK_LAST;
}

/** @brief A red collar (or a ribbon) with a golden tag round a quadruped's neck. */
void collar( ModelS &m, const QuadP &p, Color band, Color tag, float bell = 0.0f )
{
    const Vector3 a = { 0.0f, p.m_body.y * 0.15f, p.m_body.z * 0.55f }, b = { 0.0f, p.m_body.y * p.m_neckY, p.m_body.z * p.m_neckZ };
    const Vector3 c = Vector3Lerp( a, b, 0.62f ), ax = Vector3Normalize( b - a );
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( ax, { 1, 0, 0 } ) ), v = { 1, 0, 0 };
    const float   r = lerpf( std::min( p.m_body.x, p.m_body.y ) * 0.75f, p.m_head.x * 0.55f, 0.62f ) + 0.004f;
    Sculpt        s;
    for ( int k = 0; k < 16; ++k )
    {
        const float t = k * 2.0f * Pi / 16.0f;
        s.ellipsoid( c + u * ( std::cos( t ) * r ) + v * ( std::sin( t ) * r ), { 0.009f, 0.009f, 0.009f }, band, 0.006f );
    }
    if ( bell > 0.0f ) s.ellipsoid( c - u * ( r + bell * 0.8f ), { bell, bell, bell }, tag, 0.002f );
    else s.ellipsoid( c - u * ( r + 0.006f ), { 0.009f, 0.011f, 0.004f }, tag, 0.002f );
    m.add( Q_BODY, s, {}, {}, 22 );
}

const QuadP &badgerQuad()
{
    static const QuadP p = []
    {
        QuadP q;
        q.m_body = { 0.074f, 0.062f, 0.118f };
        q.m_chest = 1.05f;
        q.m_fur = { 122, 122, 134, 255 };
        q.m_belly = { 74, 72, 80, 255 };
        q.m_inner = { 250, 248, 244, 255 };
        q.m_nose = { 34, 30, 32, 255 };
        q.m_paw = { 40, 38, 44, 255 };
        q.m_blush = { 255, 150, 150, 90 };
        q.m_head = { 0.058f, 0.052f, 0.062f };
        q.m_neckY = 0.4f, q.m_neckZ = 0.9f;
        q.m_muzzle = 1.45f, q.m_muzzleW = 0.82f, q.m_cheek = 0.45f;
        q.m_ear = EarE::SMALL, q.m_earR = { 0.017f, 0.016f, 0.006f }, q.m_earX = 0.7f;
        q.m_twoSeg = false, q.m_legUp = 0.024f, q.m_legLow = 0.02f, q.m_legR = 0.017f, q.m_pawR = 0.019f;
        q.m_hipX = 0.62f, q.m_hipFore = 0.62f, q.m_hipHind = 0.6f;
        q.m_tail = TailE::PUFF, q.m_tailLen = 0.05f, q.m_tailC = { 150, 150, 160, 255 };
        q.m_eye = 0.23f, q.m_eyeX = 0.42f, q.m_eyeY = 0.2f, q.m_iris = { 70, 46, 30, 255 };
        q.m_stride = 0.085f, q.m_sitPitch = 0.55f, q.m_outline = 0.0034f;
        return q;
    }();
    return p;
}

/** @brief The badger's white face with its two black stripes. */
void badgerFace( Sculpt &s, const QuadP &p )
{
    const Vector3 hc = quadHeadCentre( p ), H = p.m_head;
    const Color   white = { 252, 250, 246, 255 }, black = { 30, 28, 34, 255 };
    s.paint( hc + Vector3{ 0.0f, H.y * 0.15f, H.z * 0.3f }, { H.x * 1.25f, H.y * 1.25f, H.z * 1.1f }, white, 0.2f );
    for ( float sd : { 1.0f, -1.0f } )
        s.paint( { sd * H.x * 0.46f, hc.y + H.y * 0.3f, hc.z + H.z * 0.1f }, { H.x * 0.25f, H.y * 0.62f, H.z * 1.25f }, black, 0.15f, { 0.3f, 0.0f, 0.0f } );
    s.paint( hc + Vector3{ 0.0f, -H.y * 0.25f, H.z * 1.35f }, { H.x * 0.45f, H.y * 0.35f, H.z * 0.45f }, white, 0.25f );
}

/** @brief The winter hedgehog's knitted cap: a red dome pushed back on the head, a cream rolled brim, a bobble (the head's frame). */
void hedgehogCap( Sculpt &s, const QuadP &p )
{
    const Vector3 hc = quadHeadCentre( p ), H = p.m_head;
    const Color   wool = { 214, 70, 74, 255 }, cream = { 250, 240, 224, 255 };
    s.ellipsoid( hc + Vector3{ 0.0f, H.y * 0.8f, -H.z * 0.18f }, { H.x * 1.0f, H.y * 0.6f, H.z * 0.9f }, wool, H.x * 0.08f );
    // the brim: cream rolls round the head, higher at the front (the eyes stay clear)
    constexpr int Rolls = 14;
    for ( int k = 0; k < Rolls; ++k )
    {
        const float a = 2.0f * Pi * k / Rolls, y = 0.3f + 0.24f * std::sin( a ), r = std::sqrt( std::max( 0.05f, 1.0f - y * y ) ) * 1.02f;
        s.ellipsoid( hc + Vector3{ std::cos( a ) * H.x * r, y * H.y, std::sin( a ) * H.z * r }, { H.x * 0.14f, H.x * 0.12f, H.x * 0.14f }, cream, H.x * 0.05f );
    }
    s.ellipsoid( hc + Vector3{ 0.0f, H.y * 1.4f, -H.z * 0.26f }, { H.x * 0.32f, H.x * 0.32f, H.x * 0.32f }, cream, H.x * 0.03f );
}

/** @brief The winter hedgehog's scarf: a ring of red and cream wool round the neck and an end hanging down the side. */
void hedgehogScarf( ModelS &m, const QuadP &p )
{
    const Vector3 a = { 0.0f, p.m_body.y * 0.15f, p.m_body.z * 0.55f }, b = { 0.0f, p.m_body.y * p.m_neckY, p.m_body.z * p.m_neckZ };
    const Vector3 c = Vector3Lerp( a, b, 0.62f ), ax = Vector3Normalize( b - a );
    const Vector3 u = Vector3Normalize( Vector3CrossProduct( ax, { 1, 0, 0 } ) ), v = { 1, 0, 0 };
    const float   r = lerpf( std::min( p.m_body.x, p.m_body.y ) * 0.75f, p.m_head.x * 0.55f, 0.62f ) + 0.013f;
    const Color   red = { 214, 70, 74, 255 }, cream = { 250, 240, 224, 255 };
    Sculpt        s;
    for ( int k = 0; k < 18; ++k )
    {
        const float t = k * 2.0f * Pi / 18.0f;
        s.ellipsoid( c + u * ( std::cos( t ) * r ) + v * ( std::sin( t ) * r ), { 0.017f, 0.017f, 0.017f }, k % 3 == 0 ? cream : red, 0.006f );
    }
    const Vector3 end = c - u * ( r * 0.55f ) + v * ( r * 0.95f ) + Vector3{ 0.0f, -0.02f, 0.0f };
    s.ellipsoid( end, { 0.01f, 0.03f, 0.008f }, red, 0.004f );
    s.paint( end + Vector3{ 0.0f, -0.016f, 0.0f }, { 0.014f, 0.005f, 0.012f }, cream, 0.3f );
    m.add( Q_BODY, s, {}, {}, 22 );
}

const QuadP &foxCubQuad()
{
    static const QuadP p = []
    {
        QuadP q = foxQuad();
        q.m_body = { 0.042f, 0.046f, 0.076f };
        q.m_fur = { 238, 136, 66, 255 };
        q.m_head = { 0.062f, 0.056f, 0.06f };
        q.m_muzzle = 1.2f, q.m_cheek = 0.9f;
        q.m_earR = { 0.027f, 0.054f, 0.009f };
        q.m_legUp = 0.036f, q.m_legLow = 0.034f, q.m_legR = 0.0115f, q.m_pawR = 0.0135f;
        q.m_tailLen = 0.19f;
        q.m_eye = 0.3f;
        q.m_blush = { 255, 150, 140, 110 };
        q.m_stride = 0.13f, q.m_outline = 0.0034f;
        return q;
    }();
    return p;
}

const QuadP &hedgehogMate()
{
    static const QuadP p = []
    {
        QuadP q = hedgehogQuad();
        q.m_legUp = 0.016f, q.m_legLow = 0.012f;   // a little more leg to walk on
        q.m_sitPitch = 0.5f;
        q.m_stride = 0.055f;
        return q;
    }();
    return p;
}

/** @return the companion is a quadruped (all but the duck) */
bool isQuad( int k )
{
    return k != static_cast<int>( CompanionE::DUCK );
}

/** @return a quadruped companion's proportions */
const QuadP &quadOf( int k )
{
    switch ( static_cast<CompanionE>( k ) )
    {
    case CompanionE::BADGER: return badgerQuad();
    case CompanionE::FOX_CUB: return foxCubQuad();
    case CompanionE::HEDGEHOG: return hedgehogMate();
    case CompanionE::LAMB: return lambQuad();
    default: return dachshundQuad();
    }
}

/** @brief The duck on land: a round body, a short neck, a flat bill, orange legs with webbed feet. */
void buildDuckMate( ModelS &m )
{
    const Color body = { 196, 150, 104, 255 }, belly = { 236, 210, 168, 255 }, head = { 180, 136, 94, 255 }, beak = { 255, 190, 60, 255 };
    const Color foot = { 255, 150, 50, 255 }, wingC = { 160, 118, 80, 255 };
    const Vector3 br = DuckBody;
    m.m_outline = 0.003f;
    m.m_shadow = 0.085f;
    {
        Sculpt s;
        s.ellipsoid( {}, br, body, 0.0f );
        s.ellipsoid( { 0.0f, br.y * 0.15f, br.z * 0.5f }, { br.x * 0.88f, br.y * 0.92f, br.z * 0.55f }, body, br.y * 0.6f );
        s.ellipsoid( { 0.0f, br.y * 0.45f, -br.z * 0.85f }, { br.x * 0.5f, br.y * 0.4f, br.z * 0.3f }, body, br.y * 0.5f );
        s.paintBelow( -br.y * 0.1f, br.y * 0.35f, belly );
        s.paint( { 0.0f, br.y * 0.85f, -br.z * 0.15f }, { br.x * 0.7f, br.y * 0.4f, br.z * 0.8f }, { 150, 112, 76, 255 }, 0.5f );
        m.add( -1, s, { 0.0f, DuckBodyY, 0.0f }, {}, 32 );
    }
    {
        Sculpt s;   // the neck
        s.cone( { 0.0f, -0.02f, -0.01f }, { 0.0f, 0.035f, 0.0f }, 0.038f, 0.032f, head, 0.0f );
        m.add( D_BODY, s, { 0.0f, br.y * 0.7f, br.z * 0.68f }, {}, 22 );
    }
    const float hr = 0.047f;
    {
        Sculpt s;   // the head with its flat, wide bill and a soft eye stripe
        s.ellipsoid( { 0.0f, hr * 0.55f, hr * 0.15f }, { hr * 0.92f, hr, hr * 1.05f }, head, 0.0f );
        s.ellipsoid( { 0.0f, hr * 0.3f, hr * 1.25f }, { hr * 0.5f, hr * 0.2f, hr * 0.72f }, beak, hr * 0.2f );
        s.paint( { 0.0f, hr * 0.3f, hr * 1.9f }, { hr * 0.25f, hr * 0.2f, hr * 0.12f }, scaleColor( beak, 0.7f ), 0.4f );
        s.paint( { 0.0f, hr * 0.75f, hr * 0.6f }, { hr * 1.2f, hr * 0.1f, hr * 0.6f }, { 110, 80, 54, 255 }, 0.5f );
        for ( float sd : { 1.0f, -1.0f } ) s.paint( { sd * hr * 0.75f, hr * 0.35f, hr * 0.55f }, { hr * 0.25f, hr * 0.18f, hr * 0.25f }, { 255, 140, 130, 120 }, 0.5f );
        m.add( D_NECK, s, { 0.0f, 0.035f, 0.0f }, {}, 30 );
    }
    {
        Sculpt s;   // the tail, tipped up
        s.ellipsoid( { 0.0f, 0.0f, -0.024f }, { 0.03f, 0.012f, 0.04f }, body, 0.0f );
        m.add( D_BODY, s, { 0.0f, br.y * 0.45f, -br.z * 0.9f }, { -0.6f, 0.0f, 0.0f }, 20 );
    }
    for ( int k = 0; k < 2; ++k )
    {
        const float sd = k == 0 ? 1.0f : -1.0f;
        Sculpt      s;   // a wing: a soft leaf along -z from the shoulder, the blue bar painted on
        const float len = 0.12f, width = 0.038f, thick = 0.012f;
        s.ellipsoid( { sd * thick * 0.4f, 0.0f, -len * 0.45f }, { thick, width, len * 0.55f }, wingC, 0.0f, { 0.12f, 0.0f, 0.0f } );
        s.ellipsoid( { sd * thick * 0.2f, -width * 0.15f, -len * 0.85f }, { thick * 0.8f, width * 0.6f, len * 0.3f }, scaleColor( wingC, 0.8f ), len * 0.15f, { 0.2f, 0.0f, 0.0f } );
        s.paint( { sd * thick, width * 0.1f, -len * 0.4f }, { thick * 2.0f, width * 0.22f, len * 0.3f }, { 70, 110, 210, 255 }, 0.4f );
        m.add( D_BODY, s, { sd * br.x * 0.82f, br.y * 0.3f, br.z * 0.32f }, {}, 24 );
    }
    for ( int k = 0; k < 2; ++k )
    {
        const float sd = k == 0 ? 1.0f : -1.0f;
        Sculpt      s;   // a leg with a webbed foot (the foot's sole at -DuckLeg)
        s.cone( {}, { 0.0f, -DuckLeg, 0.0f }, 0.008f, 0.0065f, foot, 0.0f );
        s.ellipsoid( { 0.0f, -DuckLeg + 0.002f, 0.016f }, { 0.019f, 0.0045f, 0.024f }, foot, 0.006f );
        for ( float a : { -0.45f, 0.0f, 0.45f } )
            s.ellipsoid( { std::sin( a ) * 0.02f, -DuckLeg + 0.002f, 0.012f + std::cos( a ) * 0.022f }, { 0.007f, 0.004f, 0.009f }, foot, 0.008f );
        m.add( D_BODY, s, { sd * 0.032f, -br.y * 0.7f, 0.006f }, {}, 18 );
    }
    m.eyes( D_HEAD, { hr * 0.6f, hr * 0.82f, hr * 0.74f }, hr * 0.2f, 0.62f );
}

}   // namespace

void buildCompanion( ModelS &m, int companion, bool winter )
{
    switch ( static_cast<CompanionE>( std::clamp( companion, 0, companionCount() - 1 ) ) )
    {
    case CompanionE::DACHSHUND: kindOps( CritterKindE::DACHSHUND ).m_build( m ); break;
    case CompanionE::BADGER: buildQuad( m, badgerQuad(), &badgerFace ); break;
    case CompanionE::FOX_CUB:
        buildQuad( m, foxCubQuad(), &foxFace );
        collar( m, foxCubQuad(), { 80, 130, 220, 255 }, { 250, 206, 80, 255 } );
        break;
    case CompanionE::HEDGEHOG:
        buildQuad( m, hedgehogMate(), winter && !xmasActive() ? &hedgehogCap : nullptr, &hedgehogCoat );   // at Christmas the pointed cap instead
        if ( winter ) hedgehogScarf( m, hedgehogMate() );
        break;
    case CompanionE::DUCK: buildDuckMate( m ); break;
    case CompanionE::LAMB:
        buildQuad( m, lambQuad(), &sheepFace, &sheepFleece );
        collar( m, lambQuad(), { 226, 70, 80, 255 }, { 250, 206, 80, 255 }, 0.011f );
        break;
    default: break;
    }
}

int buildCompanionCap( ModelS &m, int companion )
{
    const int  k = std::clamp( companion, 0, companionCount() - 1 );
    const bool duck = !isQuad( k );
    // Where it sits: the head's middle and half axes, how wide against the head (between the ears), how far back.
    Vector3 hc, H;
    float   wide = 0.86f, seat = 0.5f, back = -0.12f;
    Color   felt = { 208, 48, 56, 255 };
    if ( duck )
    {
        const float hr = 0.047f;   // buildDuckMate()'s head
        hc = { 0.0f, hr * 0.55f, hr * 0.05f }, H = { hr * 0.92f, hr, hr * 1.0f };
        wide = 0.92f, seat = 0.52f;
    }
    else
    {
        const QuadP &p = quadOf( k );
        hc = quadHeadCentre( p ), H = p.m_head;
        switch ( static_cast<CompanionE>( k ) )
        {
        case CompanionE::FOX_CUB: wide = 0.62f, seat = 0.66f, felt = { 40, 122, 80, 255 }; break;   // between the big ears, fir green on the red fur
        case CompanionE::BADGER: wide = 0.74f, seat = 0.6f; break;
        case CompanionE::LAMB: wide = 0.82f, seat = 0.74f; break;                                      // on the woolly tuft
        case CompanionE::HEDGEHOG: wide = 0.9f, seat = 0.5f, back = -0.16f; break;
        default: wide = 0.8f, seat = 0.56f; break;
        }
    }
    const Color   cream = { 252, 244, 230, 255 };
    const float   w = H.x * wide;                                              // the brim's half width
    const Vector3 at = hc + Vector3{ 0.0f, H.y * seat, H.z * back };           // the brim's middle
    Sculpt        s;
    s.ellipsoid( at + Vector3{ 0.0f, w * 0.12f, 0.0f }, { w * 0.96f, w * 0.72f, w * 0.96f }, felt, 0.0f );
    s.cone( at + Vector3{ 0.0f, w * 0.2f, 0.0f }, at + Vector3{ 0.0f, w * 1.15f, -w * 0.12f }, w * 0.86f, w * 0.46f, felt, w * 0.2f );
    // the tip: up, over and down to the left side
    const Vector3 a = at + Vector3{ 0.0f, w * 1.1f, -w * 0.12f }, b = at + Vector3{ w * 0.35f, w * 2.15f, -w * 0.25f }, c = at + Vector3{ w * 1.25f, w * 1.3f, -w * 0.3f };
    s.tube( a, b, c, w * 0.46f, w * 0.15f, 0.0f, felt, felt, 10, w * 0.16f );
    // the fluffy brim, tilted up over the brow, and the bobble
    constexpr int Rolls = 16;
    for ( int i = 0; i < Rolls; ++i )
    {
        const float t = 2.0f * Pi * i / Rolls;
        s.ellipsoid( at + Vector3{ std::cos( t ) * w, w * 0.1f * std::sin( t ), std::sin( t ) * w }, { w * 0.25f, w * 0.23f, w * 0.25f }, cream, w * 0.07f );
    }
    s.ellipsoid( c + Vector3{ w * 0.06f, -w * 0.12f, 0.0f }, { w * 0.32f, w * 0.32f, w * 0.32f }, cream, w * 0.03f );
    m.m_shadow = 0.0f;
    m.add( -1, s, {}, {}, 34 );
    return duck ? static_cast<int>( D_HEAD ) : static_cast<int>( Q_HEAD );
}

Vector3 buildCompanionRod( Mesh &rod, Mesh &ribbon, Vector3 &foot, int companion )
{
    const int  k = std::clamp( companion, 0, companionCount() - 1 );
    // The back behind the shoulders, the body's half axes there, and the head's middle and height.
    Vector3 B = DuckBody, head = { 0.0f, DuckBody.y * 0.7f + 0.06f, DuckBody.z * 0.68f + 0.012f };
    float   top = head.y + 0.05f;
    if ( isQuad( k ) )
    {
        const QuadP &p = quadOf( k );
        B = p.m_body;
        head = headJoint( p ) + quadHeadCentre( p );
        top = head.y + p.m_head.y * 1.05f + ( k == static_cast<int>( CompanionE::FOX_CUB ) ? p.m_earR.y * 0.7f : 0.0f );
    }
    const float   z = B.z * 0.18f;
    const Vector3 a = { 0.0f, B.y * 0.86f, z }, tip = { B.x * 0.6f, top + 0.104f, head.z + 0.05f }, knee = { 0.0f, top + 0.165f, z - 0.004f };
    MeshBuilder   mb, band;
    Vector3       last = a;
    for ( int i = 1; i <= 14; ++i )
    {
        const float   t = i / 14.0f, u = 1.0f - t;
        const Vector3 p = a * ( u * u ) + knee * ( 2.0f * u * t ) + tip * ( t * t );
        mb.tube( last, p, lerpf( 0.0036f, 0.0022f, t ), 6, { 150, 108, 66, 255 } );
        last = p;
    }
    blob( mb, tip, { 0.0034f, 0.0034f, 0.0034f }, { 150, 108, 66, 255 }, { 120, 84, 52, 255 }, 6, 4 );
    // The ribbon round the shoulders, a bow where the rod is tied.
    const Color red = { 222, 62, 72, 255 };
    Vector3     r0{};
    for ( int i = 0; i <= 20; ++i )
    {
        const float   t = 2.0f * Pi * i / 20.0f;
        const Vector3 p = { std::sin( t ) * B.x * 1.05f, std::cos( t ) * B.y * 1.04f, z };
        if ( i > 0 ) band.tube( r0, p, 0.0042f, 6, red );
        r0 = p;
    }
    for ( float s : { -1.0f, 1.0f } ) blob( band, a + Vector3{ s * 0.012f, 0.009f, 0.0f }, { 0.011f, 0.007f, 0.006f }, red, scaleColor( red, 0.8f ), 9, 6 );
    rod = mb.build();
    ribbon = band.build();
    foot = a;
    return tip;
}

float companionScale( int companion )
{
    static const float s[] = { 1.6f, 1.5f, 1.7f, 2.6f, 1.8f, 1.3f };
    return s[std::clamp( companion, 0, companionCount() - 1 )];
}

void buildCaddieFx( ModelS &m )
{
    m.m_outline = 0.004f;
    {
        Sculpt s;   // a plump heart (in its own unit: 1 = about its height)
        const Color c = { 255, 96, 130, 255 };
        s.ellipsoid( { 0.22f, 0.12f, 0.0f }, { 0.3f, 0.3f, 0.18f }, c, 0.0f );
        s.ellipsoid( { -0.22f, 0.12f, 0.0f }, { 0.3f, 0.3f, 0.18f }, c, 0.06f );
        s.cone( { 0.0f, 0.05f, 0.0f }, { 0.0f, -0.42f, 0.0f }, 0.36f, 0.04f, c, 0.12f );
        s.paint( { -0.24f, 0.26f, 0.15f }, { 0.1f, 0.08f, 0.06f }, { 255, 220, 230, 255 }, 0.4f );
        m.add( -1, s, {}, {}, 26 );
    }
    {
        Sculpt s;   // a drop
        const Color c = { 150, 206, 255, 255 };
        s.ellipsoid( { 0.0f, -0.1f, 0.0f }, { 0.3f, 0.32f, 0.3f }, c, 0.0f );
        s.cone( { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.45f, 0.0f }, 0.26f, 0.03f, c, 0.1f );
        m.add( -1, s, {}, {}, 18 );
    }
    {
        MeshBuilder b;   // a daisy held crosswise in the mouth: the stem along x, the blossom at its left end (in model units)
        const Color stem = { 104, 160, 76, 255 }, petal = { 255, 252, 246, 255 };
        b.tube( { -0.05f, -0.004f, 0.0f }, { 0.0f, 0.0f, 0.004f }, 0.0028f, 6, stem );
        b.tube( { 0.0f, 0.0f, 0.004f }, { 0.052f, 0.006f, 0.0f }, 0.0028f, 6, stem );
        blob( b, { -0.02f, 0.004f, 0.01f }, { 0.014f, 0.003f, 0.006f }, stem, 7, 4 );
        // the blossom looks up and to the front: its face shows in the mouth as well as on the ground
        MeshBuilder f;
        for ( int i = 0; i < 9; ++i )
        {
            MeshBuilder one;
            blob( one, { 0.0f, 0.0f, 0.0195f }, { 0.0072f, 0.0034f, 0.0125f }, petal, 8, 5 );
            f.append( one, MatrixRotateY( i * 2.0f * Pi / 9.0f ) );
        }
        blob( f, { 0.0f, 0.002f, 0.0f }, { 0.0115f, 0.0062f, 0.0115f }, { 255, 206, 70, 255 }, { 240, 176, 50, 255 }, 10, 6 );
        b.append( f, MatrixMultiply( MatrixMultiply( MatrixRotateX( 0.95f ), MatrixRotateZ( -0.35f ) ), MatrixTranslate( 0.056f, 0.012f, 0.004f ) ) );
        m.add( -1, b );
    }
    {
        Sculpt      s;   // the hedgehog's leaf: orange, its stalk in the mouth
        const Color leaf = { 236, 134, 52, 255 };
        s.ellipsoid( { 0.024f, 0.0f, 0.0f }, { 0.022f, 0.0026f, 0.015f }, leaf, 0.0f );
        s.ellipsoid( { 0.042f, 0.0f, 0.0f }, { 0.013f, 0.0022f, 0.007f }, scaleColor( leaf, 1.08f ), 0.006f );
        for ( float k : { -1.0f, 1.0f } ) s.ellipsoid( { 0.018f, 0.0f, 0.011f * k }, { 0.008f, 0.0022f, 0.009f }, leaf, 0.004f );
        s.cone( { -0.014f, 0.0f, 0.0f }, { 0.006f, 0.0f, 0.0f }, 0.0018f, 0.0022f, { 150, 84, 46, 255 }, 0.002f );
        s.paint( { 0.024f, 0.003f, 0.0f }, { 0.024f, 0.004f, 0.0014f }, { 190, 90, 40, 255 }, 0.2f );
        MeshBuilder flat, b;
        s.build( flat, 40 );
        b.append( flat, MatrixMultiply( MatrixRotateX( 0.95f ), MatrixTranslate( 0.0f, 0.008f, 0.004f ) ) );   // its face to the front and up, like the daisy's
        m.add( -1, b );
    }
    {
        MeshBuilder b;   // a crumb of earth
        blob( b, {}, { 0.5f, 0.42f, 0.46f }, { 146, 104, 70, 255 }, { 110, 76, 52, 255 }, 6, 4 );
        m.add( -1, b );
    }
}

int companionTrickNow( const CritterS &c )
{
    return isTrick( c.m_caddie.m_act ) ? c.m_caddie.m_act - CA_TRICK : -1;
}

// ---- Where it may stand -----------------------------------------------------------------------------------------

namespace
{

Vector3 g_place{};
float   g_placeR = 0.3f;
bool    g_placeOn = false;

/** @return the shot's direction */
Vector3 fwdOf( float aim )
{
    return { std::sin( aim ), 0.0f, std::cos( aim ) };
}

/** @return the right of a direction (the hole's +x is the player's left) */
Vector3 rightOf( Vector3 f )
{
    return { -f.z, 0.0f, f.x };
}

/** @return a companion may set its feet here: inside the grid, no water, not out of bounds */
bool dryAt( const Terrain &t, float x, float z )
{
    const Vector2 lo = t.gridMin(), hi = t.gridMax();
    if ( x < lo.x + 2.0f || z < lo.y + 2.0f || x > hi.x - 2.0f || z > hi.y - 2.0f ) return false;
    for ( int k = 0; k < 5; ++k )
    {
        const float px = x + ( k == 1 ? 0.35f : k == 2 ? -0.35f : 0.0f ), pz = z + ( k == 3 ? 0.35f : k == 4 ? -0.35f : 0.0f );
        const SurfaceE s = t.surfaceAt( px, pz );
        if ( s == SurfaceE::WATER || s == SurfaceE::OB || t.waterLevelAt( px, pz ) != Terrain::NoWater ) return false;
    }
    return true;
}

/** @return the point is over the jetty's planks the companion may walk on (its height: deckLift()) */
bool onDeck( const CaddieStateS &s, float x, float z )
{
    if ( !s.m_deck ) return false;
    const float dx = s.m_deckB.x - s.m_deckA.x, dz = s.m_deckB.z - s.m_deckA.z, l = std::max( 0.1f, std::hypot( dx, dz ) );
    const float along = ( ( x - s.m_deckA.x ) * dx + ( z - s.m_deckA.z ) * dz ) / l, side = ( ( x - s.m_deckA.x ) * dz - ( z - s.m_deckA.z ) * dx ) / l;
    return along > -0.2f && along < l && std::fabs( side ) < 0.46f;
}

/** @brief Somebody fishes: the goal is the place beside the angler (round behind the back; onto and off a jetty over its start). */
Vector3 sitByGoal( const CaddieStateS &s, const CompanionFrameS &f, Vector3 from, Vector3 goal )
{
    if ( s.m_deck && onDeck( s, from.x, from.z ) != onDeck( s, goal.x, goal.z ) )
    {
        const Vector3 d = Vector3Normalize( { s.m_deckB.x - s.m_deckA.x, 0.0f, s.m_deckB.z - s.m_deckA.z } ), start = s.m_deckA - d * 0.35f;
        if ( std::hypot( start.x - from.x, start.z - from.z ) > 0.25f ) return start;
    }
    if ( !f.m_sitBy ) return goal;
    // the straight way would lead through the angler: first behind the back
    const Vector3 F = { std::sin( f.m_aim ), 0.0f, std::cos( f.m_aim ) }, a = f.m_golfer - F * 0.15f;
    const float   dx = goal.x - from.x, dz = goal.z - from.z, l2 = dx * dx + dz * dz;
    const float   u = l2 > 1e-4f ? clampf( ( ( a.x - from.x ) * dx + ( a.z - from.z ) * dz ) / l2, 0.0f, 1.0f ) : 0.0f;
    if ( l2 > 0.36f && std::hypot( from.x + dx * u - a.x, from.z + dz * u - a.z ) < 0.42f && ( from.x - a.x ) * F.x + ( from.z - a.z ) * F.z > -0.75f )
        return a - F * 1.0f + Vector3{ from.x - a.x, 0.0f, from.z - a.z } * 0.4f;
    return goal;
}

/** @return the shot is being played (the rules of the place hold) */
bool shotPhase( CompanionPhaseE p )
{
    return p == CompanionPhaseE::AIM || p == CompanionPhaseE::SWING;
}

/** @brief The golfer's swing: close round the feet, and out to the ball's side. */
bool inSwing( Vector3 pos, const CompanionFrameS &f, float margin = 0.0f )
{
    const Vector3 d = { pos.x - f.m_golfer.x, 0.0f, pos.z - f.m_golfer.z };
    const float   r = std::hypot( d.x, d.z );
    const Vector3 R = rightOf( fwdOf( f.m_aim ) ) * f.m_side;
    const float   reach = f.m_putt ? 1.2f : 1.9f;   // a putting stroke stays close
    return r < 0.75f + margin || ( r < reach + margin && d.x * R.x + d.z * R.z > -0.3f - margin );
}

/** @brief The line of play: from behind the ball (the takeaway) along the aim; a putt's ends short of the hole. */
bool onLine( Vector3 pos, const CompanionFrameS &f, float margin = 0.0f )
{
    const Vector3 F = fwdOf( f.m_aim ), R = rightOf( F );
    const Vector3 d = { pos.x - f.m_ball.x, 0.0f, pos.z - f.m_ball.z };
    const float   along = d.x * F.x + d.z * F.z, lat = std::fabs( d.x * R.x + d.z * R.z );
    if ( f.m_putt )
    {
        const float len = dist2( f.m_ball, f.m_pin );
        return along > -1.0f - margin && along < len - 0.25f && lat < 0.45f + margin;
    }
    return along > -2.0f - margin && along < 80.0f && lat < 1.0f + margin;
}

/** @return the heel spot beside the ball: on the far side from the golfer, a little behind; dry */
Vector3 heelSpot( const Terrain &t, Vector3 ball, float aim, float side )
{
    const Vector3 F = fwdOf( aim ), R = rightOf( F ) * side;
    const Vector3 cand[] = { ball + R * 1.55f - F * 0.4f, ball + R * 1.7f - F * 1.0f, ball + R * 1.7f - F * 2.4f, ball + R * 2.6f - F * 0.4f, ball + R * 1.4f - F * 3.2f,
                             ball - F * 3.0f, ball - F * 4.5f + R * 0.6f };
    for ( const Vector3 &c : cand )
        if ( dryAt( t, c.x, c.z ) ) return { c.x, 0.0f, c.z };
    return { ball.x - F.x * 3.0f, 0.0f, ball.z - F.z * 3.0f };
}

/** @return the spot behind the golfer's back where it is petted / comforts (out of the swing) */
Vector3 petSpot( const Terrain &t, const CompanionFrameS &f )
{
    const Vector3 F = fwdOf( f.m_aim ), R = rightOf( F ) * f.m_side;
    const Vector3 cand[] = { f.m_golfer - R * 1.0f - F * 0.9f, f.m_golfer - R * 1.2f + F * 0.4f, f.m_golfer - R * 1.6f };
    for ( const Vector3 &c : cand )
        if ( dryAt( t, c.x, c.z ) ) return { c.x, 0.0f, c.z };
    return heelSpot( t, f.m_ball, f.m_aim, f.m_side );
}

/** @return the flag's attending spot: beside the hole, on the heel's side of the putt's line, a step beyond */
Vector3 flagSpot( const Terrain &t, const CompanionFrameS &f, bool aside )
{
    Vector3     B = { f.m_pin.x - f.m_ball.x, 0.0f, f.m_pin.z - f.m_ball.z };
    const float l = std::max( std::hypot( B.x, B.z ), 0.01f );
    B = B * ( 1.0f / l );
    const Vector3 S = rightOf( B ) * f.m_side;
    for ( float sd : { 1.0f, -1.0f } )
    {
        const Vector3 c = aside ? f.m_pin + S * ( 1.75f * sd ) - B * 0.45f : f.m_pin + S * ( 0.42f * sd ) + B * 0.12f;
        if ( dryAt( t, c.x, c.z ) ) return { c.x, 0.0f, c.z };
    }
    return heelSpot( t, f.m_ball, f.m_aim, f.m_side );
}

/** @return the way from a to b keeps off the line, the swing and the water (the first steps may still be inside) */
bool wayClear( const Terrain &t, const CompanionFrameS &f, Vector3 a, Vector3 b )
{
    const float len = dist2( a, b );
    const int   n = std::max( 1, static_cast<int>( std::ceil( len / 0.25f ) ) );
    bool        leaving = onLine( a, f, 0.2f ) || inSwing( a, f, 0.2f );   // already inside: the way out is allowed, not back in
    for ( int i = 1; i <= n; ++i )
    {
        const Vector3 p = Vector3Lerp( a, b, static_cast<float>( i ) / static_cast<float>( n ) );
        const bool    bad = onLine( p, f, 0.2f ) || inSwing( p, f, 0.2f );
        if ( !dryAt( t, p.x, p.z ) ) return false;
        if ( leaving && bad && dist2( p, a ) < 0.8f ) continue;   // out within a few steps, never along the line
        leaving = false;
        if ( bad && dist2( p, a ) >= 0.3f ) return false;
    }
    return true;
}

/**
 * @brief While a shot is set up and swung the companion goes round the golfer and behind the ball, never across the
 *        line or through the swing: the goal, or a waypoint on the way to it.
 */
Vector3 routeVia( const Terrain &t, const CompanionFrameS &f, Vector3 from, Vector3 goal )
{
    if ( wayClear( t, f, from, goal ) ) return goal;
    const Vector3 F = fwdOf( f.m_aim ), R = rightOf( F ) * f.m_side;
    const Vector3 cand[] = { f.m_ball - F * 3.4f, f.m_ball + R * 2.0f - F * 2.9f, f.m_golfer - R * 1.6f - F * 2.0f, f.m_golfer - R * 1.9f + F * 0.6f,
                             f.m_ball + R * 2.3f + F * 0.6f, f.m_golfer - R * 2.3f - F * 0.4f, f.m_ball + R * 1.8f - F * 1.0f };
    float   best = 1e9f;
    Vector3 out = goal;
    for ( const Vector3 &w : cand )
    {
        if ( !dryAt( t, w.x, w.z ) || onLine( w, f, 0.2f ) || inSwing( w, f, 0.2f ) || dist2( w, from ) < 0.2f || !wayClear( t, f, from, w ) ) continue;
        const float cost = dist2( from, w ) + dist2( w, goal ) + ( wayClear( t, f, w, goal ) ? 0.0f : 20.0f );
        if ( cost < best ) best = cost, out = { w.x, 0.0f, w.z };
    }
    return out;
}

/** @return the putt is long enough to attend the flag */
bool wantsFlag( const CompanionFrameS &f )
{
    return f.m_putt && f.m_onGreen && dist2( f.m_ball, f.m_pin ) > 2.2f;
}

}   // namespace

bool companionPlaceOk( const Terrain &t, Vector3 pos, const CompanionFrameS &f, const char **what )
{
    const char *bad = nullptr;
    if ( !dryAt( t, pos.x, pos.z ) ) bad = "water";
    else if ( shotPhase( f.m_phase ) && onLine( pos, f ) ) bad = "line";
    else if ( shotPhase( f.m_phase ) && inSwing( pos, f ) ) bad = "swing";
    if ( what ) *what = bad;
    return bad == nullptr;
}

bool companionPlace( Vector3 &pos, float &radius )
{
    pos = g_place;
    radius = g_placeR;
    return g_placeOn;
}

void companionSetPlace( bool on, Vector3 pos, float radius )
{
    g_placeOn = on;
    g_place = pos;
    g_placeR = radius;
}

// ---- Motion -----------------------------------------------------------------------------------------------------

namespace
{

/** @brief How a companion gets about. */
struct GaitInfoS
{
    float m_walk;      ///< walking speed (m/s)
    float m_run;       ///< the quick gait's top speed (m/s)
    GaitE m_runGait;   ///< the quick gait (trot; the badger shuffles on)
    float m_far;       ///< from this distance on the long way: the hedgehog rolls, the duck flies (0: never)
};

const GaitInfoS &gaitOf( int k )
{
    static const GaitInfoS g[] = {
        { 0.9f, 3.2f, GaitE::TROT, 0.0f },    // dachshund
        { 0.7f, 2.0f, GaitE::WALK, 0.0f },    // badger: a brisk shuffle
        { 0.9f, 3.4f, GaitE::TROT, 0.0f },    // fox cub
        { 0.45f, 0.9f, GaitE::WALK, 4.0f },   // hedgehog: rolls for the long way
        { 0.55f, 0.95f, GaitE::WALK, 5.0f },  // duck: flies for the long way
        { 0.8f, 2.6f, GaitE::TROT, 0.0f },    // lamb
    };
    return g[std::clamp( k, 0, companionCount() - 1 )];
}

/** @return the head's height above the root (model units) */
float headHeight( int k )
{
    if ( !isQuad( k ) ) return DuckBodyY + DuckBody.y * 0.7f + 0.035f + 0.05f;
    const QuadP &q = quadOf( k );
    return q.bodyY() + q.m_body.y * q.m_neckY + q.m_head.y * 1.1f;
}

/**
 * @brief Steps towards a point on dry ground (greens and tees allowed); around a wet spot it steers a little.
 * @return arrived (or stuck)
 */
bool stepTowards( CritterS &c, const WorldS &w, Vector3 goal, float dt, float speed, float strideM, float turn, float &moved )
{
    moved = 0.0f;
    const float dx = goal.x - c.m_pos.x, dz = goal.z - c.m_pos.z, dist = std::hypot( dx, dz );
    if ( dist < 0.1f ) return true;
    const float want = yawOf( dx, dz );
    c.m_yaw = turnYaw( c.m_yaw, want, turn, dt );
    const float err = std::fabs( wrapAngle( want - c.m_yaw ) );
    if ( err > 1.0f )
    {
        // turning on the spot: the feet step round
        c.m_phase += turn * dt * 0.12f;
        return false;
    }
    const float step = std::min( speed * dt * ( 1.0f - 0.6f * err ), dist );
    for ( float dev : { 0.0f, 0.5f, -0.5f, 1.0f, -1.0f } )
    {
        const float a = c.m_yaw + dev;
        const float nx = c.m_pos.x + std::sin( a ) * step, nz = c.m_pos.z + std::cos( a ) * step;
        if ( !w.m_terrain || ( !dryAt( *w.m_terrain, nx, nz ) && !onDeck( c.m_caddie, nx, nz ) ) ) continue;
        c.m_pos.x = nx;
        c.m_pos.z = nz;
        if ( dev != 0.0f ) c.m_yaw = turnYaw( c.m_yaw, a, turn, dt );
        moved = step;
        c.m_phase += step / std::max( strideM, 0.01f );
        return false;
    }
    return true;   // stuck at the water's edge: it waits here
}

/** @brief A jump in place: the hop's phases for poseQuad's HOP gait (air 0..1, a crouch before and after). */
void jumpCycle( CritterS &c, float t, float period, float height )
{
    const float u = std::fmod( std::max( t, 0.0f ), period ) / period;
    constexpr float Pre = 0.2f, Air = 0.6f;
    if ( u < Pre )
    {
        c.m_airK = -1.0f;
        c.m_lift = 0.0f;
        c.m_crouch = std::sin( 0.5f * Pi * u / Pre );
    }
    else if ( u < Pre + Air )
    {
        const float k = ( u - Pre ) / Air;
        c.m_airK = k;
        c.m_lift = height * std::sin( Pi * k );
        c.m_crouch = std::max( 0.0f, 1.0f - k * 5.0f );
    }
    else
    {
        c.m_airK = -1.0f;
        c.m_lift = 0.0f;
        c.m_crouch = std::sin( Pi * ( u - Pre - Air ) / ( 1.0f - Pre - Air ) ) * 0.8f;
    }
}

/** @brief Starts an act (a stronger one is not cut short by a weaker one). */
void startAct( CaddieStateS &s, int act, bool force = false )
{
    if ( !force && s.m_act != CA_NONE && s.m_act < act && ( isTrick( s.m_act ) || s.m_actT < ActLen[s.m_act] ) ) return;
    s.m_act = act;
    s.m_actT = 0.0f;
    s.m_next = CA_NONE;
}

/** @return how long the present act takes (s) */
float actLen( const CritterS &c )
{
    const int a = c.m_caddie.m_act;
    return isTrick( a ) ? companionTrickLen( c.m_companion, a - CA_TRICK ) : ActLen[a];
}

/** @return room for a trick where the companion is: also where it rolls or prances to (its left, ahead) */
bool trickRoom( const CritterS &c, const Terrain &t, const CompanionFrameS &f, int heart )
{
    const float   r = companionTrickReach( c.m_companion, heart );
    const Vector3 F = fwdOf( c.m_yaw ), L = { F.z, 0.0f, -F.x };
    for ( const Vector2 k : { Vector2{ 0, 0 }, Vector2{ 1, 0 }, Vector2{ -1, 0 }, Vector2{ 0, 1 }, Vector2{ 0.7f, 0.7f } } )
        if ( ( k.x == 0.0f && k.y == 0.0f ) || r > 0.0f )
            if ( !companionPlaceOk( t, c.m_pos + L * ( k.x * r ) + F * ( k.y * r ), f ) ) return false;
    return true;
}

/** @brief Puffs a heart or a drop. */
void puff( CritterS &c, Vector3 at, Vector3 vel, float size, float life, int kind, float yaw = 0.0f )
{
    CaddieFxS *slot = nullptr;
    for ( CaddieFxS &x : c.m_caddie.m_fx )
        if ( x.m_age < 0.0f || x.m_age > x.m_life )
        {
            slot = &x;
            break;
        }
    if ( !slot ) return;
    slot->m_pos = at;
    slot->m_vel = vel;
    slot->m_age = 0.0f;
    slot->m_life = life;
    slot->m_size = size;
    slot->m_kind = kind;
    slot->m_yaw = yaw;
}

/** @brief Moves the hearts and the drops on. */
void moveFx( CritterS &c, float dt )
{
    for ( CaddieFxS &x : c.m_caddie.m_fx )
    {
        if ( x.m_age < 0.0f ) continue;
        x.m_age += dt;
        if ( x.m_age > x.m_life )
        {
            x.m_age = -1.0f;
            continue;
        }
        if ( x.m_kind == FX_DROP || x.m_kind == FX_CRUMB ) x.m_vel.y -= 7.0f * dt;
        else x.m_vel = { x.m_vel.x * ( 1.0f - 1.5f * dt ), x.m_vel.y, x.m_vel.z * ( 1.0f - 1.5f * dt ) };
        x.m_pos = x.m_pos + x.m_vel * dt;
    }
}

/**
 * @brief Places the companion at a spot without walking there (a new hole, far away): it trots in the last metres.
 * @param[in,out] c         the companion
 * @param[in]     w         the world
 * @param[in]     spot      where it is going to
 * @param[in]     aim       the shot's aim (it comes from beside, on the far side of the ball)
 * @param[in]     comeFrom  1: a few metres off; more (another player's companion): it runs in from further away, as far as
 *                          there is dry ground for it
 */
void arrive( CritterS &c, const WorldS &w, Vector3 spot, float aim, float side, float comeFrom = 1.0f )
{
    const Vector3 F = fwdOf( aim ), R = rightOf( F ) * side;
    // From beside, not from behind: there the camera stands, and it would trot through the display at the picture's foot.
    Vector3       from = spot + R * 2.9f + F * 0.7f;
    for ( float k = comeFrom; k > 1.0f && w.m_terrain; k -= 0.4f )
    {
        const Vector3 far = spot + R * ( 2.9f * k ) + F * ( 0.7f * k );
        if ( dryAt( *w.m_terrain, far.x, far.z ) )
        {
            from = far;
            break;
        }
    }
    if ( !w.m_terrain || !dryAt( *w.m_terrain, from.x, from.z ) ) from = spot;
    c.m_pos = { from.x, w.ground( from.x, from.z ), from.z };
    c.m_yaw = yawOf( spot.x - from.x, spot.z - from.z );
    c.m_prevYaw = c.m_yaw;
    c.m_prevY = c.m_pos.y;
    c.m_caddie.m_roll = 0.0f;
    c.m_lift = 0.0f;
}

/** @brief The goal of the frame. */
struct GoalS
{
    Vector3 m_pos{};          ///< where to stand
    float   m_face = 0.0f;    ///< facing there
    bool    m_sit = true;     ///< sits once there
    bool    m_hurry = false;  ///< quick
    bool    m_stay = false;   ///< no moving (an act in place)
};

}   // namespace

// ---- The companion's frame ----------------------------------------------------------------------------------------

void companionStart( CritterS &c, int companion, const WorldS &w, const CompanionFrameS &f, float comeFrom )
{
    c.m_companion = std::clamp( companion, 0, companionCount() - 1 );
    c.m_scale = companionScale( c.m_companion );
    const int demo = c.m_caddie.m_demo;
    if ( demo < 0 ) c.m_rng.reseed( 7919u * f.m_salt + 131u * static_cast<unsigned>( c.m_companion ) + 5u );   // every tee stands at the origin: not the same tricks at each hole
    c.m_caddie = CaddieStateS{};
    c.m_caddie.m_demo = demo;
    c.m_caddie.m_phase = CompanionPhaseE::NONE;   // the first frame sees the round's phase begin (a shot set up: to heel)
    c.m_caddie.m_sniffT = c.m_rng.range( 3.0f, 6.0f );
    c.m_sit = 0.0f;
    c.m_gait = 0.0f;
    c.m_crouch = 0.0f;
    c.m_airK = -1.0f;
    c.m_lift = 0.0f;
    c.m_state = 0;
    if ( w.m_terrain && f.m_on && c.m_caddie.m_demo < 0 )
    {
        const Vector3 spot = heelSpot( *w.m_terrain, f.m_ball, f.m_aim, f.m_side );
        c.m_caddie.m_spot = spot;
        arrive( c, w, spot, f.m_aim, f.m_side, comeFrom );
    }
}

void companionEvent( CritterS &c, const DecorEventS &e, WorldS &w, const CompanionFrameS &f )
{
    CaddieStateS &s = c.m_caddie;
    if ( s.m_demo >= 0 || !w.m_terrain ) return;
    const Terrain &t = *w.m_terrain;
    switch ( e.m_kind )
    {
    case DecorEventE::HOLE_START:
    {
        const Vector2 a = t.centreAt( 30.0f );
        const float   aim = yawOf( a.x - e.m_pos.x, a.y - e.m_pos.z );
        s.m_job = CJ_HEEL;
        s.m_spot = heelSpot( t, e.m_pos, aim, f.m_side );
        s.m_act = CA_NONE;
        arrive( c, w, s.m_spot, aim, f.m_side );
        break;
    }
    case DecorEventE::SHOT_STRUCK:
        if ( s.m_job == CJ_FLAG && dist2( c.m_pos, s.m_spot ) > 0.8f )
        {
            // not at the flag (petted just before): it stays where it is while the putt rolls
            s.m_job = CJ_HEEL;
            s.m_spot = { c.m_pos.x, 0.0f, c.m_pos.z };
        }
        else if ( s.m_job == CJ_FLAG )
        {
            // the caddie lets go of the flag as the putt starts: the longer the putt, the later
            const float d = dist2( e.m_pos, f.m_pin );
            s.m_aside = clampf( 0.15f + ( d - 3.0f ) * 0.05f, 0.1f, 0.7f );
        }
        if ( s.m_act == CA_SNIFF || s.m_act == CA_PET || s.m_act == CA_BARK || isTrick( s.m_act ) ) s.m_act = CA_NONE;
        s.m_next = CA_NONE;
        break;
    case DecorEventE::BALL_REST:
    {
        s.m_ballRest = e.m_pos;
        const SurfaceE lie = t.surfaceAt( e.m_pos.x, e.m_pos.z );
        const Vector3  pin = t.pin();
        const float    toPin = yawOf( pin.x - e.m_pos.x, pin.z - e.m_pos.z );
        if ( lie == SurfaceE::OB )
        {
            startAct( s, CA_COMFORT, true );
            break;
        }
        if ( s.m_job == CJ_ASIDE || lie == SurfaceE::FOREST || lie == SurfaceE::WATER ) break;
        if ( lie == SurfaceE::SEMIROUGH || lie == SurfaceE::ROUGH )
        {
            // trots to the ball and sits beside it, on the side away from where the golfer will stand
            const Vector3 R = rightOf( fwdOf( toPin ) ) * f.m_side;
            const Vector3 p = e.m_pos + R * 0.55f;
            if ( dryAt( t, p.x, p.z ) )
            {
                s.m_job = CJ_FETCH;
                s.m_spot = { p.x, 0.0f, p.z };
                s.m_jobT = 0.0f;
                break;
            }
        }
        // anywhere else it goes to where it will sit at heel for the next shot
        s.m_job = CJ_BALL;
        s.m_spot = heelSpot( t, e.m_pos, toPin, f.m_side );
        s.m_jobT = 0.0f;
        break;
    }
    case DecorEventE::SPLASH: startAct( s, CA_COMFORT, true ); break;
    case DecorEventE::HOLED:
        if ( e.m_strokes < e.m_par && f.m_hearts >= FriendHearts ) startAct( s, CA_TRICK_LAST, true ), s.m_lastTrick = FriendHearts - 1;   // the fifth heart's dance
        else if ( e.m_strokes < e.m_par ) startAct( s, CA_HAPPY, true );
        else if ( e.m_strokes > e.m_par ) startAct( s, CA_COMFORT, true );
        else
        {
            startAct( s, CA_HAPPY, true );
            s.m_actT = ActLen[CA_HAPPY] - 1.2f;   // a par: a short one
        }
        if ( f.m_hearts >= 4 && !isTrick( s.m_act ) && e.m_strokes <= e.m_par && c.m_rng.uniform() < 0.4f ) s.m_next = CA_TRICK + 3;   // then it brings a flower
        break;
    default: break;
    }
}

namespace
{

/** @brief The quadruped's acts over poseQuad(): wiggle, comfort, shake, sniff, bark, the flag. */
void poseQuadActs( CritterS &c, const QuadP &P, int k, const CompanionFrameS &f, int act, float at, bool holding, float dt )
{
    NodeS      *n = c.m_pose;
    const bool  hedgehog = k == static_cast<int>( CompanionE::HEDGEHOG );
    float       tailUp = 0.45f - 0.2f * c.m_gait, wag = c.m_gait > 0.3f ? 0.3f : 0.5f, rate = 11.0f, droop = 0.0f, alert = 0.0f;
    if ( k == static_cast<int>( CompanionE::LAMB ) ) tailUp = 0.2f, wag = 0.6f, rate = 14.0f;
    if ( k == static_cast<int>( CompanionE::BADGER ) ) tailUp = 0.1f, wag = 0.3f;
    if ( k == static_cast<int>( CompanionE::FOX_CUB ) ) tailUp = 0.25f - 0.15f * c.m_gait, wag = 0.4f;
    const float happyEyes = 0.32f;
    switch ( act )
    {
    case CA_PET:
    {
        // the wiggle: the hips sway, the tail goes wild, the head tips up to the golfer, eyes happy
        const float e = smooth01( std::min( at / 0.3f, ( ActLen[CA_PET] - at ) / 0.4f ) );
        c.m_caddie.m_wiggle += dt * 11.0f;
        n[Q_BODY].m_rot.y += 0.2f * e * std::sin( c.m_caddie.m_wiggle );
        n[Q_BODY].m_rot.z += 0.06f * e * std::sin( c.m_caddie.m_wiggle + 1.2f );
        n[Q_HEAD].m_rot.x -= 0.1f * e;
        n[Q_HEAD].m_rot.z += 0.22f * e * std::sin( at * 2.6f );
        wag = 0.5f + 0.6f * e, rate = 24.0f, tailUp += 0.3f * e;
        n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = lerpf( n[Q_EYEL].m_scale.y, happyEyes, e );
        break;
    }
    case CA_COMFORT:
    {
        // leans on the golfer's leg, rubs its head, a slow tail
        const float e = smooth01( std::min( at / 0.4f, ( ActLen[CA_COMFORT] - at ) / 0.5f ) );
        n[Q_BODY].m_rot.z += 0.12f * e;
        n[Q_HEAD].m_rot.x += 0.25f * e;
        n[Q_HEAD].m_rot.y += 0.35f * e * std::sin( at * 2.4f );
        n[Q_HEAD].m_rot.z += 0.2f * e;
        wag = 0.35f, rate = 4.0f, tailUp -= 0.25f * e, droop = 0.4f * e;
        n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = lerpf( n[Q_EYEL].m_scale.y, 0.55f, e );
        break;
    }
    case CA_SHAKE:
    {
        // a brace, then the shake from the head to the tail, fading
        const float u = std::max( 0.0f, at - 0.15f ), e = at < 0.15f ? 0.0f : std::max( 0.0f, 1.0f - u / ( ActLen[CA_SHAKE] - 0.15f ) );
        const float sh = std::sin( u * 30.0f );
        n[Q_BODY].m_rot.z += 0.42f * e * sh;
        n[Q_BODY].m_rot.y += 0.1f * e * std::sin( u * 30.0f + 0.8f );
        n[Q_HEAD].m_rot.z -= 0.65f * e * std::sin( u * 30.0f - 0.7f );
        n[Q_HEAD].m_rot.y += 0.3f * e * std::sin( u * 30.0f - 0.4f );
        c.m_swing = 0.6f * e * std::sin( u * 30.0f - 1.4f );
        c.m_spring = 0.3f * e * std::cos( u * 30.0f );
        n[Q_BODY].m_pos.y -= at < 0.15f ? 0.1f * P.legLen() * at / 0.15f : 0.1f * P.legLen() * e;
        n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = 0.35f;
        wag = 0.0f;
        break;
    }
    case CA_SNIFF:
    {
        // the nose up into the wind (pointing downwind), twitching
        const float e = smooth01( std::min( at / 0.4f, ( ActLen[CA_SNIFF] - at ) / 0.4f ) );
        n[Q_HEAD].m_scale.z *= 1.0f + 0.05f * e * std::sin( at * 34.0f );
        n[Q_HEAD].m_rot.x -= 0.1f * e * ( 1.0f + std::sin( at * 9.0f ) );
        alert = e;
        break;
    }
    case CA_BARK:
    {
        const float b = std::sin( Pi * clampf( at / 0.35f, 0.0f, 1.0f ) );
        n[Q_HEAD].m_rot.x -= 0.35f * b;
        n[Q_BODY].m_scale.y *= 1.0f - 0.05f * b;
        alert = 1.0f, wag = 0.7f, rate = 16.0f;
        break;
    }
    case CA_HAPPY:
        wag = 0.8f, rate = 20.0f, tailUp += 0.3f;
        if ( k == static_cast<int>( CompanionE::FOX_CUB ) && at < 0.7f )
        {
            // the play bow: front down, the bottom and the tail up
            const float e = std::sin( Pi * at / 0.7f );
            n[Q_BODY].m_rot.x += 0.45f * e;
            n[Q_BODY].m_pos.y -= 0.25f * P.legLen() * e;
            n[Q_FL].m_rot.x -= 1.0f * e, n[Q_FR].m_rot.x -= 1.0f * e;
            n[Q_HEAD].m_rot.x -= 0.4f * e;
        }
        if ( k == static_cast<int>( CompanionE::BADGER ) )
        {
            // the badger's war dance: bouncing sideways with a wobble
            n[Q_BODY].m_rot.z += 0.28f * std::sin( at * 9.0f );
            n[Q_HEAD].m_rot.z -= 0.2f * std::sin( at * 9.0f );
        }
        n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = std::min( n[Q_EYEL].m_scale.y, 0.55f );
        break;
    default: break;
    }
    if ( holding )
    {
        // holding the flag: the fore paw nearer the pole lifts and rests on it, the head turned to it
        const float side = wrapAngle( yawOf( f.m_pin.x - c.m_pos.x, f.m_pin.z - c.m_pos.z ) - c.m_yaw );
        const int   leg = side > 0.0f ? Q_FL : Q_FR;
        if ( !hedgehog )
        {
            n[leg].m_rot.x -= 1.1f * c.m_sit;
            n[leg].m_rot.z += ( leg == Q_FL ? -0.25f : 0.25f ) * c.m_sit;
            n[leg + 4].m_rot.x += 0.6f * c.m_sit;
        }
        alert = std::max( alert, 0.6f );
    }
    if ( hedgehog ) n[Q_HEAD].m_scale.z *= 1.0f + 0.03f * std::sin( c.m_age * 25.0f );   // the nose twitches
    if ( hedgehog && f.m_winter )
    {
        // winter: sleepy, the lids half shut and the head nodding a little
        n[Q_EYEL].m_scale.y = n[Q_EYER].m_scale.y = std::min( n[Q_EYEL].m_scale.y, 0.55f );
        n[Q_HEAD].m_rot.x += 0.07f * std::sin( c.m_age * 1.7f ) + 0.05f;
    }
    quadTail( c, P, tailUp, wag, rate );
    quadEars( c, P, droop, alert );
}

/** @brief The hedgehog curled as a ball (amount 0..1) and rolled by an angle. */
void poseRolled( CritterS &c, const QuadP &P, float amount, float angle )
{
    NodeS      *n = c.m_pose;
    const float k = smooth01( amount );
    const float hide = 1.0f - 0.95f * smooth01( k * 1.4f - 0.4f );
    for ( int i : { Q_HEAD, Q_FL, Q_FR, Q_BL, Q_BR } ) n[i].m_scale = Vector3Scale( n[i].m_scale, hide );
    if ( k > 0.85f ) n[Q_HEAD].m_on = n[Q_FL].m_on = n[Q_FR].m_on = n[Q_BL].m_on = n[Q_BR].m_on = false;
    n[Q_BODY].m_scale = { n[Q_BODY].m_scale.x * ( 1.0f + 0.1f * k ), n[Q_BODY].m_scale.y * ( 1.0f + 0.2f * k ), 1.0f - 0.12f * k };
    const float r = P.m_body.y * 1.25f + 0.02f;
    n[Q_BODY].m_pos.y = lerpf( n[Q_BODY].m_pos.y, r, k );
    n[Q_BODY].m_rot.x = lerpf( n[Q_BODY].m_rot.x, angle, k );
}

/** @brief The duck's pose: waddle, sit, flight and the acts. */
void poseDuck( CritterS &c, const CompanionFrameS &f, int act, float at, float flight, float dt )
{
    NodeS      *n = c.m_pose;
    const float g = c.m_gait, ph = c.m_phase;
    const float amp = std::asin( clampf( 0.3f * DuckStride / DuckLeg, 0.0f, 0.75f ) );
    float       lift[2] = {};
    for ( int s = 0; s < 2; ++s )
    {
        const float th = legCycle( ph + 0.5f * s, amp, lift[s] );
        n[D_LEGL + s].m_rot.x = th * g - 0.2f * lift[s] * g;
        n[D_LEGL + s].m_scale.y = 1.0f - 0.22f * lift[s] * g;   // the swinging foot drawn up off the ground
    }
    // the waddle: the body rolls over the foot on the ground, the head nods with each step
    const float wob = std::sin( 2.0f * Pi * ph );
    n[D_BODY].m_rot.z = 0.17f * wob * g;
    n[D_BODY].m_rot.y = 0.07f * wob * g;
    n[D_BODY].m_pos.y += 0.006f * std::fabs( std::cos( 2.0f * Pi * ph ) ) * g;
    n[D_BODY].m_rot.x = -0.12f + 0.03f * std::sin( c.m_age * 1.2f );
    n[D_NECK].m_rot.x = 0.12f * std::sin( 4.0f * Pi * ph ) * g;
    n[D_HEAD].m_rot = { c.m_headPitch + 0.1f, c.m_headYaw, 0.0f };
    const float br = std::sin( c.m_breath * 3.0f );
    n[D_BODY].m_scale = { 1.0f + 0.015f * br, 1.0f + 0.02f * br, 1.0f };
    // sitting: the body settles on the grass, the legs tucked away
    const float sit = c.m_sit;
    n[D_BODY].m_pos.y = lerpf( n[D_BODY].m_pos.y, DuckBody.y * 0.78f, sit );
    if ( sit > 0.6f ) n[D_LEGL].m_on = n[D_LEGR].m_on = false;
    float flap = 0.0f, tail = 0.35f * std::sin( c.m_age * 5.0f ) * ( g < 0.2f ? 1.0f : 0.3f );
    if ( flight > 0.0f )
    {
        flap = flight;
        n[D_LEGL].m_rot.x = n[D_LEGR].m_rot.x = 0.9f * flight;
        n[D_BODY].m_rot.z *= 1.0f - flight;
        n[D_BODY].m_rot.x -= 0.15f * flight;
    }
    switch ( act )
    {
    case CA_HAPPY:
        flap = std::max( flap, 0.8f );
        tail = 0.5f * std::sin( c.m_age * 18.0f );
        n[D_HEAD].m_rot.x -= 0.25f;
        break;
    case CA_PET:
    {
        const float e = smooth01( std::min( at / 0.3f, ( ActLen[CA_PET] - at ) / 0.4f ) );
        tail = 0.6f * std::sin( c.m_age * 26.0f ) * e;
        n[D_HEAD].m_rot.x -= 0.1f * e;
        n[D_HEAD].m_rot.z += 0.25f * e * std::sin( at * 2.6f );
        n[D_BODY].m_rot.y += 0.12f * e * std::sin( at * 11.0f );
        flap = std::max( flap, 0.18f * e );
        n[D_EYEL].m_scale.y = n[D_EYER].m_scale.y = lerpf( 1.0f, 0.32f, e );
        break;
    }
    case CA_COMFORT:
    {
        const float e = smooth01( std::min( at / 0.4f, ( ActLen[CA_COMFORT] - at ) / 0.5f ) );
        n[D_NECK].m_rot.x += 0.35f * e;
        n[D_HEAD].m_rot.y += 0.35f * e * std::sin( at * 2.4f );
        n[D_HEAD].m_rot.z += 0.2f * e;
        n[D_EYEL].m_scale.y = n[D_EYER].m_scale.y = lerpf( 1.0f, 0.55f, e );
        break;
    }
    case CA_SHAKE:
    {
        const float e = std::max( 0.0f, 1.0f - at / ActLen[CA_SHAKE] );
        n[D_BODY].m_rot.z += 0.3f * e * std::sin( at * 32.0f );
        n[D_NECK].m_rot.z = -0.4f * e * std::sin( at * 32.0f - 0.6f );
        tail = 0.7f * e * std::sin( at * 36.0f );
        flap = std::max( flap, 0.35f * e );
        n[D_EYEL].m_scale.y = n[D_EYER].m_scale.y = 0.35f;
        break;
    }
    case CA_SNIFF:
    {
        const float e = smooth01( std::min( at / 0.4f, ( ActLen[CA_SNIFF] - at ) / 0.4f ) );
        n[D_NECK].m_rot.x -= 0.35f * e;
        n[D_HEAD].m_rot.x -= 0.15f * e;
        break;
    }
    case CA_BARK:
    {
        const float b = std::sin( Pi * clampf( at / 0.35f, 0.0f, 1.0f ) );
        n[D_NECK].m_rot.x += 0.3f * b;
        n[D_HEAD].m_rot.x -= 0.4f * b;
        break;
    }
    default: break;
    }
    const float fl = std::sin( c.m_age * 26.0f );
    n[D_WINGL].m_rot.z = flap * ( 0.9f + 0.7f * fl );
    n[D_WINGR].m_rot.z = -flap * ( 0.9f + 0.7f * fl );
    n[D_WINGL].m_rot.y = -flap * 0.5f;
    n[D_WINGR].m_rot.y = flap * 0.5f;
    n[D_TAIL].m_rot.y += tail;
    const float bl = c.m_blink < 0.0f ? 0.12f : 1.0f;
    n[D_EYEL].m_scale.y = std::min( n[D_EYEL].m_scale.y, bl );
    n[D_EYER].m_scale.y = std::min( n[D_EYER].m_scale.y, bl );
    (void)f;
    (void)dt;
}

/** @brief The close-up's frame: the companion's golfer and pin placed round it for the act. */
void demoFrame( CritterS &c, CompanionFrameS &f )
{
    const int     d = c.m_caddie.m_demo;
    const Vector3 F = fwdOf( c.m_caddie.m_demoYaw ), R = rightOf( F );
    f.m_phase = CompanionPhaseE::AIM;
    if ( d == CD_COMFORT || d == CD_PET )
    {
        // the golfer stands ahead so that the companion's spot behind its back is where the companion is
        f.m_aim = c.m_caddie.m_demoYaw;
        f.m_golfer = c.m_home + R * 1.0f + F * 0.9f;
        f.m_ball = f.m_golfer + R * 0.8f;
    }
    if ( d == CD_FLAG )
    {
        f.m_putt = f.m_onGreen = true;
        f.m_pin = c.m_home + R * 0.58f;
        f.m_ball = f.m_pin - F * 6.0f;
    }
}

}   // namespace

CompanionFrameS companionDemo( CritterS &c, const std::string &act )
{
    int d = CD_WALK;
    for ( int i = 0; i < CD_COUNT; ++i )
        if ( act == DemoNames[i] ) d = i;
    c.m_caddie.m_demo = d;
    c.m_caddie.m_demoYaw = c.m_yaw;
    c.m_caddie.m_demoT = 0.4f;
    CompanionFrameS f;
    f.m_on = true;
    f.m_companion = c.m_companion;
    f.m_ball = c.m_home;
    f.m_golfer = c.m_home + Vector3{ 30.0f, 0.0f, 0.0f };
    f.m_pin = c.m_home + Vector3{ 0.0f, 0.0f, 60.0f };
    f.m_wind = { 3.0f, 0.0f, 1.0f };
    return f;
}

void companionUpdate( CritterS &c, float dt, WorldS &w, const CompanionFrameS &fin )
{
    CaddieStateS   &s = c.m_caddie;
    const int       k = c.m_companion;
    GaitInfoS       gi = gaitOf( k );
    CompanionFrameS f = fin;
    if ( f.m_winter && k == static_cast<int>( CompanionE::HEDGEHOG ) ) gi.m_walk *= 0.8f, gi.m_run *= 0.8f;   // sleepy in the cold
    if ( s.m_demo >= 0 ) demoFrame( c, f );
    const bool wasTrick = isTrick( s.m_act );
    if ( wasTrick ) s.m_was.assign( c.m_pose, c.m_pose + MaxNodes );
    poseRest( c, dt );
    if ( !w.m_terrain ) return;
    const Terrain &t = *w.m_terrain;
    s.m_jobT += dt;
    s.m_actT += dt;
    const int before = s.m_act;
    if ( s.m_act != CA_NONE && s.m_actT > actLen( c ) )
    {
        s.m_act = CA_NONE;
        const int next = s.m_next;
        if ( next != CA_NONE && f.m_phase != CompanionPhaseE::SWING && f.m_phase != CompanionPhaseE::FLIGHT && trickRoom( c, t, f, next - CA_TRICK ) ) startAct( s, next, true );
        s.m_next = CA_NONE;
    }
    // fishing on the walk: a jetty's planks (kept until it is off them), joy and a little call
    if ( f.m_deck ) s.m_deck = true, s.m_deckA = f.m_deckA, s.m_deckB = f.m_deckB;
    else if ( s.m_deck && !onDeck( s, c.m_pos.x, c.m_pos.z ) ) s.m_deck = false;
    if ( f.m_sitBy && f.m_sitCue == 1 ) startAct( s, CA_HAPPY, true );
    if ( f.m_sitBy && f.m_sitCue == 2 && s.m_act != CA_PET ) startAct( s, CA_BARK, true );

    // ---- the round's phase: a new shot set up
    if ( f.m_phase != s.m_phase )
    {
        if ( f.m_phase == CompanionPhaseE::AIM && s.m_phase != CompanionPhaseE::SWING )
        {
            ++s.m_shot;
            s.m_barked = false;
            s.m_hintT = 0.0f;
            s.m_aside = -1.0f;
            s.m_job = wantsFlag( f ) ? CJ_FLAG : CJ_HEEL;
            s.m_spot = s.m_job == CJ_FLAG ? flagSpot( t, f, false ) : heelSpot( t, f.m_ball, f.m_aim, f.m_side );
            if ( dist2( c.m_pos, s.m_spot ) > 14.0f || !dryAt( t, c.m_pos.x, c.m_pos.z ) ) arrive( c, w, s.m_spot, f.m_aim, f.m_side );
            if ( s.m_act == CA_COMFORT || s.m_act == CA_HAPPY || isTrick( s.m_act ) ) s.m_act = CA_NONE;
            s.m_next = CA_NONE;
            s.m_trickT = std::max( s.m_trickT, 5.0f );   // first let the player look at the shot
        }
        if ( f.m_phase == CompanionPhaseE::SWING || f.m_phase == CompanionPhaseE::FLIGHT )
        {
            if ( s.m_act == CA_PET || s.m_act == CA_SNIFF || s.m_act == CA_BARK || isTrick( s.m_act ) ) s.m_act = CA_NONE;
            s.m_next = CA_NONE;
        }
        s.m_phase = f.m_phase;
    }

    // ---- the jobs: where it wants to be
    if ( shotPhase( f.m_phase ) && s.m_demo < 0 )
    {
        if ( s.m_job == CJ_FETCH || s.m_job == CJ_BALL ) s.m_job = CJ_HEEL;
        if ( s.m_job == CJ_HEEL || s.m_job == CJ_FLAG )
        {
            s.m_job = wantsFlag( f ) ? CJ_FLAG : CJ_HEEL;
            s.m_spot = s.m_job == CJ_FLAG ? flagSpot( t, f, false ) : heelSpot( t, f.m_ball, f.m_aim, f.m_side );
        }
    }
    if ( s.m_job == CJ_FLAG && s.m_aside >= 0.0f )
    {
        s.m_aside -= dt;
        // let go in time: at the latest when the rolling ball comes near the hole
        if ( s.m_aside <= 0.0f || dist2( f.m_ball, f.m_pin ) < 3.2f )
        {
            s.m_job = CJ_ASIDE;
            s.m_spot = flagSpot( t, f, true );
            s.m_aside = -1.0f;
        }
    }

    // ---- what it shows: petting, rain, a sniff, the hint
    const bool between = f.m_phase == CompanionPhaseE::AIM || f.m_phase == CompanionPhaseE::RESULT || f.m_phase == CompanionPhaseE::HOLE_DONE ||
                         f.m_phase == CompanionPhaseE::INTRO || f.m_phase == CompanionPhaseE::NONE;
    const bool calm = !f.m_sitBy && !s.m_deck;   // no tricks beside an angler nor on a jetty's narrow planks
    if ( !calm && isTrick( s.m_act ) ) s.m_act = CA_NONE;
    if ( f.m_pet && between && !f.m_computer )
    {
        startAct( s, CA_PET, true );
        const int trick = calm ? friendPick( f.m_hearts, s.m_lastTrick, c.m_rng.uniform(), false ) : -1;   // petted: it thanks with a trick
        if ( trick >= 0 ) s.m_next = CA_TRICK + trick, s.m_lastTrick = trick;
        if ( xmasActive() ) stickerMoment( "xmas_cap" );   // the sticker page "Weihnachten"
        if ( feastActive( FeastE::LANTERN ) ) stickerMoment( "feast_walk" );   // the page "Feste"
    }
    s.m_rain = std::max( s.m_rain - dt * 0.01f, f.m_rain );
    const bool still = c.m_gait < 0.15f && s.m_roll < 0.05f;
    const bool clearHere = !shotPhase( f.m_phase ) || companionPlaceOk( t, c.m_pos, f );
    if ( f.m_rain < 0.05f && s.m_rain > 0.3f && still && clearHere && s.m_act == CA_NONE && f.m_phase != CompanionPhaseE::SWING )
    {
        startAct( s, CA_SHAKE );
        s.m_rain = 0.0f;
    }
    if ( f.m_phase == CompanionPhaseE::AIM && !f.m_computer )
    {
        s.m_hintT = f.m_hint ? s.m_hintT + dt : 0.0f;
        if ( s.m_hintT > 1.0f && !s.m_barked )
        {
            s.m_barked = true;
            startAct( s, CA_BARK, s.m_act == CA_SNIFF );
            float        strength = 0.5f;
            const SoundE v = companionVoice( k, CompanionCallE::TIP, &strength );
            if ( w.m_audio ) w.m_audio->play( v, strength );   // close to the player: not faded with the camera's distance
        }
    }
    if ( f.m_phase == CompanionPhaseE::AIM && still && s.m_act == CA_NONE && ( s.m_job == CJ_HEEL ) )
    {
        s.m_sniffT -= dt;
        if ( s.m_sniffT <= 0.0f )
        {
            s.m_sniffT = c.m_rng.range( 7.0f, 12.0f );
            if ( std::hypot( f.m_wind.x, f.m_wind.z ) > 0.8f ) startAct( s, CA_SNIFF );
        }
    }

    if ( f.m_phase == CompanionPhaseE::AIM && still && s.m_act == CA_NONE && s.m_job == CJ_HEEL && f.m_hearts > 0 && !f.m_putt && !f.m_computer && s.m_demo < 0 && calm )
    {
        // A long quiet look at the shot: one trick by itself, at its place beside the ball (what it brings, it brings when petted).
        s.m_trickT -= dt;
        if ( s.m_trickT <= 0.0f && s.m_trickShot != s.m_shot )
        {
            const int trick = friendPick( std::min( f.m_hearts, 3 ), s.m_lastTrick, c.m_rng.uniform(), false );
            s.m_trickT = c.m_rng.range( 16.0f, 26.0f );
            if ( trick >= 0 && trickRoom( c, t, f, trick ) ) startAct( s, CA_TRICK + trick ), s.m_lastTrick = trick, s.m_trickShot = s.m_shot;
        }
    }

    // ---- the close-up's act, over and over
    float demoSpeed = -1.0f;
    if ( s.m_demo >= 0 )
    {
        const int d = s.m_demo;
        s.m_job = CJ_HEEL;
        s.m_spot = c.m_home;
        if ( d == CD_WALK || d == CD_TROT )
        {
            const Vector3 F = fwdOf( c.m_yaw );
            s.m_spot = c.m_pos + F * 6.0f;
            demoSpeed = d == CD_WALK ? gi.m_walk : gi.m_run;
        }
        // the act again and again, with a short pause between
        const int acts[CD_COUNT] = { CA_NONE, CA_NONE, CA_NONE, CA_HAPPY, CA_PET, CA_COMFORT, CA_SHAKE, CA_SNIFF, CA_NONE, CA_BARK,
                                      CA_TRICK, CA_TRICK + 1, CA_TRICK + 2, CA_TRICK + 3, CA_TRICK + 4 };
        if ( acts[d] != CA_NONE && s.m_act == CA_NONE )
        {
            s.m_demoT += dt;
            if ( s.m_demoT > 0.5f ) startAct( s, acts[d], true ), s.m_demoT = 0.0f;
        }
        if ( d == CD_FLAG ) s.m_job = CJ_FLAG;
        if ( d == CD_FLAG || d == CD_SIT ) s.m_spot = c.m_home;
    }

    // ---- the goal of this frame
    GoalS g;
    g.m_pos = s.m_spot;
    g.m_face = yawOf( f.m_pin.x - s.m_spot.x, f.m_pin.z - s.m_spot.z );
    switch ( s.m_job )
    {
    case CJ_HEEL:
        // facing out along the shot, turned a little towards the ball
        g.m_face = f.m_aim - 0.5f;
        g.m_hurry = shotPhase( f.m_phase );
        break;
    case CJ_FLAG: g.m_face = yawOf( f.m_pin.x - s.m_spot.x, f.m_pin.z - s.m_spot.z ); break;
    case CJ_ASIDE:
        g.m_hurry = true;
        g.m_face = yawOf( f.m_pin.x - s.m_spot.x, f.m_pin.z - s.m_spot.z );
        g.m_sit = false;
        break;
    case CJ_FETCH:
        g.m_hurry = true;
        g.m_face = yawOf( s.m_ballRest.x - s.m_spot.x, s.m_ballRest.z - s.m_spot.z );
        break;
    case CJ_BALL: g.m_face = yawOf( f.m_pin.x - s.m_spot.x, f.m_pin.z - s.m_spot.z ); break;
    default: break;
    }
    const int  trick = isTrick( s.m_act ) ? s.m_act - CA_TRICK : -1;
    const bool brings = trick >= 0 && companionTrickBrings( k, trick );
    if ( s.m_act == CA_PET || s.m_act == CA_COMFORT || brings )
    {
        // comes to the golfer: behind the golfer's back, facing the golfer
        g.m_pos = s.m_demo >= 0 ? c.m_home : petSpot( t, f );
        g.m_face = yawOf( f.m_golfer.x - g.m_pos.x, f.m_golfer.z - g.m_pos.z );
        g.m_hurry = true;
        g.m_sit = s.m_act == CA_COMFORT;
        if ( dist2( c.m_pos, g.m_pos ) > 0.3f && s.m_actT > 0.0f ) s.m_actT = std::min( s.m_actT, 0.25f );   // the act waits until it is there
    }
    if ( trick >= 0 )
    {
        // a trick in its place, facing as it does (what rolls or prances comes back to where it began)
        if ( !brings ) g.m_pos = { c.m_pos.x, 0.0f, c.m_pos.z }, g.m_face = c.m_yaw, g.m_stay = true;
        g.m_sit = companionTrickSits( k, trick );
    }
    if ( f.m_sitBy )
    {
        // beside the angler, looking where the float is; petted there too
        const bool petted = s.m_act == CA_PET || s.m_act == CA_COMFORT;
        g.m_pos = f.m_sitAt;
        g.m_face = petted ? yawOf( f.m_golfer.x - g.m_pos.x, f.m_golfer.z - g.m_pos.z ) : f.m_aim;   // out over the water; the head turns to what comes
        g.m_hurry = false;
        g.m_sit = !petted;
    }
    if ( s.m_demo >= 0 && s.m_job != CJ_FLAG && s.m_act != CA_PET && s.m_act != CA_COMFORT && trick < 0 ) g.m_face = s.m_demoYaw;
    if ( f.m_phase == CompanionPhaseE::FLIGHT && !w.m_ballFlying && s.m_job != CJ_ASIDE && s.m_demo < 0 )
        g.m_pos = { c.m_pos.x, 0.0f, c.m_pos.z }, g.m_sit = false;   // a ball rolls: it keeps still and watches
    if ( ( s.m_act == CA_HAPPY || s.m_act == CA_SHAKE || s.m_act == CA_BARK ) && clearHere ) g.m_stay = true;
    if ( s.m_act == CA_HAPPY || s.m_act == CA_SHAKE ) g.m_sit = false;

    // ---- moving (round the golfer and behind the ball while a shot is played)
    const Vector3 finalGoal = g.m_pos;
    if ( f.m_sitBy || s.m_deck ) g.m_pos = sitByGoal( s, f, c.m_pos, g.m_pos );
    else if ( shotPhase( f.m_phase ) && s.m_demo < 0 ) g.m_pos = routeVia( t, f, c.m_pos, g.m_pos );
    if ( g.m_pos.x != finalGoal.x || g.m_pos.z != finalGoal.z ) g.m_hurry = true, g.m_stay = false;
    const float distGoal = dist2( c.m_pos, g.m_pos );
    float       moved = 0.0f;
    GaitE       gait = GaitE::WALK;
    bool        there = distGoal < 0.2f;
    const bool  longWay = gi.m_far > 0.0f && ( s.m_roll > 0.5f ? distGoal > 0.8f : distGoal > gi.m_far ) && s.m_demo != CD_WALK;
    const float scale = c.m_scale;
    if ( !g.m_stay && !there )
    {
        float speed = demoSpeed > 0.0f ? demoSpeed : clampf( 0.4f + distGoal * ( g.m_hurry ? 0.9f : 0.55f ), gi.m_walk * 0.6f, g.m_hurry ? gi.m_run : std::max( gi.m_walk, gi.m_run * 0.7f ) );
        if ( longWay || ( demoSpeed > 0.0f && s.m_demo == CD_TROT && gi.m_far > 0.0f ) )
        {
            // the hedgehog curls up and rolls, the duck takes off
            s.m_roll = std::min( 1.0f, s.m_roll + dt / 0.35f );
            const bool duck = k == static_cast<int>( CompanionE::DUCK );
            speed = duck ? 4.0f : 3.0f;
            if ( demoSpeed > 0.0f ) speed = duck ? 2.5f : 1.8f;
            if ( s.m_roll > 0.9f ) there = stepTowards( c, w, g.m_pos, dt, speed, 1.0f, 7.0f, moved );
            if ( !duck ) s.m_rollAngle += moved / std::max( ( hedgehogMate().m_body.y * 1.25f + 0.02f ) * scale, 0.05f );
            c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        }
        else
        {
            s.m_roll = std::max( 0.0f, s.m_roll - dt / 0.4f );
            gait = speed > gi.m_walk * 1.5f ? gi.m_runGait : GaitE::WALK;
            float stride = isQuad( k ) ? quadOf( k ).m_stride : DuckStride;
            if ( gait == GaitE::TROT ) stride *= 1.5f;
            if ( isQuad( k ) )
            {
                // the stride grows with the speed (as far as the legs reach), so the steps keep pace without sliding
                const float L = quadOf( k ).legLen();
                stride = std::min( stride * std::max( 1.0f, speed / ( gi.m_walk * ( gait == GaitE::TROT ? 2.2f : 1.2f ) ) ), 2.2f * L );
            }
            s.m_stride = stride;   // remembered for the pose (the legs' sweep matches the stride)
            if ( s.m_roll <= 0.0f && c.m_sit < 0.3f ) there = stepTowards( c, w, g.m_pos, dt, speed, stride * scale, 8.0f, moved );
            c.m_gait = approach( c.m_gait, moved > 0.0f ? 1.0f : 0.0f, 10.0f, dt );
        }
    }
    else
    {
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        s.m_roll = std::max( 0.0f, s.m_roll - dt / 0.4f );
    }
    if ( trick >= 0 && s.m_roll < 0.05f )
    {
        if ( brings && !there && !g.m_stay ) c.m_carry = k == static_cast<int>( CompanionE::HEDGEHOG ) ? FX_LEAF : FX_FLOWER;   // on its way with the flower
        else companionTrickMove( c, trick, s.m_actT, dt );
    }
    else c.m_carry = 0;
    const bool atRest = ( there || g.m_stay ) && s.m_roll < 0.05f && g.m_pos.x == finalGoal.x && g.m_pos.z == finalGoal.z;
    if ( atRest && !g.m_stay ) c.m_yaw = turnYaw( c.m_yaw, g.m_face, 3.0f, dt );
    if ( s.m_act == CA_SNIFF && f.m_wind.x * f.m_wind.x + f.m_wind.z * f.m_wind.z > 0.01f )
    {
        // the nose points downwind: the head turns there (the body follows a little when it is far round)
        const float want = wrapAngle( yawOf( f.m_wind.x, f.m_wind.z ) - c.m_yaw );
        c.m_headYaw = approach( c.m_headYaw, clampf( want, -1.1f, 1.1f ), 6.0f, dt );
        c.m_headPitch = approach( c.m_headPitch, -0.3f, 6.0f, dt );
        if ( std::fabs( want ) > 1.0f ) c.m_yaw = turnYaw( c.m_yaw, c.m_yaw + want, 1.2f, dt );
    }
    else if ( s.m_act == CA_PET || s.m_act == CA_COMFORT || trick >= 0 )
        watchPoint( c, headAt( c, headHeight( k ) ), f.m_golfer + Vector3{ 0.0f, 0.45f, 0.0f }, dt, 1.0f, 0.0f );
    else if ( f.m_sitBy && atRest )
        watchPoint( c, headAt( c, headHeight( k ) ), f.m_sitLook, dt, 1.1f, 0.0f );
    else if ( w.m_ballFlying && c.m_gait < 0.2f )
        watchPoint( c, headAt( c, headHeight( k ) ), w.m_ball, dt, 1.0f, 1.5f );
    else if ( s.m_job == CJ_FLAG && atRest )
        watchPoint( c, headAt( c, headHeight( k ) ), f.m_pin + Vector3{ 0.0f, 0.4f, 0.0f }, dt, 1.2f, 0.0f );
    else if ( s.m_job == CJ_FETCH && atRest )
        watchPoint( c, headAt( c, headHeight( k ) ), f.m_golfer + Vector3{ 0.0f, 0.8f, 0.0f }, dt, 1.1f, 0.0f );
    else
        headIdle( c, dt, 0.35f );
    const bool sitWanted = atRest && g.m_sit && s.m_act != CA_HAPPY && s.m_act != CA_SHAKE && s.m_act != CA_PET;
    c.m_sit = approach( c.m_sit, sitWanted ? 1.0f : s.m_act == CA_PET && isQuad( k ) ? 0.25f : 0.0f, trick >= 0 ? 9.0f : 5.0f, dt );

    // ---- jumps and spins of joy
    if ( trick < 0 ) c.m_airK = -1.0f;
    if ( s.m_act == CA_HAPPY && s.m_actT >= 0.0f )
    {
        const float at = s.m_actT;
        switch ( static_cast<CompanionE>( k ) )
        {
        case CompanionE::DACHSHUND:
            // spins in a circle with little hops: the feet patter round
            c.m_yaw += 7.5f * dt;
            c.m_phase += 2.2f * dt;
            c.m_gait = 0.8f;
            gait = GaitE::TROT;
            c.m_lift = 0.06f * std::fabs( std::sin( at * 7.0f ) );
            break;
        case CompanionE::BADGER:
            c.m_lift = 0.05f * std::fabs( std::sin( at * 9.0f ) );
            c.m_yaw += 0.6f * std::cos( at * 4.5f ) * dt * 4.0f;
            c.m_phase += 2.0f * dt;
            c.m_gait = 0.5f;
            break;
        case CompanionE::FOX_CUB:
            if ( at > 0.7f )
            {
                jumpCycle( c, at - 0.7f, 0.55f, 0.09f );
                gait = GaitE::HOP;
            }
            break;
        case CompanionE::HEDGEHOG:
            jumpCycle( c, at, 0.42f, 0.035f );
            gait = GaitE::HOP;
            c.m_yaw += 3.5f * dt;
            break;
        case CompanionE::DUCK: c.m_lift = 0.05f * std::fabs( std::sin( at * 8.0f ) ); break;
        case CompanionE::LAMB:
            // pronking: straight up on all four stiff legs, a twist in the air
            c.m_lift = 0.13f * std::max( 0.0f, std::sin( at * 7.5f ) );
            c.m_gait = 0.0f;
            c.m_yaw += 0.9f * std::cos( at * 7.5f ) * dt * 3.0f;
            break;
        default: break;
        }
        if ( at < dt * 1.5f )
        {
            float        strength = 0.7f;
            const SoundE v = companionVoice( k, CompanionCallE::HAPPY, &strength );
            w.sound( v, c.m_pos, strength );
        }
    }
    else if ( s.m_roll < 0.05f && trick < 0 )
        c.m_lift = approach( c.m_lift, 0.0f, 20.0f, dt );
    // the duck's flight
    const bool duck = k == static_cast<int>( CompanionE::DUCK );
    if ( duck && s.m_roll > 0.0f ) c.m_lift = 0.5f * smooth01( s.m_roll ) * std::min( 1.0f, distGoal / 1.2f + 0.2f );
    settle( c, w );
    if ( onDeck( s, c.m_pos.x, c.m_pos.z ) ) c.m_pos.y = std::max( c.m_pos.y, s.m_deckA.y + c.m_lift * c.m_scale );
    c.m_pitch = 0.0f;

    // ---- the pose
    if ( isQuad( k ) )
    {
        QuadP q = quadOf( k );
        if ( s.m_stride > 0.0f && s.m_act != CA_HAPPY ) q.m_stride = s.m_stride;
        if ( trick >= 0 && !brings ) q.m_stride = 1.5f * quadOf( k ).m_stride, gait = GaitE::TROT;
        poseQuad( c, q, gait );
        followThrough( c, dt, 11.0f );
        if ( k == static_cast<int>( CompanionE::LAMB ) && c.m_sit > 0.001f )
        {
            // a lamb lies down rather than sits: the body on the grass, the legs folded under
            NodeS      *n = c.m_pose;
            const float u = c.m_sit;
            n[Q_BODY].m_pos.y = lerpf( n[Q_BODY].m_pos.y, q.m_body.y * 0.95f, u );
            n[Q_BODY].m_rot.x = lerpf( n[Q_BODY].m_rot.x, 0.0f, u );
            for ( int i = 0; i < 4; ++i )
            {
                const bool fore = i < 2;
                n[Q_FL + i].m_rot.x = lerpf( n[Q_FL + i].m_rot.x, fore ? 1.45f : -1.35f, u );
                n[Q_FLL + i].m_rot.x = lerpf( n[Q_FLL + i].m_rot.x, fore ? -2.6f : 2.6f, u );
            }
            n[Q_HEAD].m_rot.x = lerpf( n[Q_HEAD].m_rot.x, c.m_headPitch - 0.1f, u );
        }
        const bool holding = s.m_job == CJ_FLAG && atRest && s.m_act == CA_NONE;
        if ( trick >= 0 ) companionTrickPose( c, trick, s.m_actT, dt );
        else poseQuadActs( c, q, k, f, s.m_act, s.m_actT, holding, dt );
        if ( k == static_cast<int>( CompanionE::HEDGEHOG ) && s.m_roll > 0.0f ) poseRolled( c, q, s.m_roll, s.m_rollAngle );
        if ( k == static_cast<int>( CompanionE::LAMB ) && s.m_act == CA_HAPPY )
            for ( int i = 0; i < 4; ++i ) c.m_pose[Q_FL + i].m_rot.x = 0.0f, c.m_pose[Q_FLL + i].m_rot.x = 0.0f;   // stiff legs
    }
    else
    {
        followThrough( c, dt, 11.0f );
        poseDuck( c, f, trick >= 0 ? static_cast<int>( CA_NONE ) : s.m_act, s.m_actT, duck ? s.m_roll : 0.0f, dt );
        if ( trick >= 0 ) companionTrickPose( c, trick, s.m_actT, dt );
    }
    if ( feastActive( FeastE::LANTERN ) )
    {
        // For a trick it sticks its lantern into the ground on its right (it rolls and prances to its left, or ahead).
        const bool down = trick >= 0 && !brings;
        if ( down && s.m_rodDown <= 0.0f )
        {
            const Vector3 F = fwdOf( c.m_yaw );
            s.m_rodAt = { c.m_pos.x - F.z * 0.52f, 0.0f, c.m_pos.z + F.x * 0.52f };
            s.m_rodAt.y = w.ground( s.m_rodAt.x, s.m_rodAt.z ), s.m_rodYaw = c.m_yaw;
        }
        s.m_rodDown = clampf( s.m_rodDown + ( down ? dt : -dt ) / 0.35f, 0.0f, 1.0f );
    }
    // a trick broken off (the swing begins) or over: out of its pose in a moment, not at once
    if ( wasTrick && s.m_act != before ) s.m_blendT = TrickEase;
    if ( s.m_blendT > 0.0f && s.m_was.size() == static_cast<size_t>( MaxNodes ) )
    {
        s.m_blendT -= dt;
        const float u = smooth01( clampf( 1.0f - s.m_blendT / TrickEase, 0.0f, 1.0f ) );
        for ( int i = 0; i < MaxNodes; ++i )
        {
            NodeS       &a = c.m_pose[i];
            const NodeS &z = s.m_was[static_cast<size_t>( i )];
            a.m_pos = Vector3Lerp( z.m_pos, a.m_pos, u );
            a.m_scale = Vector3Lerp( z.m_scale, a.m_scale, u );
            a.m_rot = { z.m_rot.x + wrapAngle( a.m_rot.x - z.m_rot.x ) * u, z.m_rot.y + wrapAngle( a.m_rot.y - z.m_rot.y ) * u, z.m_rot.z + wrapAngle( a.m_rot.z - z.m_rot.z ) * u };
        }
    }

    // ---- its calls: petted (with the stroke of fur), comforting, sniffing the wind (each once, when the act begins there)
    {
        auto crossed = [&]( float at ) { return s.m_actT >= at && s.m_actT - dt < at; };
        int call = -1;
        if ( s.m_act == CA_PET && crossed( 0.2f ) ) call = static_cast<int>( CompanionCallE::PET );
        if ( s.m_act == CA_COMFORT && crossed( 0.5f ) ) call = static_cast<int>( CompanionCallE::COMFORT );
        if ( s.m_act == CA_SNIFF && crossed( 0.3f ) ) call = static_cast<int>( CompanionCallE::SNIFF );
        if ( trick >= 0 && crossed( 0.3f ) ) call = static_cast<int>( trick == FriendHearts - 1 ? CompanionCallE::HAPPY : CompanionCallE::PET );
        if ( call >= 0 && w.m_audio )
        {
            float        strength = 0.0f;
            const SoundE v = companionVoice( k, static_cast<CompanionCallE>( call ), &strength );
            if ( strength > 0.0f ) w.sound( v, c.m_pos, strength * 2.0f );   // near the player: little fading
            if ( s.m_act == CA_PET ) w.m_audio->play( SoundE::PET_HAPPY, 0.8f );
        }
    }

    // ---- hearts and drops
    const Vector3 head = headAt( c, headHeight( k ) );
    s.m_heartT -= dt;
    if ( s.m_act == CA_PET && s.m_actT > 0.2f && s.m_heartT <= 0.0f )
    {
        s.m_heartT = 0.32f;
        const float a = c.m_rng.range( -Pi, Pi );
        puff( c, head + Vector3{ std::sin( a ) * 0.06f, 0.05f, std::cos( a ) * 0.06f }, { std::sin( a ) * 0.12f, c.m_rng.range( 0.35f, 0.55f ), std::cos( a ) * 0.12f },
              c.m_rng.range( 0.06f, 0.09f ), 1.3f, 0 );
    }
    if ( s.m_act == CA_SHAKE && s.m_actT > 0.15f && s.m_actT < ActLen[CA_SHAKE] - 0.3f && s.m_heartT <= 0.0f )
    {
        s.m_heartT = 0.05f;
        const float a = c.m_rng.range( -Pi, Pi ), up = c.m_rng.range( 0.6f, 1.4f );
        const Vector3 body = headAt( c, headHeight( k ) * 0.7f );
        puff( c, body, { std::sin( a ) * 1.3f, up, std::cos( a ) * 1.3f }, c.m_rng.range( 0.035f, 0.05f ), 0.55f, 1 );
    }
    moveFx( c, dt );
}

// ---- Shared with the tricks and the terrace (CompanionRig.h) ----

bool         companionIsQuad( int k ) { return isQuad( k ); }
const QuadP &companionQuad( int k ) { return quadOf( k ); }
void         companionPuff( CritterS &c, Vector3 at, Vector3 vel, float size, float life, int kind, float yaw ) { puff( c, at, vel, size, life, kind, yaw ); }
void         companionMoveFx( CritterS &c, float dt ) { moveFx( c, dt ); }
float        companionHeadHeight( int k ) { return headHeight( k ); }
void         companionCurl( CritterS &c, const QuadP &p, float amount, float angle ) { poseRolled( c, p, amount, angle ); }
void         companionDuckRest( CritterS &c, float dt ) { poseDuck( c, CompanionFrameS{}, CA_NONE, 0.0f, 0.0f, dt ); }

// ---- The wild badger ------------------------------------------------------------------------------------------

namespace
{

enum BadgerStateE : int { BD_SNUFFLE = 0, BD_WALK, BD_ALERT };

void buildBadgerI( ModelS &m ) { buildQuad( m, badgerQuad(), &badgerFace ); }

void updateBadgerI( CritterS &c, float dt, WorldS &w )
{
    const QuadP &P = badgerQuad();
    if ( c.m_age == 0.0f ) c.m_wait = c.m_rng.range( 1.0f, 4.0f );
    poseRest( c, dt );
    c.m_wait -= dt;
    float sniff = 0.0f;
    switch ( c.m_state )
    {
    case BD_SNUFFLE:
        // nose to the ground, snuffling for worms, the head swinging slowly
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        sniff = 1.0f;
        c.m_headYaw = approach( c.m_headYaw, 0.35f * std::sin( c.m_age * 1.3f ), 4.0f, dt );
        if ( c.m_wait <= 0.0f )
        {
            Vector3 tgt;
            if ( pickNear( c, w, 1.5f, 5.0f, tgt ) ) c.m_target = tgt, c.m_state = BD_WALK;
            c.m_wait = c.m_rng.range( 2.0f, 5.0f );
        }
        break;
    case BD_WALK:
        headIdle( c, dt, 0.2f );
        if ( walkTowards( c, w, c.m_target, dt, 0.5f, P.m_stride, 4.0f ) ) c.m_state = BD_SNUFFLE, c.m_wait = c.m_rng.range( 2.0f, 5.0f );
        break;
    case BD_ALERT:
        c.m_gait = approach( c.m_gait, 0.0f, 8.0f, dt );
        watchPoint( c, headAt( c, 0.15f ), w.m_ballFlying ? w.m_ball : w.m_golfer, dt, 1.1f, 2.0f );
        if ( c.m_wait <= 0.0f ) c.m_state = BD_SNUFFLE, c.m_wait = c.m_rng.range( 1.0f, 3.0f );
        break;
    default: break;
    }
    c.m_sit = approach( c.m_sit, c.m_state == BD_ALERT ? 1.0f : 0.0f, 5.0f, dt );
    settle( c, w );
    poseQuad( c, P, GaitE::WALK );
    followThrough( c, dt, 12.0f );
    NodeS *n = c.m_pose;
    n[Q_HEAD].m_rot.x += 0.5f * sniff;
    n[Q_HEAD].m_scale.z *= 1.0f + 0.04f * sniff * std::sin( c.m_age * 22.0f );
    n[Q_BODY].m_rot.z += 0.05f * c.m_gait * std::sin( 2.0f * Pi * c.m_phase );   // the rolling shuffle
    quadTail( c, P, 0.1f, 0.15f, 5.0f );
    quadEars( c, P, w.m_sad > 0.0f ? 0.4f : 0.0f, c.m_state == BD_ALERT ? 1.0f : 0.0f );
}

void eventBadgerI( CritterS &c, const DecorEventS &e, WorldS &w )
{
    (void)w;
    const float d = dist2( e.m_pos, c.m_pos );
    if ( ( e.m_kind == DecorEventE::SHOT_STRUCK && d < 30.0f ) || ( e.m_kind == DecorEventE::BALL_LANDED && d < 20.0f ) )
    {
        c.m_state = BD_ALERT;
        c.m_wait = c.m_rng.range( 3.0f, 5.0f );
    }
}

}   // namespace

void buildBadger( ModelS &m ) { buildBadgerI( m ); }
void updateBadger( CritterS &c, float dt, WorldS &w ) { updateBadgerI( c, dt, w ); }
void eventBadger( CritterS &c, const DecorEventS &e, WorldS &w ) { eventBadgerI( c, e, w ); }

}   // namespace evergreen
