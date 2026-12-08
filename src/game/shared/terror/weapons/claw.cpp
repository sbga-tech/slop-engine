// Claw.cpp
// Implementation of the player attacker Claw for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapons/claw.h"
#include "cs_gamerules.h"
#include "terror/terrorshared.h"
#include "terrorgamerules.h"
#include "effect_dispatch_data.h"
#include "abilities/baseability.h"

#if defined( CLIENT_DLL )

	#include "c_cs_player.h"
	#include "c_te_effect_dispatch.h"
	#include "hud/terrorcrosshair.h"
	#include "c_rumble.h"
	#include "rumble_shared.h"
#else
	#include "cs_player.h"
	#include "te_effect_dispatch.h"
	#include "ilagcompensationmanager.h"

	#include "terror.h"
	#include "director.h"
	#include "doors.h"
	#include "basepropdoor.h"

	ConVar ZombieAttackMovementPenalty( "z_attack_movement_penalty", "0.5" );	

#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar ClawSwingInterval( "claw_swing_interval", "1", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ClawSwingMissInterval( "claw_swing_miss_interval", "0.5", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ClawSwingDuration( "claw_swing_duration", "0.2", FCVAR_CHEAT | FCVAR_REPLICATED );	
ConVar ClawRange( "claw_range", "52", FCVAR_CHEAT | FCVAR_REPLICATED, "Range of the Claw weapon" );	
ConVar ClawRangeDown( "claw_range_down", "70", FCVAR_CHEAT | FCVAR_REPLICATED, "Range of the Claw weapon when looking straight down, so it can reach your feet from your eyes." );	
ConVar ClawForce( "claw_force", "240", FCVAR_CHEAT | FCVAR_REPLICATED, "Force with witch the claw shoves other zombies away" );	

IMPLEMENT_NETWORKCLASS_ALIASED( Claw, DT_WeaponClaw )

BEGIN_NETWORK_TABLE( CClaw, DT_WeaponClaw )
END_NETWORK_TABLE()

BEGIN_PREDICTION_DATA( CClaw )
END_PREDICTION_DATA()

#ifndef CLIENT_DLL
	BEGIN_DATADESC( CClaw )
	END_DATADESC()
#endif


//--------------------------------------------------------------------------------------------------
CClaw::CClaw()
{
}


//--------------------------------------------------------------------------------------------------
void CClaw::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Claw.Swing" );
	PrecacheScriptSound( "Claw.Hit" );
	PrecacheScriptSound( "Claw.HitFlesh" );

	PrecacheScriptSound( "Claw.Swing" );
	PrecacheScriptSound( "Claw.Hit" );
	PrecacheScriptSound( "Claw.HitFlesh" );

	PrecacheEffect( "KnifeSlash" );
}


//--------------------------------------------------------------------------------------------------
void CClaw::Spawn( void )
{
	if ( IsPrecacheAllowed() )
	{
		Precache();
	}

	m_iClip1 = -1;
	BaseClass::Spawn();
}


//--------------------------------------------------------------------------------------------------------
void CClaw::OnPrimaryAttack( void )
{
	CTerrorPlayer *owner = GetPlayerOwner();
	if ( !owner )
		return;

	if ( owner->GetRunTopSpeed() < 10 )
	{
		// We're being held in place for a vomit, cough, etc.  Don't attack at the same time.
		return;
	}

	IGameEvent * event = gameeventmanager->CreateEvent( "weapon_fire" );
	if( event )
	{
		event->SetInt( "userid", owner->GetUserID() );

		const char *weaponName = STRING( m_iClassname );

		if ( weaponName )
		{
			if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
			{
				weaponName += 7;
			}
			event->SetString( "weapon", weaponName );
		}

		event->SetInt( "weaponid", GetWeaponID() );

#ifndef CLIENT_DLL
		gameeventmanager->FireEvent( event );
#else
		gameeventmanager->FireEventClientSide( event );
#endif
	}

	float attackRange = ClawRange.GetFloat();
	Vector eyeForward;
	QAngle eyeAngles = GetOwner()->EyeAngles();
	AngleVectors(eyeAngles, &eyeForward);
	Vector straightDown(0,0,-1);
	float dot = DotProduct(eyeForward, straightDown);
	if( dot > 0.95f )
	{
		attackRange = ClawRangeDown.GetFloat();
	}

	TrySwing( ClawSwingInterval.GetFloat(), ClawSwingDuration.GetFloat(), attackRange );
}

