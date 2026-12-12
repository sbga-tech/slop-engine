// GasCan.cpp
// Copyright (c) 2008 Valve Corporation.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
#endif
#include "weapons/gascan.h"
#include "igameevents.h"
#ifdef GAME_DLL
#include "effects/inferno.h"
#include "props_shared.h"
#include "props.h"
#include "soundent.h"
#include "eventqueue.h"
#include "terrorgamerules.h"
#include "entityflame.h"
#include "director_scavenge.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar gas_can_use_duration( "gas_can_use_duration", "2", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar gascan_use_range( "gascan_use_range", "65", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar gascan_use_tolerance( "gascan_use_tolerance", "0.1", FCVAR_CHEAT | FCVAR_REPLICATED );
ConVar gascan_spit_time( "gascan_spit_time", "2.9", FCVAR_CHEAT | FCVAR_REPLICATED, "Gascans can survive this long in spit before they ignite." );

#ifdef GAME_DLL
ConVar gascan_throw_force( "gascan_throw_force", "32", FCVAR_CHEAT );
#endif

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_ALIASED( GasCan, DT_GasCan )

BEGIN_NETWORK_TABLE( CGasCan, DT_GasCan )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CGasCan )
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( weapon_gascan, CGasCan );
PRECACHE_WEAPON_REGISTER( weapon_gascan );

acttable_t CGasCan::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_GASCAN,					false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_GASCAN,				false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_GASCAN,				false },
	{ ACT_WALK,								ACT_WALK_GASCAN,					false },
	{ ACT_RUN,								ACT_RUN_GASCAN,						false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_GASCAN,			false },
	{ ACT_WALK_INJURED,						ACT_WALK_GASCAN,					false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_GASCAN,				false },
	{ ACT_IDLE_CALM,						ACT_IDLE_CALM_GASCAN,				false },
	{ ACT_WALK_CALM,						ACT_WALK_GASCAN,					false },
	{ ACT_RUN_CALM,							ACT_RUN_GASCAN,						false },
	{ ACT_JUMP,								ACT_JUMP_GASCAN,					false },
};

IMPLEMENT_ACTTABLE( CGasCan );

#ifdef GAME_DLL

BEGIN_DATADESC( CGasCan )
	DEFINE_OUTPUT( m_OnKilled, "OnKilled" ),
	DEFINE_THINKFUNC( ClearDetonateTimer ),

	DEFINE_FIELD( m_bVulnerableToSpit, FIELD_BOOLEAN ),
END_DATADESC()

extern ConVar scavenge_item_respawn_delay;
ConVar scavenge_cluster_remove_on_pour( "scavenge_cluster_remove_on_pour", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );

#define CLEAR_DETONATE_CONTEXT "CLEAR_DETONATE_CONTEXT"

//--------------------------------------------------------------------------------------------------------
void CGasCan::Spawn( void )
{
	BaseClass::Spawn();

	// HACK: This should use the prop data settings
	m_takedamage = DAMAGE_YES;
	SetHealth( 20 );
	m_bHasBeenPickedUp = false;
	m_flDetonateTime = 0;

	m_flSpawnTime = gpGlobals->curtime;
}

//--------------------------------------------------------------------------------------------------------
const char *CGasCan::GetPropName( void ) const
{
	return "models/props_junk/gascan001a.mdl";
}

//--------------------------------------------------------------------------------------------------------
static int GetNumCansToWin( void )
{
	// by default, we need enough cans to reach the scavenge goal
	int nSurvivorScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR );
	int nToWin = TerrorGameRules()->GetScavengeItemsGoal() - nSurvivorScore;
	if ( CTerrorGameRules::IsScavengeMode() && TerrorGameRules()->InSecondHalfOfRound() )
	{
		// second team in survival mode needs to beat the other team's score
		int nZombieScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_ZOMBIE );
		nToWin = nZombieScore - nSurvivorScore + 1;
	}
	return nToWin;
}

