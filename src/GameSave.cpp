/**
 * @file GameSave.cpp
 * @brief Game::applyRestored(): the game takes up a restored backup without starting again.
 * @author Rene Weller
 */
#include "Game.h"

#include "Achievements.h"
#include "CharacterEditor.h"
#include "Friends.h"
#include "GhostPlay.h"
#include "Lang.h"
#include "Palette.h"
#include "Stickers.h"

#include <algorithm>

namespace evergreen
{

void Game::applyRestored()
{
    setLanguage( m_settings.m_language == 1 ? LangE::EN : LangE::DE );
    setVision( static_cast<VisionE>( m_settings.m_colorBlind ) );
    achievementsBind( &m_settings );
    stickersCheck();
    friendStart( m_settings );   // an older backup: what was played counts, once
    customLoadAll( m_settings );
    for ( int &c : m_settings.m_playerChar ) c = std::clamp( c, 0, std::max( 0, characterCount() - 1 ) );
    m_settings.m_teamPartner = std::clamp( m_settings.m_teamPartner, 0, std::max( 0, characterCount() - 1 ) );
    m_settings.m_character = m_settings.m_playerChar[0];
    for ( int c = 0; c < characterCount(); ++c )
    {
        const auto it = m_settings.m_outfits.find( character( c ).m_id );
        setCharacterOutfit( c, it != m_settings.m_outfits.end() ? it->second : 0 );
    }
    m_audio.setVolume( m_settings.m_volume );
    m_audio.setMixer( m_settings.m_music ? m_settings.m_musicVolume : 0.0f, m_settings.m_effectsVolume, m_settings.m_ambienceVolume );
    m_audio.setVoice( m_settings.m_voices, m_settings.m_voiceVolume );
    m_audio.setMusicSynth( m_settings.m_musicSynth );
    if ( m_screen == ScreenE::TITLE ) m_audio.setMusic( m_settings.m_music ? MusicE::TITLE : MusicE::NONE );
    ghostRestored();   // statistics, medals and the daily streak are read from the settings each time
    m_clubhouse.refreshPhotos();
    if ( m_screen == ScreenE::TITLE ) refreshBackdrop();
}

}   // namespace evergreen