//--------------------------------------------------------------------------------------------------
void CClaw::OnSwingStart( void )
{
	CCSPlayer *player = GetPlayerOwner();
	if (player == NULL)
		return;

	// player "shoot" animation
	SendWeaponAnim( ACT_VM_PRIMARYATTACK );

	player->DoAnimationEvent( PLAYERANIMEVENT_MELEE );

#ifndef CLIENT_DLL
	player->EmitSound( "Claw.Swing" );
#else
	RumbleEffect( XBX_GetActiveUserId(), RUMBLE_CROWBAR_SWING, 0, RUMBLE_FLAG_RESTART );
#endif
}

//--------------------------------------------------------------------------------------------------
void CClaw::PrimaryAttack( void )
{
}

//--------------------------------------------------------------------------------------------------
void CClaw::SecondaryAttack( void )
{
	OnPrimaryAttack();
}

//--------------------------------------------------------------------------------------------------
/**
 * Called when no buttons are pressed
 */
void CClaw::WeaponIdle( void )
{
}

//--------------------------------------------------------------------------------------------------
void CClaw::OnSwingEnd( bool hitAnything )
{
	if ( !hitAnything )
	{
		// let us swing again faster if we missed
		float missSpeedup = ClawSwingInterval.GetFloat() - ClawSwingMissInterval.GetFloat();
		StartAttackTimer( GetAttackTimer().GetRemainingTime() - missSpeedup );
	}
}


//--------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
float CClaw::GetPlayerDamage( CTerrorPlayer *struck ) const
{
	Assert( 0 );
	return 0.0f;
}

//--------------------------------------------------------------------------------------------------
void CClaw::OnPlayerHit( CTerrorPlayer *struck )
{
	CTerrorPlayer *attacker = GetPlayerOwner();
	
	// Play impact sounds for both victim and attacker
	if ( attacker->IsA( ZOMBIE_CHARGER ) )
	{
		attacker->EmitSound( "ChargerZombie.Smash" );
		struck->EmitSound( "ChargerZombie.Smash" );
	}
	else
	{
		attacker->EmitSound( "Claw.HitFlesh" );
		struck->EmitSound( "Claw.HitFlesh" );
	}

	if ( struck->IsOnASurvivorTeam() )
	{
		attacker->OnHitSurvivorWithClaw( struck->GetCharacter() );
	}
}
#endif


//--------------------------------------------------------------------------------------------------
Vector CClaw::GetPushDirection( CBaseEntity *struck, Vector swingVector )
{
	return swingVector;
}

//--------------------------------------------------------------------------------------------------
/**
 * Deals damage and plays hit effects
 */
