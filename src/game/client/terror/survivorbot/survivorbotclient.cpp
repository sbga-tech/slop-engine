// SurvivorBotClient.cpp
// Copyright (c) 2007 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"
#include "survivorbotclient.h"
#include "voice_status.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT( C_SurvivorBot, DT_SurvivorBot, SurvivorBot )
	RecvPropInt( RECVINFO( m_humanSpectatorUserID ) ),
	RecvPropInt( RECVINFO( m_humanSpectatorEntIndex ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
C_SurvivorBot::C_SurvivorBot() : C_TerrorPlayer()
{
}


//--------------------------------------------------------------------------------------------------------
C_SurvivorBot::~C_SurvivorBot()
{
}


extern ConVar sv_disable_glow_survivors;

//--------------------------------------------------------------------------------------------------------
bool C_SurvivorBot::ShouldShowVOIPIcon() const
{
	// Hide all Voice icons in Realism mode, so they can't be used to highlight players
	if ( sv_disable_glow_survivors.GetBool() )
		return false;

	bool bShowIcon = true;
	bool bIsTalking = GetClientVoiceMgr()->IsPlayerSpeaking( entindex() );

	if ( HasAHumanSpectator() )
	{
		int iIndex = GetHumanSpectatorEntIndex();
		C_BasePlayer *pHuman = UTIL_PlayerByIndex( iIndex );
		if ( C_BasePlayer::IsLocalPlayer( pHuman ) )
		{
			// Local player is not going to be dormant, so we can reference the player object.
			bIsTalking = GetClientVoiceMgr()->IsLocalPlayerSpeaking( pHuman->GetSplitScreenPlayerSlot() );
			bShowIcon = false;	// don't show the world icon to either local player
		}
		else
		{
			if ( iIndex > 0 )
			{
				bIsTalking = GetClientVoiceMgr()->IsPlayerSpeaking( iIndex );
			}
		}
	}

	return bShowIcon && bIsTalking && !IsLocalPlayer( this );
}

//----------