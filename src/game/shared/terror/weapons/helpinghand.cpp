//========= Copyright © 2005-2008, Valve Corporation, All rights reserved. ============//
// HelpingHand.cpp
// Helping Hand functionality for TerrorWeapons

#include "cbase.h"
#include "weapons/terrorweapon.h"
#include "cs_gamerules.h"
#include "terrorshared.h"
#include "effect_dispatch_data.h"
#include "in_buttons.h"
#include "tier0/vprof.h"
#include "keyvalues.h"
#include "effect_dispatch_data.h"
#include "datacache/imdlcache.h"
#include "bot/shared_util.h"
#include "abilities/tongue.h"
#include "sharedfunctorutils.h"
#include "ammodef.h"
#include "prophealthcabinet.h"

// Disable the old system that allowed firing your weapon to pick things up (with the exception of players)
ConVar allow_weapon_fire_to_use( "allow_weapon_fire_to_use", "0", FCVAR_CHEAT|FCVAR_REPLICATED );

#if defined( CLIENT_DLL )

	#include "clientterrorplayer.h"
	#include "debugoverlay_shared.h"
	#include "clientfunctorutils.h"
	#include "clientitemweaponspawn.h"
	#include "prediction.h"

#else

	#include "terrorplayer.h"
	#include "nextbotinterface.h"
	#include "nextbotbodyinterface.h"
	#include "functorutils.h"
	#include "zombiebot/infected/infected.h"
	#include "zombiebot/witch/witch.h"

	#include "abilities/baseability.h"
	#include "director.h"
	#include "doors.h"
	#include "itemweaponspawn.h"
	#include "buttons.h"

	#include "ilagcompensationmanager.h"
	#include "upgradeitems.h"

#endif // CLIENT_DLL

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