//--------------------------------------------------------------------------------------------------------
void CGasCan::Equip( CBaseCombatCharacter *pOwner )
{
	CBaseEntity *pSpawner = GetSpawner();
	if ( pSpawner )
	{
 		variant_t emptyVariant;
 		pSpawner->FireNamedOutput( "OnItemPickedUp", emptyVariant, NULL, NULL );

		if ( !scavenge_cluster_remove_on_pour.GetBool() )
		{
			TheDirector->GetScavengeMode()->ClearScavengeItem( pSpawner );
		}

		CTerrorPlayer *pPlayer = ToTerrorPlayer( pOwner );
		if ( pPlayer )
		{
			pPlayer->SpeakIfAllowed( "PlayerEquippedScavengeItem", SPEECH_PRIORITY_NORMAL );
		}
	}

	m_bHasBeenPickedUp = true;
	m_flLastNoiseTime = 0.f;
	GlowProp()->SetGlowColorOverride( Color( 255, 128, 0 ) );		// change glow color to indicate gascan can be damaged by spitters
	ClearDetonateTimer();

	BaseClass::Equip( pOwner );
}

//-----------------------------------------------------------------------------
void CGasCan::Ignite( float flFlameLifetime, bool bNPCOnly, float flSize, bool bCalledByLevelDesigner )
{
	if( IsOnFire() )
		return;

	BaseClass::Ignite( flFlameLifetime, bNPCOnly, flSize, bCalledByLevelDesigner );

	if ( g_pGameRules->ShouldBurningPropsEmitLight() )
	{
		GetEffectEntity()->AddEffects( EF_DIMLIGHT );
	}

	// Frighten AIs, just in case this is an exploding thing.
	CSoundEnt::InsertSound( SOUND_DANGER, GetAbsOrigin(), 128.0f, 1.0f, this, SOUNDENT_CHANNEL_REPEATED_DANGER );
}

//--------------------------------------------------------------------------------------------------------
int CGasCan::OnTakeDamage( const CTakeDamageInfo &inputInfo )
{
	// TODO: Find a way to get these kinds of properties from the global prop data
	CTakeDamageInfo info = inputInfo;
	int iDmgType = info.GetDamageType();

	if ( iDmgType & DMG_SPITTER_ACID )
	{
		if ( !m_bHasBeenPickedUp )			// don't take damage if we haven't been picked up yet
		{
			return 0;
		}
		else
		{
			if ( m_flDetonateTime == 0 )					// if we haven't set the detonate timer yet, then start it
			{
				m_flDetonateTime = gpGlobals->curtime + gascan_spit_time.GetFloat();
				GlowProp()->SetFlashing( true );

				// cancel detonation in 1 second.  This time will be pushed forward each time the can takes
				// spit damage, so detonate timer will tick all the while it is in the spit.
				SetContextThink( &CGasCan::ClearDetonateTimer, gpGlobals->curtime + 1.0f, CLEAR_DETONATE_CONTEXT );
			}
			else if ( gpGlobals->curtime > m_flDetonateTime )		// instantly ignite on damage after the detonate time is reached
			{
				info.SetDamage( GetHealth() + 1.0f );
			}
			else
			{
				SetContextThink( &CGasCan::ClearDetonateTimer, gpGlobals->curtime + 1.0f, CLEAR_DETONATE_CONTEXT );
				return 0;
			}
		}
	}

	// don't take club damage
	if ( iDmgType == DMG_CLUB )
	{
		info.SetDamage( 0 );
	}

	// Don't take damage from boomer explosions
	if( iDmgType == DMG_BOOMER_BLAST )
	{
		info.SetDamage( 0 );

		// Don't take blast forces if the can hasn't been picked up yet
		if ( !m_bHasBeenPickedUp )
			return 0;
	}

	if( info.GetAttacker() != NULL )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( info.GetAttacker() );
		if( pPlayer != NULL && pPlayer->IsBot() )
		{
			// A bot shot this!
			info.SetDamage( 0 );
		}
	}

	if( iDmgType & DMG_BURN )
	{
		// don't let burning infected ignite gascans
		CEntityFlame *pFlame = dynamic_cast<CEntityFlame*>( info.GetInflictor() );
		if ( pFlame && pFlame->GetParent() && pFlame->GetParent()->IsPlayer() )
		{
			CTerrorPlayer *pBurningPlayer = ToTerrorPlayer( pFlame->GetParent() );
			if ( pBurningPlayer->GetTeamNumber() == TEAM_ZOMBIE )
				return 0;
		}

		// Ignore fire damage from other flames if I'm already on fire.
		// (i.e., only let the flames attached to me damage me)
		if ( IsOnFire() && !(iDmgType & DMG_DIRECT) )
			return 0;

		// FIXME: Need better logic specific to scavenge mode
		static int nImmuneTime = 0.f;
		float flLifeTime = gpGlobals->curtime - m_flSpawnTime;
		if ( flLifeTime < 0.5f )
		{
			// Most likely spawned into fire - add some immunity time
			nImmuneTime = scavenge_item_respawn_delay.GetInt();
			return 0;
		}

		if ( m_flSpawnTime + nImmuneTime > gpGlobals->curtime )
			return 0;

		if ( info.GetDamage() < m_iHealth )
		{
			// Ignite if burned, and flammable (the Ignite() function takes care of all of this).
			Ignite( random->RandomFloat( 10, 15 ), false );
		}
	}

	return BaseClass::OnTakeDamage( info );
}