bool CClaw::OnHit( trace_t &trace, const Vector &swingVector, bool firstTime )
{
	CTerrorPlayer *attacker = GetPlayerOwner();
	if (attacker == NULL)
		return false;

	if ( attacker->IsGhost() )
		return false;

	CBaseEntity *struck = trace.m_pEnt;
	if ( !struck )
		return false;

#ifdef GAME_DLL
	if ( firstTime )
	{
		CTerrorPlayer *struckPlayer = ToTerrorPlayer(struck);
		CBaseCombatCharacter *pStruckCombatChar = struck->MyCombatCharacterPointer();

		float damage = 0.0f;

		// pound on doors
		if (FClassnameIs( struck, "func_door*" ) || FClassnameIs( struck, "prop_door*" ))
		{
			CBaseDoor *door = dynamic_cast< CBaseDoor * >(struck);
			if ( door )
			{
				if ( !door->m_bLocked )
				{
					// +use unlocked doors instead
					door->Use( attacker, attacker, USE_TOGGLE, 0.0f );
					return false;
				}
			}
			else
			{
				CBasePropDoor *propDoor = dynamic_cast< CBasePropDoor * >(struck);
				if ( propDoor )
				{
					bool isInCheckpoint = ( attacker->GetLastKnownArea() && attacker->GetLastKnownArea()->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) );
					if ( !isInCheckpoint && propDoor->IsCheckpointDoor() && ( propDoor->IsDoorLocked() || !propDoor->IsUsableByTeam( TEAM_ZOMBIE ) ) )
					{
						// zombies can't open checkpoint doors before survivors use the checkpoint
						IGameEvent * event = gameeventmanager->CreateEvent( "hit_safe_room" );
						if( event )
						{
							event->SetInt( "userid", attacker->GetUserID() );
							gameeventmanager->FireEvent( event );
						}
						propDoor->OnInfectedAttack();
						return false;
					}

					propDoor->OnInfectedAttack();
				}
			}

			// pound on the door
			// specials do alot more damage to doors than the common horde
			damage = 5.0f * ZombieDoorPoundDamage.GetFloat();
		}	
		else if ( struckPlayer )
		{
			if ( struckPlayer->IsOnASurvivorTeam() && struckPlayer->IsIncapacitated() && attacker->GetClass() == ZOMBIE_TANK )
			{
				// Hulks can't damage survivors
				return false;
			}
			if ( struckPlayer->GetTeamNumber() == TEAM_ZOMBIE  &&  struckPlayer->GetClass() == ZOMBIE_WITCH  &&  attacker->GetClass() == ZOMBIE_TANK )
			{
				// Hulks can't damage witches
				return false;
			}

			damage = GetPlayerDamage( struckPlayer );

			// attacking slows PC zombies
			attacker->m_flVelocityModifier = ZombieAttackMovementPenalty.GetFloat();

			OnPlayerHit( struckPlayer );

			if ( struckPlayer->GetTeamNumber() == TEAM_ZOMBIE && struckPlayer->GetClass() != ZOMBIE_TANK )
			{
				Vector forward;
				attacker->EyeVectors( &forward );
				forward.NormalizeInPlace();
				Vector push = Vector( forward.x, forward.y, MAX( forward.z, 0.1f ) );
				Vector damageForce = ClawForce.GetFloat() * push;
				struckPlayer->SetShoveForce( damageForce );
			}
			else
			{
				// Tell the attacker about this hit so he can splash blood on himself
				CRecipientFilter filter;
				filter.MakeReliable();
				filter.AddRecipient( attacker );
				UserMessageBegin( filter, "Splatter" );
					WRITE_BYTE( 1 );
				MessageEnd();
			}
		}
		else if ( pStruckCombatChar && pStruckCombatChar->GetClass() == ZOMBIE_NORMAL && pStruckCombatChar->GetGender() != GENDER_JIMMY )
		{
			// one shot kill commons.  Jimmy Gibbs is no ordinary common, though.
			damage = pStruckCombatChar->GetHealth();
			attacker->EmitSound( "Claw.HitFlesh" );
		}
		else
		{
			// when hitting breakables, etc
			if (FClassnameIs( struck, "finale_trigger" )||FClassnameIs( struck, "trigger_finale" ))
			{
				if ( attacker->IsA( ZOMBIE_TANK ) )
				{
					damage = GetPlayerDamage( NULL );	// hulk damage to finale trigger
				}
				else
				{
					damage = TheDirector->GetZombieAttackDamage( struckPlayer );	// normal damage to finale trigger
				}
			}
			else
			{
				damage = TheDirector->GetZombieBreakableDamage();
			}
			attacker->EmitSound( "Claw.Hit" );
		}

		// inflict the damage
		if ( damage >= 1 )
		{
			Vector pushVector = GetPushDirection(struck, swingVector);

			CTakeDamageInfo damageInfo( attacker, attacker, damage, DMG_CLUB );
			CalculateMeleeDamageForce( &damageInfo, pushVector, attacker->Weapon_ShootPosition() );

			// values copied from survivor melee shove
			const float MaxShovedMass = 400;
			if ( struck->VPhysicsGetNonShadowMass() > MaxShovedMass )
			{
				damageInfo.ScaleDamageForce( 0.0f );
				damageInfo.AddDamageType( DMG_PREVENT_PHYSICS_FORCE );
			}

			ClearMultiDamage();
			struck->DispatchTraceAttack( damageInfo, swingVector, &trace ); 
			ApplyMultiDamage();
		}
	}
#endif

	if ( trace.surface.surfaceProps <= 0 || trace.surface.surfaceProps > 255 )
		return false;

	CEffectData data;
	data.m_vOrigin = trace.endpos;
	data.m_vStart = trace.startpos;
	data.m_nSurfaceProp = trace.surface.surfaceProps;
	data.m_nDamageType = DMG_SLASH;
	data.m_nHitBox = trace.hitbox;
#ifdef GAME_DLL
	data.m_nEntIndex = trace.m_pEnt->entindex();
#else
	data.m_hEntity = trace.m_pEnt;
#endif

#ifdef CLIENT_DLL
	if ( struck->GetTeamNumber() == TEAM_SURVIVOR )
	{
		RumbleEffect( XBX_GetActiveUserId(), RUMBLE_L4D_SPECIAL_CLAW_HIT, 0, RUMBLE_FLAG_RESTART );
	}
#endif

	CPASFilter filter( data.m_vOrigin );

	data.m_vAngles = attacker->GetAbsAngles();
	data.m_fFlags = 0x1;	//IMPACT_NODECAL;
	DispatchEffect( filter, 0.0, "KnifeSlash", data );

	return false;
}

#ifdef CLIENT_DLL
//--------------------------------------------------------------------------------------------------
void CClaw::DrawCrosshair()
{
	CHudTerrorCrosshair *pCrosshair = GetHudCrosshair();
	if ( pCrosshair )
	{
		pCrosshair->SetCrosshairMode( CHudTerrorCrosshair::L4D_CROSSHAIR_ZOMBIE );
	}
}
#endif