ConVar survivor_helping_hand_inhibit_duration( "survivor_helping_hand_inhibit_duration", "1", FCVAR_CHEAT | FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::SuppressHelpingHands( float duration /* = 0.0f */ )
{
	if ( duration <= 0.0f )
	{
		duration = survivor_helping_hand_inhibit_duration.GetFloat();
	}

	if ( !m_helpingHandSuppressionTimer.HasStarted() || m_helpingHandSuppressionTimer.GetRemainingTime() < duration )
	{
		m_helpingHandSuppressionTimer.Start( duration );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::HelpingHandPrimaryAttack( void )
{
	// Disallow this completely
	if ( allow_weapon_fire_to_use.GetBool() == false )
		return false;

	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
	{
		SetHelpingHandState( HELPING_HAND_INACTIVE );
		return false;
	}

	// Bots always +use directly, so don't let +attack do anything other than +attack
	if ( player->IsBot() )
	{
		return false;
	}

	if ( IsFirePreventedUntilButtonRelease() )
	{
		return true;
	}

	if ( m_helpingHandState != HELPING_HAND_INACTIVE )
	{
		// If we're carring a prop, primary attack should always throw it
		if ( GetWeaponType() == WEAPONTYPE_CARRIED_PROP )
			return false;

		CTerrorPlayer *targetPlayer = ToTerrorPlayer( m_helpingHandTarget.Get() );
		if ( targetPlayer && targetPlayer->IsOnASurvivorTeam() &&
			GetWeaponID() == WEAPON_FIRST_AID_KIT && !targetPlayer->IsIncapacitated() &&
			!( targetPlayer->IsActionBeingPerformedOnMe( USE_ACTION_HEALING ) || targetPlayer->IsPerformingActionOnSelf( USE_ACTION_HEALING ) ) &&
			targetPlayer->GetHealth() < 99 )
		{
			return false;	// let the helping hand's +attack fall through to the kit to do the heal
		}

		if ( IsHoldingFireButton() )
		{
			return true;
		}

		// Don't allow attack for a short period, so client doesn't mis-predict a shot
		m_flNextPrimaryAttack = m_flNextSecondaryAttack = gpGlobals->curtime + 0.5f;
		PreventFireUntilButtonReleased();

#ifdef GAME_DLL
		if ( targetPlayer )
		{
			targetPlayer->OnPlayerUse( player, player, USE_ON, 0.0f );
		}
		else
		{
			CBaseEntity *target = m_helpingHandTarget.Get();
			if ( target )
			{
				variant_t emptyVariant;
				target->AcceptInput( "Use", player, player, emptyVariant, USE_TOGGLE );
				player->OnUseEntity( target, USE_TOGGLE );
			}
		}
#endif
		return true;
	}

	if ( player->IsRevivingSomeone() )
	{
		return true;
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::HelpingHandSecondaryAttack( void )
{
	SetHelpingHandState( HELPING_HAND_INACTIVE );
	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::IsHelpingHandExtended( void ) const
{
	return m_helpingHandState != HELPING_HAND_INACTIVE;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorWeapon::CanExtendHelpingHand( void ) const
{
	return true;
}


//---------------------------------------------------------------------------//
// Determines the help target to determine if the helping hand should be shown
//---------------------------------------------------------------------------//
CBaseEntity *CTerrorWeapon::DetermineHelpTarget( )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player->IsOnASurvivorTeam() || player->IsIncapacitated() || player->IsRevivingSomeone() )
		return NULL;

	// This is an easy way to debug FindUseEntity *only* in helping hand code, since this is a common misprediction ugliness.
	extern bool g_DebugFindUseEntity;
	g_DebugFindUseEntity = true;
	CBaseEntity *usableEntity = player->FindUseEntity();
	g_DebugFindUseEntity = false;
	if ( !usableEntity )
		return NULL;

	if ( usableEntity->IsPlayer() )
	{
		CTerrorPlayer *usePlayer = ToTerrorPlayer( usableEntity );
		Assert( usePlayer );
		if ( usePlayer->IsHangingFromLedge() )
			return usePlayer;
		
		if ( usePlayer->IsOnASurvivorTeam() )
		{
			if ( usePlayer->IsIncapacitatedRevivable() && !usePlayer->IsBeingRevived() )
			{
				const float distance = 96.0f;
				Vector start, forward;
				player->EyePositionAndVectors( &start, &forward, NULL, NULL );

				int useableContents = MASK_SOLID_BRUSHONLY | MASK_OPAQUE_AND_NPCS | CONTENTS_IGNORE_NODRAW_OPAQUE;

				CTraceFilterSimpleListNoGhosts filter( COLLISION_GROUP_INTERACTIVE );
				filter.AddEntityToIgnore( player );

				trace_t trace;
				UTIL_TraceLine(start, start + forward * distance, useableContents, &filter, &trace );

				if ( trace.fraction > 0 && !trace.startsolid )
				{
					if ( usePlayer == trace.m_pEnt )
						return usePlayer;
				}
			}
		}

		return NULL;
	}

	CTerrorWeapon *weapon = ToTerrorWeapon(usableEntity);
	if ( weapon )
	{
		UseType useType = GetUseTypeForWeapon( player, weapon->GetWeaponID(), weapon->m_iClip1, weapon->GetExtraAmmoCount(), NULL, weapon->IsWeaponUpgraded() );
		if ( useType == USE_NORMAL || useType == USE_UPGRADE )
			return weapon;

		return NULL;
	}

	CWeaponSpawn *weaponSpawn = dynamic_cast< CWeaponSpawn * >(usableEntity);
	if ( weaponSpawn )
	{
		CSWeaponID weaponID = (CSWeaponID)weaponSpawn->GetWeaponID();
		int maxAmmo = -1;
		CCSWeaponInfo *info = GetWeaponInfo( weaponID );
		if ( info && GetAmmoDef() )
		{
			maxAmmo = GetAmmoDef()->MaxCarry( info->iAmmoType, player );
		}

		// We need to handle the case of upgrade packs who cannot give out another upgrade to this player
		if ( weaponID == WEAPON_NONE ) 
		{
			UseType useType = usableEntity->GetUseType( player );
			if ( useType == USE_NO_GLOW || useType == USE_DUPLICATE )
				return NULL;
		}

		UseType useType = GetUseTypeForWeapon( player, weaponID, -1, maxAmmo, NULL, false );
		if ( useType == USE_NORMAL || useType == USE_UPGRADE )
			return weaponSpawn;

		return NULL;
	}

	CPropHealthCabinet *cabinet = dynamic_cast< CPropHealthCabinet * >(usableEntity);
	if ( cabinet && ( cabinet->ObjectCaps() & FCAP_IMPULSE_USE) != 0 )
		return cabinet;

	if ( usableEntity->GetGlowEntity() && usableEntity->GetGlowEntity() != usableEntity )
		return usableEntity;

	if ( ( usableEntity->ObjectCaps() & FCAP_USE_HELPING_HAND ) != 0 )
		return usableEntity;

	return NULL;
}

//---------------------------------------------------------------------------//
void CTerrorWeapon::UpdateHelpingHand( void )
{
	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	bool updateTarget = true;
	if ( player && player->GetCurrentUserCommand() )
	{
		int nCmdNum = player->GetCurrentUserCommand()->command_number;
		int nUnique = entindex() + nCmdNum;
		// Only update every 1/2 second
		int nMod = ( nUnique % TIME_TO_TICKS( 0.5f ) );
		if ( nMod )
		{
			switch ( m_helpingHandState )
			{
			case HELPING_HAND_EXTENDING:
			case HELPING_HAND_EXTENDING_TO_INCAP:
				// gate target picking for perf, but run our state change logic still because that's time-sensitive
				updateTarget = false;
				break;

			default:
				return;
			}
		}
	}

	if ( m_bInReload )
	{
		const float reloadDelay = 2.5f; // reloads "end" before their anims end, so we get fancy reload anims while you can still fire quickly.  helping hand needs a longer cooldown time after reloads to not stomp on the reload anims.
		SuppressHelpingHands( reloadDelay );
	}

	if ( !CanExtendHelpingHand() || player->IsDraggingSomeone() )
	{
		SuppressHelpingHands();
	}

	bool hasReviveTarget = false;
	CBaseEntity *target = NULL;

	if ( m_helpingHandSuppressionTimer.HasStarted() && !m_helpingHandSuppressionTimer.IsElapsed() )
	{
		// Someone thinks we shouldn't have our hand extended. Simulate that we have no target and let the update move through
		// the appropriate steps
		target = NULL;
		hasReviveTarget = false;
		m_helpingHandTarget = NULL;
		m_helpingHandTargetTimer.Invalidate();
	}
	else
	{
		if ( player->IsRevivingSomeone() )
		{
			hasReviveTarget = true;
			target = player->GetReviveTarget();
		}
		else if ( player->CanAttack() && ((m_flNextPrimaryAttack < gpGlobals->curtime && !(player->m_nButtons & (IN_ATTACK2 | IN_RELOAD))) || m_helpingHandState != HELPING_HAND_INACTIVE) )
		{
			if ( updateTarget )
			{
				target = DetermineHelpTarget();
			}
			else
			{
				target = m_helpingHandTarget.Get();
			}
			hasReviveTarget = ( target != NULL );
		}

		CBaseEntity *currentTarget = m_helpingHandTarget.Get();
		bool hadHelpingHandTarget = currentTarget != NULL;
		if ( hadHelpingHandTarget == hasReviveTarget )
		{
			m_helpingHandTargetTimer.Start();
		}
	}

	const float HelpingHandExtendDelay = 0.5f;

	if ( hasReviveTarget )
	{
		bool isTargetPlayer = target->IsPlayer();

		switch ( m_helpingHandState )
		{
		case HELPING_HAND_INACTIVE:
			if ( ( player && player->IsRevivingSomeone() ) || ( m_helpingHandTargetTimer.HasStarted() && m_helpingHandTargetTimer.GetElapsedTime() < HelpingHandExtendDelay ) )
			{
				if ( isTargetPlayer )
				{
					SetHelpingHandState( HELPING_HAND_EXTENDING_TO_INCAP );
				}
				else
				{
					SetHelpingHandState( HELPING_HAND_EXTENDING );
				}
			}
			else
			{
				SetHelpingHandState( HELPING_HAND_WAITING_TO_EXTEND );
			}
			break;
		case HELPING_HAND_WAITING_TO_EXTEND:
			if ( m_helpingHandTimer.GetElapsedTime() > HelpingHandExtendDelay )
			{
				if ( isTargetPlayer )
				{
					SetHelpingHandState( HELPING_HAND_EXTENDING_TO_INCAP );
				}
				else
				{
					SetHelpingHandState( HELPING_HAND_EXTENDING );
				}
			}
			break;
		case HELPING_HAND_EXTENDING:
			if ( m_helpingHandTimer.GetElapsedTime() > m_helpingHandExtendDuration )
			{
				SetHelpingHandState( HELPING_HAND_LOOPING );
			}
			break;
		case HELPING_HAND_EXTENDING_TO_INCAP:
			if ( m_helpingHandTimer.GetElapsedTime() > m_helpingHandExtendDuration )
			{
				SetHelpingHandState( HELPING_HAND_LOOPING_TO_INCAP );
			}
			break;
		case HELPING_HAND_LOOPING:
			if ( isTargetPlayer )
			{
				SetHelpingHandState( HELPING_HAND_EXTENDING_TO_INCAP );
			}
			break;
		case HELPING_HAND_LOOPING_TO_INCAP:
			if ( !isTargetPlayer )
			{
				SetHelpingHandState( HELPING_HAND_EXTENDING );
			}
			break;
		}
		m_helpingHandTarget = target;
	}
	else
	{
		switch( m_helpingHandState )
		{
		case HELPING_HAND_WAITING_TO_EXTEND:
			SetHelpingHandState( HELPING_HAND_INACTIVE );
			break;

		case HELPING_HAND_EXTENDING:
		case HELPING_HAND_LOOPING:
			SetHelpingHandState( HELPING_HAND_RETRACT );
			break;

		case HELPING_HAND_EXTENDING_TO_INCAP:
		case HELPING_HAND_LOOPING_TO_INCAP:
			SetHelpingHandState( HELPING_HAND_RETRACT_FROM_INCAP );
			break;
		}
	}
}

ConVar helping_hand_debug( "helping_hand_debug", "0", FCVAR_DEVELOPMENTONLY | FCVAR_REPLICATED );

//--------------------------------------------------------------------------------------------------------
void CTerrorWeapon::SetHelpingHandState( HelpingHandState handState )
{
	m_helpingHandState = handState;
	m_helpingHandTimer.Start();

	CTerrorPlayer *player = GetPlayerOwner();
	if ( !player )
		return;

	int iHelpingHandDebugEnt = helping_hand_debug.GetInt();
	if ( iHelpingHandDebugEnt == player->entindex() )
	{
#ifdef CLIENT_DLL
		Msg( "client: new helping hand state: %d\n", handState );
#else
		Msg( "server: new helping hand state: %d\n", handState );
#endif
	}

	if ( player->GetActiveTerrorWeapon() != this )
		return;

	switch ( m_helpingHandState )
	{
	case HELPING_HAND_INACTIVE:
		// Just stopped hand
		m_helpingHandTarget = NULL;
		break;

	case HELPING_HAND_WAITING_TO_EXTEND:
		// Just moused over something, and waiting to extend
		break;

	case HELPING_HAND_EXTENDING:
		// Just started hand
		HelpingHandSendWeaponAnim( ACT_VM_ITEMPICKUP_EXTEND );
		m_helpingHandExtendDuration = SequenceDuration();
		break;

	case HELPING_HAND_LOOPING:
		// Just started hand
		HelpingHandSendWeaponAnim( ACT_VM_ITEMPICKUP_LOOP );
		break;

	case HELPING_HAND_EXTENDING_TO_INCAP:
		// Just started hand
		HelpingHandSendWeaponAnim( ACT_VM_HELPINGHAND_EXTEND );
		m_helpingHandExtendDuration = SequenceDuration();
		break;

	case HELPING_HAND_LOOPING_TO_INCAP:
		// Just started hand
		HelpingHandSendWeaponAnim( ACT_VM_HELPINGHAND_LOOP );
		break;

	case HELPING_HAND_RETRACT:
		HelpingHandSendWeaponAnim( ACT_VM_ITEMPICKUP_RETRACT );
		SetHelpingHandState( HELPING_HAND_INACTIVE );
		break;

	case HELPING_HAND_RETRACT_FROM_INCAP:
		HelpingHandSendWeaponAnim( ACT_VM_HELPINGHAND_RETRACT );
		SetHelpingHandState( HELPING_HAND_INACTIVE );
		break;
	}
}

bool CTerrorWeapon::IsPlayingHelpingHandAnim( void )
{
	return m_bPlayingHelpingHandAnim;
}

void CTerrorWeapon::HelpingHandSendWeaponAnim( int iActivity )
{
	SetPlayingHelpingHandAnim( true );
	SendWeaponAnim( iActivity );
	SetPlayingHelpingHandAnim( false );
}

void CTerrorWeapon::SetPlayingHelpingHandAnim( bool bState )
{
	m_bPlayingHelpingHandAnim = bState;
}

bool CTerrorWeapon::SendWeaponAnim( int iActivity )
{
	// find what layer this activity will play on.
	// if it is the same as our helping hand ( VIEWMODEL_FIRE_LAYER ), then reset the helping hand state

	int layer = GetLayerForViewmodelActivity( (Activity)iActivity );

	Activity actTranslatedIdle = TranslateViewmodelActivity( ACT_VM_IDLE );

	if ( !IsPlayingHelpingHandAnim() && (Activity)iActivity != actTranslatedIdle && layer == VIEWMODEL_FIRE_LAYER )
	{
		m_helpingHandTargetTimer.Invalidate();
		SetHelpingHandState( HELPING_HAND_INACTIVE );
	}

	return BaseClass::SendWeaponAnim( iActivity );
}

bool CTerrorWeapon::Reload( void )
{
	bool bReload = BaseClass::Reload();

	if ( bReload )
	{
		const float reloadDelay = 2.5f;
		SuppressHelpingHands( reloadDelay );
	}

	return bReload;
}

//--------------------------------------------------------------------------------------------------------