//--------------------------------------------------------------------------------------------------------
void CGasCan::Event_Killed( const CTakeDamageInfo &info )
{
#ifdef GAME_DLL
	return Named::CGasCan_Event_Killed.Invoke( [&]() -> void
	{
#endif
	// find the ground and surface normal
	trace_t tr;
	UTIL_TraceLine( GetAbsOrigin() + Vector( 0, 0, 10 ), GetAbsOrigin() + Vector( 0, 0, -999999.9f ), MASK_DEFAULTPLAYERSOLID_BRUSHONLY, this, COLLISION_GROUP_NONE, &tr );

	if ( !(tr.surface.flags & SURF_SKY) )
	{
		CInferno *inferno = (CInferno *)CBaseEntity::Create( "inferno", tr.endpos, QAngle( 0, 0, 0 ), info.GetInflictor() );
		inferno->StartBurning( tr.endpos, tr.plane.normal, vec3_origin );
	}

	if( info.GetAttacker() != NULL )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( info.GetAttacker() );
		if( pPlayer != NULL && !pPlayer->IsBot() )
		{
			int iDmgType = info.GetDamageType();
			if ( (iDmgType & DMG_BULLET) || (iDmgType & DMG_BUCKSHOT) )
			{
				// someone shot the can!
				pPlayer->SpeakIfAllowed( "PlayerShotGasCan", SPEECH_PRIORITY_NORMAL, CFmtStr( "ToWin:%d", GetNumCansToWin() ) );
			}
		}
	}

	m_OnKilled.FireOutput( this, this, 0 );

	CBaseEntity *pSpawner = GetSpawner();
	if ( pSpawner )
	{
		variant_t value;
		g_EventQueue.AddEvent( pSpawner, "SpawnItem", value, scavenge_item_respawn_delay.GetFloat(), this, this );
	}

	if ( CTerrorGameRules::IsScavengeMode() && info.GetAttacker() && info.GetAttacker()->IsPlayer() )
	{
		((CTerrorPlayer*)info.GetAttacker())->SendGasCanDestroyMessage();
		IGameEvent * event = gameeventmanager->CreateEvent( "scavenge_gas_can_destroyed" );
		if ( event )
		{
			event->SetInt( "userid", ((CTerrorPlayer*)info.GetAttacker())->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
	
	CTerrorPlayer* pTerrorOwner = ToTerrorPlayer( GetOwnerEntity() );
	if ( pTerrorOwner )
	{
		if ( pTerrorOwner->IsPerformingAction() && pTerrorOwner->GetCurrentUseAction() == USE_ACTION_GAS_CAN )
		{
			pTerrorOwner->StopUseActions();
		}
	}

	BaseClass::Event_Killed( info );
#ifdef GAME_DLL
	}, this, info );
#endif
}

//--------------------------------------------------------------------------------------------------
void CGasCan::ItemPostFrame( void )
{
	if ( CTerrorGameRules::IsScavengeMode() )
	{
		float flElapsedTime = gpGlobals->curtime - m_flLastNoiseTime;
		if ( flElapsedTime > 1.f )
		{
			CTerrorPlayer *player = GetPlayerOwner();
			if ( player )
			{
				player->CreateNoise( 135.f );
			}
			m_flLastNoiseTime = gpGlobals->curtime;
		}
	}

	BaseClass::ItemPostFrame();
}

//--------------------------------------------------------------------------------------------------
TerrorPlayerUseAction CGasCan::GetUseAction( void ) const
{
	return USE_ACTION_GAS_CAN;
}

//--------------------------------------------------------------------------------------------------
bool CGasCan::ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState )
{
	bool bShouldContinue = BaseClass::ShouldContinueAction( player, target, iButtonState );
	if ( !bShouldContinue )
	{
		player->SpeakIfAllowed( "PlayerPourCancelled", SPEECH_PRIORITY_NORMAL );
	}

	return bShouldContinue;
}

//--------------------------------------------------------------------------------------------------
void CGasCan::OnStopAction( CTerrorPlayer *player )
{
	BaseClass::OnStopAction( player );

	player->DoAnimationEvent( PLAYERANIMEVENT_USE_GAS_CAN_END );
	player->StopSound( "Player.UsingGasCan" );
	player->EmitSound( "Player.UsingGasCanStop" );
}

//--------------------------------------------------------------------------------------------------
void CGasCan::OnActionComplete( CTerrorPlayer *player, CBaseEntity *target )
{
#ifdef GAME_DLL
	return Named::CGasCan_OnActionComplete.Invoke( [&]() -> void
	{
#endif
	if ( scavenge_cluster_remove_on_pour.GetBool() )
	{
		CBaseEntity *pSpawner = GetSpawner();
		if ( pSpawner )
		{
			TheDirector->GetScavengeMode()->ClearScavengeItem( pSpawner );
		}
	}

	BaseClass::OnActionComplete( player, target );

	// This counts as a "point" for the survivor team.
	TheDirector->IncrementScavengeTeamScore( TEAM_SURVIVOR, player );

	int nSurvivorScore = TerrorGameRules()->GetScavengeTeamScore( TEAM_SURVIVOR );
	player->SpeakIfAllowed( "PlayerPourFinished", SPEECH_PRIORITY_NORMAL, CFmtStr( "Score:%d,ToWin:%d", nSurvivorScore, GetNumCansToWin() ) );

	IGameEvent *event = gameeventmanager->CreateEvent( "gascan_pour_completed" );
	if ( event )
	{
		event->SetInt( "userid", player->GetUserID() );
		gameeventmanager->FireEvent( event );
	}
#ifdef GAME_DLL
	}, this, player, target );
#endif
}

//--------------------------------------------------------------------------------------------------
bool CGasCan::DropCarriedProp( bool bThrow )
{
	if ( m_bUseTargetOccupied )
	{
		// the use target was busy, so we don't want to throw the gas can as a result
		m_bUseTargetOccupied = false;
		return false;
	}

	CTerrorPlayer* pTerrorOwner  = ToTerrorPlayer( GetOwnerEntity() );
	if ( pTerrorOwner && (pTerrorOwner->IsDominatedBySpecialInfected() || m_holsterForcedBy.Get()) )
	{
		CTerrorPlayer* pAttacker = pTerrorOwner->GetSpecialInfectedDominatingMe();
		if ( !pAttacker )
		{
			pAttacker = ToTerrorPlayer( m_holsterForcedBy.Get() );
		}
		IGameEvent * event = gameeventmanager->CreateEvent( "gas_can_forced_drop" );
		if ( event && pAttacker )
		{
			event->SetInt( "userid", pAttacker->GetUserID() );
			event->SetInt( "victim", pTerrorOwner->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	return BaseClass::DropCarriedProp( bThrow );
}

//--------------------------------------------------------------------------------------------------
float CGasCan::GetWeaponThrowForce( void ) const
{
	return gascan_throw_force.GetFloat();
}

//--------------------------------------------------------------------------------------------------------
void CGasCan::ClearDetonateTimer( void )
{
	m_flDetonateTime = 0.0f;
	GlowProp()->SetFlashing( false );
}

//--------------------------------------------------------------------------------------------------------

void CGasCan::SetSpawner( CBaseEntity *pSpawner )
{
	BaseClass::SetSpawner( pSpawner );

	// gascans created from a spawner are either from scavenge mode, or the atrium finale
	// and so should be vulnerable to spitter acid
	if ( pSpawner )
	{
		m_bVulnerableToSpit = true;
		m_nSkin = 1;					// gascans use an alternate skin so players know it is vulnerable to spit
	}
}

#endif	// GAME_DLL

//--------------------------------------------------------------------------------------------------
CBaseEntity *CGasCan::GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType )
{
	return FindPropUseTarget( pOwner, gascan_use_range.GetFloat(), gascan_use_tolerance.GetFloat(), FCAP_PROP_USE_GASCAN );
}

//--------------------------------------------------------------------------------------------------
bool CGasCan::ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target )
{
#ifdef GAME_DLL
	return Named::CGasCan_ShouldStartAction.Invoke( [&]() -> bool
	{
#endif
	// If we didn't find a point_prop_use_target, we won't have come this far
	if ( target )
	{
		CPointPropUseTarget *pUseTarget = assert_cast< CPointPropUseTarget* >( target );
		if ( pUseTarget && !pUseTarget->CanUse() && pUseTarget->GetUseActionOwner() != this )
		{
			// Fire of a gameinstructor message explaining only one user at a time.
			IGameEvent *event = gameeventmanager->CreateEvent( "gascan_pour_blocked" );
			if ( event )
			{
				event->SetInt( "userid", player->GetUserID() );
				gameeventmanager->FireEvent( event );
			}

			m_bUseTargetOccupied = true;
			return false;
		}
	}

	// If someone is performing an action on us, we cannot start our action
	if ( player->GetCurrentUseAction() != USE_ACTION_NONE )
	{
		m_bUseTargetOccupied = true;	// so that we don't throw the can
		return false;
	}

	return BaseClass::ShouldStartAction( actionType, player, target );
#ifdef GAME_DLL
	}, this, actionType, player, target );
#endif
}

//--------------------------------------------------------------------------------------------------
bool CGasCan::StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType )
{
	// Gas cans can only be used with primary attack
	if ( actionType == PERFORM_ACTION_ON_OTHER )
		return false;

	return BaseClass::StartAction( actionType, triggerType );
}

//--------------------------------------------------------------------------------------------------
void CGasCan::OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration )
{
#ifdef GAME_DLL
	player->EmitSound( "Player.UsingGasCan" );
	player->SpeakIfAllowed( "PlayerPourStarted", SPEECH_PRIORITY_NORMAL );
#endif
	
	BaseClass::OnStartAction( actionType, player, target, flActionDuration );
}

