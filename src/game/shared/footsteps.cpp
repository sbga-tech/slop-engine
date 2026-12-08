//====== Copyright © 1996-2005, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "engine/ivdebugoverlay.h"

#ifdef CLIENT_DLL
	#include "prediction.h"
	#define CRecipientFilter C_RecipientFilter
	#include "c_basedoor.h"
	#include "decals.h"
#else
	#include "triggers.h"
	#include "movehelper_server.h"
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar sv_showfootsteps("sv_showfootsteps", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "Shows client (red) and server (green) footsteps (1=client-only, 2=server-only, 3=both)" );
ConVar sv_footstepinterval( "sv_footstepinterval", "0.22", FCVAR_REPLICATED | FCVAR_CHEAT );

extern ConVar sv_footsteps;

#ifdef CLIENT_DLL
static ConVar cl_footstep_fx( "cl_footstep_fx", "0", FCVAR_DEVELOPMENTONLY );
#endif

const char *GetTranslatedSurface( const Vector& origin, const char *surfaceName );

//--------------------------------------------------------------------------------------------------------
float CBaseCombatCharacter::GetFootstepRunThreshold( void ) const
{
	const float RunSpeedThreshold = 110.0f;
	return RunSpeedThreshold;
}


//--------------------------------------------------------------------------------------------------------------
/**
 * Play a footstep sound based on the anim info.  Sounds are only played if we're moving fast enough, etc
 */
void CBaseCombatCharacter::PlayFootstepSound( const Vector& origin, bool leftFoot, bool feetInWater, bool kneesInWater, bool jumping )
{
	if ( !sv_footsteps.GetFloat() )
		return;

	if ( GetMoveType() == MOVETYPE_NOCLIP || GetMoveType() == MOVETYPE_OBSERVER )
		return;

	/// don't play a footstep sound if we recently played one
	if ( !m_footstepTimer.IsElapsed() && !jumping )
		return;

	if ( !AreFootstepsAudible() )
		return;

	surfacedata_t *psurface = NULL;
	
#ifdef CLIENT_DLL
	Vector vel;
	EstimateAbsVelocity( vel );
#else
	Vector vel = GetAbsVelocity();
#endif
	if ( !jumping )
	{
		vel.z = 0;	// we only care about the XY movement - Z vel is free
	}
	float speed = VectorLength( vel );

	float volume = 1.0f;
	const float MaxVolumeSpeed = 100.0f;
	const float MinFootstepVolume = 0.1f;
	if ( speed < MaxVolumeSpeed && !IsPlayer() )
	{
		volume = speed/MaxVolumeSpeed;
	}
	if ( volume < MinFootstepVolume )
	{
		return;
	}

	if ( GetMoveType() == MOVETYPE_LADDER )
	{
#ifdef CLIENT_DLL
		CBasePlayer *player = ToBasePlayer( this );
		if ( player && player->GetLadderSurfaceProps() != 0 )
		{
			psurface = physprops->GetSurfaceData( player->GetLadderSurfaceProps() );
		}
		else
		{
			psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "ladder" ) );
		}
#else
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "ladder" ) );
#endif
	}
	else if ( kneesInWater )
	{
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "wade" ) );
	}
	else if ( feetInWater )
	{
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "water" ) );
	}
	else
	{
		// walking speed is 100 in CS - see CCSGameMovement::CheckParameters()
		if ( !IsFootstepAudible( speed, jumping ) )
			return; // player is not running, so no footsteps

		psurface = GetGroundSurface();
	}

	if ( !psurface )
		return;

	bool running = speed >= GetFootstepRunThreshold();

	unsigned short stepSoundName = 0;
	if ( running )
	{
		stepSoundName = (leftFoot) ? psurface->sounds.runStepLeft : psurface->sounds.runStepRight;
	}
	else
	{
		stepSoundName = (leftFoot) ? psurface->sounds.walkStepLeft : psurface->sounds.walkStepRight;
	}

	if ( !stepSoundName )
		return;

#ifdef GAME_DLL
	// Background map can populate infected before a player runs a command.  MoveHelperServer() actually creates the singleton,
	// so we force it to create itself here to avoid a crash.
	IPhysicsSurfaceProps *physprops = MoveHelperServer()->GetSurfaceProps();
#else
	IPhysicsSurfaceProps *physprops = MoveHelper()->GetSurfaceProps();
