// SurvivorVision.cpp
// Implementation of the Survivor Bot vision system
// Author: Michael Booth, November 2006
// Copyright (c) 2006 Turtle Rock Studios, Inc. - All Rights Reserved

#include "cbase.h"

#include "nav.h"
#include "nextbot.h"
#include "survivorvision.h"
#include "nextbotutil.h"

#include "terrorplayer.h"
#include "terrorshared.h"

#include "tier0/vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar SurvivorVisionRangeObscured( "survivor_vision_range_obscured", "750", FCVAR_CHEAT );
ConVar SurvivorVisionRange( "survivor_vision_range", "1500", FCVAR_CHEAT );

extern bool IsInCommentaryMode( void );


//------------------------------------------------------------------------------------------
SurvivorVision::SurvivorVision( INextBot *bot ) : IVision( bot )
{
}


//------------------------------------------------------------------------------------------
/**
 * Reset to initial state
 */
void SurvivorVision::Reset( void )
{
	IVision::Reset();

	m_FOV = GetDefaultFieldOfView();
	m_cosHalfFOV = cos( m_FOV/2.0f );

	m_reactionTime = RandomFloat( 0.2f, 0.3f );
}


//------------------------------------------------------------------------------------------
float SurvivorVision::GetMaxVisionRange( void ) const
{
	// if we are standing in an OBSCURED area, we can't see very far
	TerrorNavArea *area = (TerrorNavArea *)GetBot()->GetEntity()->GetLastKnownArea();

	if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_OBSCURED ) )
	{
		return SurvivorVisionRangeObscured.GetFloat();
	}

	return SurvivorVisionRange.GetFloat();
}


//------------------------------------------------------------------------------------------
/**
 * Return true if we 'notice' the subject, even if we have clear LOS
 */
bool SurvivorVision::IsNoticed( CBaseEntity *subject ) const
{
/*
	if ( subject->IsPlayer() )
	{
		CTerrorPlayer *player = ToTerrorPlayer( subject );
		if ( player->GetTeamNumber() == TEAM_ZOMBIE && player->IsCamouflaged( CTerrorPlayer::COMPLETELY ) )
		{
			// can't see hidden Hunters
			return false;
		}
	}
	else
	{
		INextBot *subjectBot = dynamic_cast< INextBot * >( subject );
		if ( subjectBot && subjectBot->GetEntity()->GetTeamNumber() == TEAM_ZOMBIE )
		{
			// only pay attention to enraged infected, or nearby ones
			// TODO: we might still want to watch these guys, and just not attack
			const float nearbyRange = 1000.0f;
			if ( !subjectBot->GetBodyInterface()->IsArousal( IBody::INTENSE ) && GetBot()->IsRangeGreaterThan( subjectBot->GetPosition(), nearbyRange ) )
			{
				return false;
			}
		}
	}
*/

	// for now, notice everything we don't explicitly ignore
	return !IsIgnored( subject );
}


//------------------------------------------------------------------------------------------
bool SurvivorVision::IsIgnored( CBaseEntity *subject ) const
{
	if ( subject->IsPlayer() && ToTerrorPlayer( subject )->IsGhost() )
	{
		// ignore ghosts
		return true;
	}

	if ( subject->IsInStasis() )
	{
		// Tank bot in versus is in stasis while waiting for a player takeover
		return true;
	}

	if ( IsInCommentaryMode() && !TheDirector->IsFinale() && subject->IsPlayer() && (subject->GetTeamNumber() == TEAM_ZOMBIE) )
	{
		//ignore common zombie bosses in commentary mode (because we're about to be fodder)
		switch( ToTerrorPlayer( subject )->GetClass() )
		{
		case ZOMBIE_HUNTER:
		case ZOMBIE_SMOKER:
		case ZOMBIE_BOOMER:
		case ZOMBIE_CHARGER:
		case ZOMBIE_SPITTER:
		case ZOMBIE_JOCKEY:
			return true;
		}
	}

	//
	// Unless subject is "very close", we can't see them in the darkness, or in OBSCURED areas
	//
	const float veryClose = 400.0f;
	if ( GetBot()->IsRangeGreaterThan( subject, veryClose ) )
	{
		CBaseCombatCharacter *actor = subject->MyCombatCharacterPointer();
		if ( actor )
		{
			TerrorNavArea *area = (TerrorNavArea *)actor->GetLastKnownArea();
			if ( area )
			{
				if ( area->HasSpawnAttributes( TerrorNavArea::SPAWN_OBSCURED ) )
				{
					// dense foliage or similar is blocking our view
					return true;
				}

				const float dark = 0.1f;
				if ( area->GetLightIntensity( actor->GetAbsOrigin() ) < dark )
				{
					// too dark to see them
					return true;
				}
			}
		}
	}

	// ignore dead guys
	return !subject->IsAlive();
}