//--------------------------------------------------------------------------------------------------
float CGasCan::GetActionDuration( void )
{
	return gas_can_use_duration.GetFloat();
}

//--------------------------------------------------------------------------------------------------------
Activity CGasCan::TranslateViewmodelActivity( Activity vmActivity ) const
{
	switch ( vmActivity )
	{
	case ACT_VM_IDLE:
		return ACT_VM_IDLE_GASCAN;
	case ACT_VM_DEPLOY:
		return ACT_VM_DEPLOY_GASCAN;
	case ACT_VM_PULLPIN:
		return ACT_VM_PULLPIN_GASCAN;
	case ACT_VM_THROW:
		return ACT_VM_THROW_GASCAN;
	case ACT_VM_MELEE:
		return ACT_VM_MELEE_GASCAN;
	}

	return BaseClass::TranslateViewmodelActivity( vmActivity );
}

//--------------------------------------------------------------------------------------------------------
Activity CGasCan::GetDeployActivity( void )
{
	return ACT_VM_DEPLOY_GASCAN;
}

//--------------------------------------------------------------------------------------------------------

void CGasCan::SetViewModel()
{
	BaseClass::SetViewModel();

	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( pOwner == NULL )
		return;

	CBaseViewModel *pViewModel = pOwner->GetViewModel( m_nViewModelIndex );
	if ( pViewModel )
	{
#ifdef GAME_DLL
		pViewModel->m_nSkin = m_nSkin;
#else
		pViewModel->SetSkin( m_nSkin );
#endif
	}
}
//--------------------------------------------------------------------------------------------------------