#endif
	const char *pSoundName = physprops->GetString( stepSoundName );
	const char *pTranslatedSoundName = GetFootstepSound( pSoundName, !leftFoot, speed, jumping );

	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( pTranslatedSoundName, params, NULL ) )
	{
		pTranslatedSoundName = pSoundName;

		if ( !CBaseEntity::GetParametersForSound( pTranslatedSoundName, params, NULL ) )
		{
			return;
		}
	}

	m_footstepTimer.Start( sv_footstepinterval.GetFloat() );	// we're playing a sound - don't do so again for a short interval

	CRecipientFilter filter;
	filter.AddRecipientsByPAS( origin );

#ifndef CLIENT_DLL
	// im MP, server removed all players in origins PVS, these players 
	// generate the footsteps clientside
	if ( gpGlobals->maxClients > 1 )
		filter.RemoveRecipientsByPVS( origin );
#endif

	EmitSound_t ep;

	// allowing for footsteps to complete and not be cut off by the next footstep in some cases
#ifdef TERROR
	ep.m_nChannel = params.channel;
#else
	ep.m_nChannel = CHAN_BODY;
#endif

	ep.m_pSoundName = params.soundname;
	ep.m_flVolume = params.volume;
	ep.m_SoundLevel = params.soundlevel;
	ep.m_nFlags = 0;
	ep.m_nPitch = params.pitch;
	ep.m_pOrigin = &origin;

	EmitSound( filter, entindex(), ep );

#ifdef CLIENT_DLL

	if ( cl_footstep_fx.GetBool() )
	{
		// Create particle effects
		const char *particleSystemName = NULL;

		switch ( psurface->game.material )
		{
		case CHAR_TEX_GRASS:
		case CHAR_TEX_LEAVES:
			particleSystemName = "footstep_grass";
			break;
		case CHAR_TEX_MUD:
			particleSystemName = "footstep_mud";
			break;
		case CHAR_TEX_SLOSH:
			particleSystemName = "footstep_wet";
			break;
		case CHAR_TEX_PUDDLE:
			particleSystemName = "footstep_puddle";
			break;
		case CHAR_TEX_DIRT:
		case CHAR_TEX_SAND:
		case CHAR_TEX_WOOD:
			particleSystemName = "footstep_dirt";
			break;
		default:
			particleSystemName = NULL;
			break;
		}
		
		if ( particleSystemName )
		{
			Vector vecFootPosition;
			QAngle angFootOrientation;
			GetAttachment((leftFoot) ? m_leftFootAttachment : m_rightFootAttachment, vecFootPosition, angFootOrientation );
			DispatchParticleEffect( particleSystemName, vecFootPosition, angFootOrientation );
			//DispatchParticleEffect( particleSystemName, PATTACH_POINT, this, (leftFoot) ? m_leftFootAttachment : m_rightFootAttachment );
		}
	}
#endif

	OnFootstep( origin, leftFoot, jumping );

	const float duration = 6.0f;
	const float size = 5.0f;

#ifdef GAME_DLL
#ifndef TERROR
	if ( IsPlayer() )
	{
		CBasePlayer *player = ToBasePlayer( this );
		if ( player )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "player_footstep" );
			if ( event )
			{
				event->SetInt("userid", player->GetUserID() );
				gameeventmanager->FireEvent( event );
			}
		}
	}
#endif
	if ( sv_showfootsteps.GetInt() & 2 )
	{
		// draw green server footstep markers
		NDebugOverlay::Line( origin - Vector( 0, 0, size ), origin + Vector( 0, 0, size ), 0, 255, 0, true, duration );
		NDebugOverlay::Line( origin - Vector( 0, size, 0 ), origin + Vector( 0, size, 0 ), 0, 255, 0, true, duration );
		NDebugOverlay::Line( origin - Vector( size, 0, 0 ), origin + Vector( size, 0, 0 ), 0, 255, 0, true, duration );
	}

#else

	if ( sv_showfootsteps.GetInt() & 1 )
	{
		// draw red client footstep markers
		debugoverlay->AddLineOverlay( origin - Vector( 0, 0, size ), origin + Vector( 0, 0, size ), 255, 0, 0, true, duration );
		debugoverlay->AddLineOverlay( origin - Vector( 0, size, 0 ), origin + Vector( 0, size, 0 ), 255, 0, 0, true, duration );
		debugoverlay->AddLineOverlay( origin - Vector( size, 0, 0 ), origin + Vector( size, 0, 0 ), 255, 0, 0, true, duration );
	}

#endif
}


//--------------------------------------------------------------------------------------------------------------
