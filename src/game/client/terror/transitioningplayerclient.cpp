// TransitioningPlayer.cpp
// A placeholder entity representing a player who is still transitioning across a changelevel
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "transitioningplayer.h"

#include "clientterrorplayer.h"
#include "addonmodel.h"
#include "weapons/terrorweapon.h"
#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


ConVar RebuildAddonModels( "z_transitioning_player_addon_rebuild", "1" );

//--------------------------------------------------------------------------------------------------------
void UTIL_ClipTraceToTransitioningPlayers( const Vector& vecAbsStart, const Vector& vecAbsEnd, unsigned int mask, ITraceFilter *filter, trace_t *tr )
{
	trace_t playerTrace;
	Ray_t ray;
	float smallestFraction = tr->fraction;
	const float maxRange = 60.0f;

	ray.Init( vecAbsStart, vecAbsEnd );

	for ( int k = 0; k < g_TransitioningPlayers.Count(); ++k )
	{
		C_TransitioningPlayer *player = g_TransitioningPlayers[k];

		if ( !player || player->IsDormant() )
			continue;

		if ( filter && filter->ShouldHitEntity( player, mask ) == false )
			continue;

		float range = DistanceToRay( player->WorldSpaceCenter(), vecAbsStart, vecAbsEnd );
		if ( range < 0.0f || range > maxRange )
			continue;

		enginetrace->ClipRayToEntity( ray, mask|CONTENTS_HITBOX, player, &playerTrace );
		if ( playerTrace.fraction < smallestFraction )
		{
			// we shortened the ray - save off the trace
			*tr = playerTrace;
			smallestFraction = playerTrace.fraction;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_TransitioningPlayer::OnNewModel( void )
{
	RemoveAddonModels();
	SetNextClientThink( gpGlobals->curtime + 0.1f );

	CStudioHdr *hdr = BaseClass::OnNewModel();

	m_blinkFlexController = FindFlexController( "blink" );
	SetFlexWeight( m_blinkFlexController, 0 );

	return hdr;
}


//--------------------------------------------------------------------------------------------------------
char *C_TransitioningPlayer::GetIDString( void )
{
	static char name[MAX_PLAYER_NAME_LENGTH * 2];
	V_snprintf( name, sizeof( name ), "%s (LOADING)", m_playerName.Get() );
	return name;
}


//--------------------------------------------------------------------------------------------------------
Color C_TransitioningPlayer::GetColor( void ) const
{
	int userID = engine->GetPlayerForUserID( m_userID );
	if ( userID == 0 )
	{
		g_TransitioningPlayers.FindAndRemove( const_cast< C_TransitioningPlayer * >(this) );
	}

	extern Color g_ColorSurvivor;
	extern Color g_ColorZombie;
	if ( IsASurvivorTeam( GetTeamNumber() ) )
		return g_ColorSurvivor;

	return g_ColorZombie;
}


//--------------------------------------------------------------------------------------------------------
float C_TransitioningPlayer::OverrideBlinkWeight( float weight ) const
{
	return 1.0f;	// hold eyes shut
}


//--------------------------------------------------------------------------------------------------------
void C_TransitioningPlayer::ClientThink( void )
{
	BaseClass::ClientThink();

	Vector forward;
	AngleVectors( GetAbsAngles(), &forward );

	// Look straight forward so we can hold our eyes shut
	const float LookaroundVariation = 0.0f;
	const float LookaroundHeight = 70;
	m_viewtarget = GetAbsOrigin() + forward * 100.0f + Vector( RandomFloat( -LookaroundVariation, LookaroundVariation ), RandomFloat( -LookaroundVariation, LookaroundVariation ), LookaroundHeight );

	SetFlexWeight( m_blinkFlexController, 0 );

	if ( m_addonModels.Count() == 0 || RebuildAddonModels.GetBool() )
	{
		RemoveAddonModels();

		// create addon models

		if ( m_primaryWeaponID != WEAPON_NONE )
		{
			CreateAddonModel( m_primaryWeaponID );
		}

		if ( m_secondaryWeaponID != WEAPON_NONE )
		{
			CreateAddonModel( m_secondaryWeaponID );
		}

		if ( m_hasMolotov )
		{
			CreateAddonModel( WEAPON_MOLOTOV );
		}
		
		if ( m_hasGrenade )
		{
			CreateAddonModel( WEAPON_PIPE_BOMB );
		}
		
		if ( m_hasFirstAidKit )
		{
			CreateAddonModel( WEAPON_FIRST_AID_KIT );
		}
		
		if ( m_hasPainPills )
		{
			CreateAddonModel( WEAPON_PAIN_PILLS );
		}
	}

	const float MinLookaroundTime = 0.5f;
	const float MaxLookaroundTime = 1.5f;
	SetNextClientThink( gpGlobals->curtime + RandomFloat( MinLookaroundTime, MaxLookaroundTime ) );
}


//--------------------------------------------------------------------------------------------------------
void C_TransitioningPlayer::CreateAddonModel( CSWeaponID weaponID )
{
	CTerrorWeaponInfo *weaponInfo = CTerrorWeaponInfo::GetWeaponInfo( weaponID );
	if ( !weaponInfo )
	{
		Warning( "C_TransitioningPlayer::CreateAddonModel: Unable to get weapon info %d.\n", weaponID );
		return;
	}

	int iAttachment = LookupAttachment( weaponInfo->GetAddonAttachmentName() );
	if ( iAttachment <= 0 )
	{
		return;
	}

	C_BreakableProp *pEnt = new C_AddonProp;

	if ( weaponInfo->m_szAddonModel[0] == 0 )
	{
		pEnt->InitializeAsClientEntity( weaponInfo->szWorldModel, false );
	}
	else
	{
		pEnt->InitializeAsClientEntity( weaponInfo->m_szAddonModel, false );
	}

	pEnt->SetDistanceFade( 400, 500 ); 
	pEnt->SetParent( this, iAttachment );
	pEnt->SetLocalOrigin( Vector( 0, 0, 0 ) );
	pEnt->SetLocalAngles( QAngle( 0, 0, 0 ) );
	
	m_addonModels.AddToTail( pEnt );
}


//--------------------------------------------------------------------------------------------------------
void C_TransitioningPlayer::RemoveAddonModels( void )
{
	for ( int i=0; i<m_addonModels.Count(); ++i )
	{
		C_BaseEntity *addon = m_addonModels[i];
		if ( addon != NULL )
		{
			addon->Remove();
		}
	}
	m_addonModels.RemoveAll();
}


//----------------------------------------------------------------------------------------------------
void C_TransitioningPlayer::OnSetDormant( bool bDormant )
{
	if ( bDormant )
	{
		RemoveAddonModels();
	}
}


//----------------------------------------------------------------------------------------------------
