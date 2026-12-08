//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include <vgui_controls/controls.h>
#include <vgui_controls/panel.h>
#include <vgui/isurface.h>
#include "vgui_avatarimage.h"
#if defined( _X360 )
#include "xbox/xbox_win32stubs.h"
#endif
#include "steam/steam_api.h"
#include "hud.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


DECLARE_BUILD_FACTORY( CAvatarImagePanel );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CAvatarImage::CAvatarImage( void )
{
	m_iTextureID = -1;
	ClearAvatarSteamID();
	m_SourceArtSize = k_EAvatarSize32x32;
	m_pFriendIcon = NULL;
	m_nX = 0;
	m_nY = 0;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImage::ClearAvatarSteamID( void ) 
{ 
	m_bValid = false; 
	m_bFriend = false;
	m_SteamID.Set( 0, k_EUniverseInvalid, k_EAccountTypeInvalid );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CAvatarImage::SetAvatarSteamID( CSteamID steamIDUser )
{
	if ( m_steamIDUser == steamIDUser && m_bValid )
		return true;

	ClearAvatarSteamID();
	m_steamIDUser = steamIDUser;

	if ( steamapicontext->SteamFriends() && steamapicontext->SteamUtils() )
	{
		m_SteamID = steamIDUser;

		uint32 expectedDimension = 0;
		int iAvatar = 0;
		switch( m_SourceArtSize )
		{
		case k_EAvatarSize32x32: 
			expectedDimension = 32;
			iAvatar = steamapicontext->SteamFriends()->GetSmallFriendAvatar( m_SteamID );
			break;
		case k_EAvatarSize64x64: 
			expectedDimension = 64;
			iAvatar = steamapicontext->SteamFriends()->GetMediumFriendAvatar( m_SteamID );
			break;
		case k_EAvatarSize184x184: 
			expectedDimension = 184;
			iAvatar = steamapicontext->SteamFriends()->GetLargeFriendAvatar( m_SteamID );
			break;
		}

		/*
		// See if it's in our list already
		*/

		uint32 wide, tall;
		if ( steamapicontext->SteamUtils()->GetImageSize( iAvatar, &wide, &tall ) )
		{
			bool bUseSteamImage = true;
			if ( wide == 0 || tall == 0 || wide != expectedDimension || tall != expectedDimension )
			{
				// attempt to handle rare data integrity issue, avatar got lost
				bUseSteamImage = false;
				if ( m_SourceArtSize == k_EAvatarSize32x32 )
				{
					// mock up solid white as 32x32
					wide = tall = 32;
				}
				else if ( m_SourceArtSize == k_EAvatarSize64x64 )
				{
					// mock up solid white as 64x64
					 wide = tall = 64;
				}
				else if ( m_SourceArtSize == k_EAvatarSize184x184 )
				{
					// mock up solid white as 184x184
					wide = tall = 184;
				}
				else
				{
					// really bad off, can't resolve avatar dimensions, prevent any drawing by not doing proper init
					wide = tall = 0;
				}
			}			

			int cubImage = wide * tall * 4;
			if ( cubImage )
			{
				byte *rgubDest = (byte*)malloc( cubImage );
				if ( bUseSteamImage )
				{
					steamapicontext->SteamUtils()->GetImageRGBA( iAvatar, rgubDest, cubImage );
				}
				else
				{
					// solid white, avoids any issue with where the alpha channel is
					memset( rgubDest, 0xFF, cubImage );
				}
				InitFromRGBA( rgubDest, wide, tall );
				free( rgubDest );
			}
		}

		UpdateFriendStatus();
	}

	return m_bValid;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImage::UpdateFriendStatus( void )
{
	if ( !m_SteamID.IsValid() )
		return;

	if ( steamapicontext->SteamFriends() && steamapicontext->SteamUtils() )
	{
		m_bFriend = steamapicontext->SteamFriends()->HasFriend( m_SteamID, k_EFriendFlagImmediate );
		if ( m_bFriend && !m_pFriendIcon )
		{
			m_pFriendIcon = HudIcons().GetIcon( "ico_friend_indicator_avatar" );

			if ( m_pFriendIcon )
			{ 
				m_flFriendIconSizeRatio = (float)m_pFriendIcon->Width() / (float)m_pFriendIcon->Height();
			}
			else
			{
				m_flFriendIconSizeRatio = 1.0f;
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImage::InitFromRGBA( const byte *rgba, int width, int height )
{
	if ( m_iTextureID == -1 )
	{
		m_iTextureID = vgui::surface()->CreateNewTextureID( true );
	}

	vgui::surface()->DrawSetTextureRGBA( m_iTextureID, rgba, width, height );
	m_nWide = XRES(width);
	m_nTall = YRES(height);
	m_Color = Color( 255, 255, 255, 255 );

	m_bValid = true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImage::Paint( void )
{
	if ( m_bValid )
	{
		int x = m_nX;
		int y = m_nY;

		if ( m_bFriend && m_pFriendIcon )
		{
			int width = (int)( (float)m_nTall * m_flFriendIconSizeRatio );
			m_pFriendIcon->DrawSelf( x, y, width, m_nTall, m_Color );
			x += width;
		}

		vgui::surface()->DrawSetColor( m_Color );
		vgui::surface()->DrawSetTexture( m_iTextureID );
		vgui::surface()->DrawTexturedRect( x, y, x + m_iAvatarSize, y + m_iAvatarSize );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CAvatarImagePanel::CAvatarImagePanel( vgui::Panel *parent, const char *name ) : vgui::ImagePanel( parent, name )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImagePanel::SetPlayer( C_BasePlayer *pPlayer )
{
	if ( pPlayer )
	{
		int iIndex = pPlayer->entindex();
		SetPlayerByIndex( iIndex );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImagePanel::SetPlayerByIndex( int iIndex )
{
	if ( iIndex )
	{
		player_info_t pi;
		if ( engine->GetPlayerInfo(iIndex, &pi) )
		{
			SetPlayerByFriendsID( pi.friendsID );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImagePanel::SetPlayerByFriendsID( uint32 friendsID )
{
	if ( friendsID && steamapicontext->SteamUtils() )
	{
		CSteamID steamIDForPlayer( friendsID, 1, steamapicontext->SteamUtils()->GetConnectedUniverse(), k_EAccountTypeIndividual );

		if ( !GetImage() )
		{
			CAvatarImage *pImage = new CAvatarImage();
			SetImage( pImage );
		}

		// Indent the image. These are deliberately non-resolution-scaling.
		GetImage()->SetPos( 0, 0 );
		int wide = GetWide();

		((CAvatarImage*)GetImage())->SetAvatarSize( ( wide > 32 ) ? k_EAvatarSize64x64 : k_EAvatarSize32x32 );
		((CAvatarImage*)GetImage())->SetAvatarSteamID( steamIDForPlayer );

		GetImage()->SetSize( wide, GetTall() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CAvatarImagePanel::PaintBackground( void )
{
	vgui::IImage *pImage = GetImage();
	if ( pImage )
	{
		pImage->SetColor( GetDrawColor() );
		pImage->Paint();
	}
}
