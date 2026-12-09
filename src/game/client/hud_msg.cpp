//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//
//
//  hud_msg.cpp
//
#include "cbase.h"
#include "clientmode.h"
#include "hudelement.h"
#include "keyvalues.h"
#include "vgui_controls/animationcontroller.h"
#include "engine/ienginesound.h"
#include <bitbuf.h>
#include "clientterrorplayer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

/// USER-DEFINED SERVER MESSAGE HANDLERS

void CHud::MsgFunc_ResetHUD( bf_read &msg )
{
	ResetHUD();
}

void CHud::ResetHUD()
{
	// clear all hud data
	GetClientMode()->GetViewportAnimationController()->CancelAllAnimations();

	for ( int i = 0; i < GetHudList().Size(); i++ )
	{
		GetHudList()[i]->Reset();
	}

	GetClientMode()->GetViewportAnimationController()->RunAllAnimationsToCompletion();

	// reset sensitivity
	m_flMouseSensitivity = 0;
	m_flMouseSensitivityFactor = 0;

	GetClientMode()->OnResetHUD();
}

void CHud::MsgFunc_TransitionRestore( bf_read &msg )
{
	for ( int i = 0; i < m_HudList.Size(); i++ )
	{
		m_HudList[i]->TransitionRestore();
	}
}

void CHud::MsgFunc_Spawn( bf_read &msg )
{
	C_TerrorPlayer *localPlayer = C_TerrorPlayer::GetLocalTerrorPlayer();
	if ( localPlayer )
	{
		localPlayer->m_iTeamNum = msg.ReadByte();
		localPlayer->OnSpawn();

		// Prevent attack from getting stuck on, and fix up some other commands for good measure...
		engine->ClientCmd_Unrestricted( "-attack; -attack2; -duck; -speed; -forward; -moveright; -moveleft; -back; -use\n" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------

void CHud::MsgFunc_SendAudio( bf_read &msg )
{
	char szString[2048];
	msg.ReadString( szString, sizeof(szString) );
	
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, szString );
}
