//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "weapon_csbase.h"
#include "gamerules.h"
#include "npcevent.h"
#include "engine/ienginesound.h"
#include "weapon_basecsgrenade.h"
#include "in_buttons.h"	
#include "datacache/imdlcache.h"
#include "tier0/vprof.h"
#include "terror/weapons/weaponactivities.h"
#include "fmtstr.h"

#ifdef CLIENT_DLL

	#include "c_cs_player.h"

#else

	#include "cs_player.h"
	#include "items.h"
	#include "checkpoint.h"

#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


#define GRENADE_TIMER	1.5f //Seconds


IMPLEMENT_NETWORKCLASS_ALIASED( BaseCSGrenade, DT_BaseCSGrenade )

BEGIN_NETWORK_TABLE(CBaseCSGrenade, DT_BaseCSGrenade)

#ifndef CLIENT_DLL
	SendPropBool( SENDINFO(m_bRedraw) ),
	SendPropBool( SENDINFO(m_bPinPulled) ),
	SendPropFloat( SENDINFO(m_fThrowTime), 0, SPROP_NOSCALE ),
	SendPropBool( SENDINFO(m_isGoingToRoll) ),
#else
	RecvPropBool( RECVINFO(m_bRedraw) ),
	RecvPropBool( RECVINFO(m_bPinPulled) ),
	RecvPropFloat( RECVINFO(m_fThrowTime) ),
	RecvPropBool( RECVINFO(m_isGoingToRoll) ),
#endif

END_NETWORK_TABLE()

#if defined CLIENT_DLL
BEGIN_PREDICTION_DATA( CBaseCSGrenade )
	DEFINE_PRED_FIELD( m_bRedraw, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
	DEFINE_PRED_FIELD( m_bPinPulled, FIELD_BOOLEAN, FTYPEDESC_INSENDTABLE ),
END_PREDICTION_DATA()
#endif

LINK_ENTITY_TO_CLASS( weapon_basecsgrenade, CBaseCSGrenade );


acttable_t CBaseCSGrenade::m_acttable[] = 
{
	{ ACT_IDLE,								ACT_IDLE_GREN,				false },
	{ ACT_CROUCHIDLE,						ACT_CROUCHIDLE_GREN,		false },
	{ ACT_RUN_CROUCH,						ACT_RUN_CROUCH_GREN,		false },
	{ ACT_WALK,								ACT_WALK_GREN,				false },
	{ ACT_RUN,								ACT_RUN_GREN,				false },
	{ ACT_IDLE_INJURED,						ACT_IDLE_INJURED_GREN,		false },
	{ ACT_WALK_INJURED,						ACT_WALK_INJURED_GREN,		false },
	{ ACT_RUN_INJURED,						ACT_RUN_INJURED_GREN,		false },
	{ ACT_IDLE_CALM,						ACT_IDLE_GREN,				false },
	{ ACT_WALK_CALM,						ACT_WALK_GREN,				false },
	{ ACT_RUN_CALM,							ACT_RUN_GREN,				false },
	{ ACT_JUMP,								ACT_JUMP_ITEM,				false },
};

IMPLEMENT_ACTTABLE( CBaseCSGrenade );

CBaseCSGrenade::CBaseCSGrenade()
{
	m_bRedraw = false;
	m_bPinPulled = false;
	m_fThrowTime = 0;
	m_isGoingToRoll = false;
#ifdef GAME_DLL
	m_hasGivenDefaultAmmo = false;
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::Precache()
{
	BaseClass::Precache();
}

//-----------------------------------------------------------------------------
// Purpose: Can't give default ammo at spawn because it depends on the owning
// player, who isn't known until later
//-----------------------------------------------------------------------------
#ifdef GAME_DLL
void CBaseCSGrenade::GiveDefaultAmmo( void )
{
	int maxAmmo = 1;

	if ( !m_hasGivenDefaultAmmo )
	{
		m_iClip1 = maxAmmo;
		m_hasGivenDefaultAmmo = true;
	}
	else
	{
		m_iClip1 = fpmin( m_iClip1, maxAmmo );
	}
}
#endif

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CBaseCSGrenade::Deploy()
{
	m_bRedraw = false;
	m_bPinPulled = false;
	m_fThrowTime = 0;
	m_isGoingToRoll = false;

#ifndef CLIENT_DLL
	// if we're officially out of grenades, ditch this weapon
	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return false;

	if ( pPlayer->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
	{
		pPlayer->Weapon_Drop( this, NULL, NULL );
		UTIL_Remove(this);
		return false;
	}
#endif

	return BaseClass::Deploy();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBaseCSGrenade::Holster( CBaseCombatWeapon *pSwitchingTo )
{
#ifndef CLIENT_DLL
	CCSPlayer *pPlayer = GetPlayerOwner();

	if ( m_bPinPulled )
	{
		if ( pPlayer )
		{
			pPlayer->DoAnimationEvent( PLAYERANIMEVENT_GRENADE_CANCEL );
		}
	}
#endif

	m_bRedraw = false;
	m_bPinPulled = false; // when this is holstered make sure the pin isn’t pulled.
	m_fThrowTime = 0;
	m_isGoingToRoll = false;

	bool bRet = BaseClass::Holster( pSwitchingTo );

#ifndef CLIENT_DLL
	// If they attempt to switch weapons before the throw animation is done, 
	// allow it, but kill the weapon if we have to.
	if( pPlayer && pPlayer->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
	{
		pPlayer->Weapon_Detach( this );
		UTIL_Remove(this);
	}
#endif

	return bRet;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::PrimaryAttack()
{
	if ( m_bRedraw || m_bPinPulled || m_isGoingToRoll || m_fThrowTime > 0.0f )
		return;

	CTerrorPlayer *pPlayer = ToTerrorPlayer( GetPlayerOwner() );
	if ( !pPlayer || pPlayer->GetAmmoCount( m_iPrimaryAmmoType ) <= 0 )
		return;

	if ( !pPlayer->CanAttack() )
		return;

	if ( HelpingHandPrimaryAttack() )
	{
		return;
	}

#ifdef GAME_DLL
	if ( !TheDirector->IsMissionStartMap() && !TheDirector->HasAnySurvivorLeftSafeArea() )
	{
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
		if ( checkpoint && checkpoint->GetOpenDoor() == NULL )
		{
			pPlayer->SwitchToNextBestWeapon( NULL ); // can't throw inside checkpoints.  pick a new weapon (just doing nothing messes up the anim).
			return;
		}
	}
#endif

	// The pull pin animation has to finish, then we wait until they aren't holding the primary
	// attack button, then throw the grenade.
	SendWeaponAnim( ACT_VM_PULLPIN );
	m_bPinPulled = true;
	m_bHoldingLoop = false;
	m_isGoingToRoll = false;
	pPlayer->DoAnimationEvent( PLAYERANIMEVENT_GRENADE_HAULBACK );

	// Don't let weapon idle interfere in the middle of a throw!
	MDLCACHE_CRITICAL_SECTION();

	float duration = 0.5f;//SequenceDuration(); // TODO: reconcile world model and viewmodel timings
	SetWeaponIdleTime( gpGlobals->curtime + duration );

	m_flNextPrimaryAttack	= gpGlobals->curtime + duration;

#ifndef CLIENT_DLL
#ifdef TERROR
	CFmtStr modifiers( "GrenadeType:%s", GetResponseRulesWeaponName() );
	pPlayer->SpeakIfAllowed( "ThrewGrenade", SPEECH_PRIORITY_NORMAL, modifiers );
#else
#error YOU WHO ARE INTEGRATING FROM LEFT4DEAD: Do not integrate this file blindly. Now is the time to consider: should the playing of the "I threw a grenade" voice be moved into the AI dialogue and response rules system, rather than hardcoded here?
	pPlayer->EmitSound( "Player.Grenade" );
#endif // not terror
#endif
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CBaseCSGrenade::Reload()
{
	if ( ( m_bRedraw ) && ( m_flNextPrimaryAttack <= gpGlobals->curtime ) && ( m_flNextSecondaryAttack <= gpGlobals->curtime ) )
	{
		//Redraw the weapon
		SendWeaponAnim( ACT_VM_DEPLOY );

		//Update our times
		m_flNextPrimaryAttack	= gpGlobals->curtime + SequenceDuration();
		m_flNextSecondaryAttack	= gpGlobals->curtime + SequenceDuration();

		SetWeaponIdleTime( gpGlobals->curtime + SequenceDuration() );
		
		//Mark this as done
	//	m_bRedraw = false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseCSGrenade::ItemPostFrame()
{
	VPROF( "CBaseCSGrenade::ItemPostFrame" );

	CCSPlayer *pPlayer = GetPlayerOwner();
	if ( !pPlayer )
		return;

	CBaseViewModel *vm = pPlayer->GetViewModel( m_nViewModelIndex );
	if ( !vm )
		return;

	// If they let go of the fire button, they want to throw the grenade.
	if ( m_flNextPrimaryAttack <= gpGlobals->curtime && m_bPinPulled && !(pPlayer->m_nButtons & (IN_ATTACK | IN_ATTACK2)) )
	{
		pPlayer->DoAnimationEvent( PLAYERANIMEVENT_GRENADE_TOSS );

		StartGrenadeThrow();
		
		MDLCACHE_CRITICAL_SECTION();
		m_bPinPulled = false;
		SendWeaponAnim( ACT_VM_THROW );	
		float duration = 1.3f;//SequenceDuration();	// TODO: reconcile world model and viewmodel timings
		SetWeaponIdleTime( gpGlobals->curtime + duration );

		m_flNextPrimaryAttack	= gpGlobals->curtime + duration; // we're still throwing, so reset our next primary attack

#ifndef CLIENT_DLL
		IGameEvent * event = gameeventmanager->CreateEvent( "weapon_fire" );
		if( event )
		{
			const char *weaponName = STRING( m_iClassname );
			if ( strncmp( weaponName, "weapon_", 7 ) == 0 )
			{
				weaponName += 7;
			}

			event->SetInt( "userid", pPlayer->GetUserID() );
			event->SetString( "weapon", weaponName );
			event->SetInt( "weaponid", GetWeaponID() );
			gameeventmanager->FireEvent( event );
		}
#endif
	}
	else if ( m_bPinPulled && m_flNextPrimaryAttack > gpGlobals->curtime && !m_bHoldingLoop )
	{
		//pPlayer->DoAnimationEvent( PLAYERANIMEVENT_GRENADE_HOLD_LOOP );
		m_bHoldingLoop = true;
	}
	else if ((m_fThrowTime > 0) && (m_fThrowTime < gpGlobals->curtime))
	{
		// only decrement our ammo when we actually create the projectile
		DecrementAmmo( pPlayer );

		ThrowGrenade();
	}
	else if( m_bRedraw )
	{
		// Has the throw animation finished playing
		if( m_flTimeWeaponIdle < gpGlobals->curtime )
		{
#ifdef GAME_DLL
			// if we're officially out of grenades, ditch this weapon
			if( pPlayer->GetAmmoCount(m_iPrimaryAmmoType) <= 0 )
			{
				pPlayer->Weapon_Drop( this, NULL, NULL );
				UTIL_Remove(this);
			}
			else
			{
				if ( !pPlayer->SwitchToNextBestWeapon( this ) )
				{
					Reload();
					m_bRedraw = false;
				}
			}
#endif
			return;	//don't animate this grenade any more!
		}	
	}
	else if( !m_bRedraw )
	{
		BaseClass::ItemPostFrame();
	}
}

Activity CBaseCSGrenade::WeaponTranslateMainActivity( Activity actDesired )
{
	if ( m_bPinPulled || m_fThrowTime > 0.0f )
	{
		switch( actDesired )
		{
		case ACT_IDLE:
			return ACT_IDLE_GREN_PULL_BACK;
		case ACT_CROUCHIDLE:
			return ACT_CROUCHIDLE_GREN_PULL_BACK;
		case ACT_IDLE_INJURED:
			return ACT_IDLE_INJURED_GREN_PULL_BACK;
		case ACT_RUN:
			return ACT_RUN_GREN_PULL_BACK;
		case ACT_WALK:
			return ACT_WALK_GREN_PULL_BACK;
		case ACT_RUN_CROUCH:
			return ACT_RUN_CROUCH_GREN_PULL_BACK;
		case ACT_WALK_INJURED:
			return ACT_WALK_INJURED_GREN_PULL_BACK;
		case ACT_RUN_INJURED:
			return ACT_RUN_INJURED_GREN_PULL_BACK;
		case ACT_IDLE_CALM:
			return ACT_IDLE_GREN_PULL_BACK;
		case ACT_WALK_CALM:
			return ACT_WALK_GREN_PULL_BACK;
		case ACT_RUN_CALM:
			return ACT_RUN_GREN_PULL_BACK;
		}
	}

	return BaseClass::WeaponTranslateMainActivity( actDesired );
}

Activity CBaseCSGrenade::GetGrenadePrimeActivity( Activity mainActivity )
{
	switch( mainActivity )
	{
	case ACT_IDLE:
		return 	ACT_PRIMARYATTACK_GREN1_IDLE;
	case ACT_CROUCHIDLE:
	case ACT_RUN_CROUCH:
	case ACT_WALK:
	case ACT_RUN:
		return 	ACT_PRIMARYATTACK_GREN1_RUN;
	}

	return ACT_PRIMARYATTACK_GREN1_IDLE;
}

Activity CBaseCSGrenade::GetGrenadeThrowActivity( Activity mainActivity )
{
	switch( mainActivity )
	{
	case ACT_IDLE:
		return 	ACT_PRIMARYATTACK_GREN2_IDLE;
	case ACT_CROUCHIDLE:
	case ACT_RUN_CROUCH:
	case ACT_WALK:
	case ACT_RUN:
		return 	ACT_PRIMARYATTACK_GREN2_RUN;
	}

	return ACT_PRIMARYATTACK_GREN2_IDLE;
}


#ifdef CLIENT_DLL

	void CBaseCSGrenade::DecrementAmmo( CBaseCombatCharacter *pOwner )
	{
	}

	void CBaseCSGrenade::DropGrenade()
	{
		m_bRedraw = true;
		m_fThrowTime = 0.0f;
	}

	void CBaseCSGrenade::ThrowGrenade()
	{
		m_bRedraw = true;
		m_fThrowTime = 0.0f;
	}

	void CBaseCSGrenade::StartGrenadeThrow()
	{
		m_fThrowTime = gpGlobals->curtime + 0.2f;
	}

#else

	BEGIN_DATADESC( CBaseCSGrenade )
		DEFINE_FIELD( m_bRedraw, FIELD_BOOLEAN ),
	END_DATADESC()

	int CBaseCSGrenade::CapabilitiesGet()
	{
		return bits_CAP_WEAPON_RANGE_ATTACK1; 
	}

	//-----------------------------------------------------------------------------
	// Purpose: 
	// Input  : *pOwner - 
	//-----------------------------------------------------------------------------
	void CBaseCSGrenade::DecrementAmmo( CBaseCombatCharacter *pOwner )
	{
		pOwner->RemoveAmmo( 1, m_iPrimaryAmmoType );
	}

	void CBaseCSGrenade::StartGrenadeThrow()
	{
		m_fThrowTime = gpGlobals->curtime + 0.2f;
	}

	void CBaseCSGrenade::ThrowGrenade()
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( !pPlayer )
		{
			Assert( false );
			return;
		}

		if (m_isGoingToRoll)
		{
			Vector from = pPlayer->GetAbsOrigin() + Vector( 0, 0, 36.0f );
			
			Vector forward;
			AngleVectors( pPlayer->BodyAngles(), &forward );
			
			const float rollSpeed = 500.0f;	
			Vector rollVel = rollSpeed * forward + pPlayer->GetAbsVelocity();
			
			// roll it
			EmitGrenade( from, vec3_angle, rollVel, AngularImpulse( 0, 0, 0 ), pPlayer );
			
			m_isGoingToRoll = false;
		}
		else
		{
			// normal throw

			// TERROR: don't loft the projectile upwards any - this lets us thread the needle better in tight quarters
			Vector eyeForward;
			pPlayer->EyeVectors( &eyeForward );

			float flVel = 750.0f;
			Vector vecSrc = pPlayer->GetAbsOrigin() + pPlayer->GetViewOffset();

			// We want to throw the grenade from 16 units out.  But that can cause problems if we're facing
			// a thin wall.  Do a hull trace to be safe.
			trace_t trace;
			Vector mins( -2, -2, -2 );
			Vector maxs(  2,  2,  2 );
			UTIL_TraceHull( vecSrc, vecSrc + eyeForward * 16, mins, maxs, MASK_SOLID, pPlayer, COLLISION_GROUP_NONE, &trace );
			vecSrc = trace.endpos;

			Vector vecThrow = eyeForward * flVel + pPlayer->GetAbsVelocity();

			EmitGrenade( vecSrc, vec3_angle, vecThrow, AngularImpulse(600,random->RandomInt(-1200,1200),0), pPlayer );
		}
		
		m_bRedraw = true;
		m_fThrowTime = 0.0f;

// TERROR
//		CCSPlayer *pCSPlayer = ToCSPlayer( pPlayer );
//
//		if( pCSPlayer )
//			pCSPlayer->Radio( "Radio.FireInTheHole", RADIO_INVALID, "#Cstrike_TitlesTXT_Fire_in_the_hole" );
	}

	void CBaseCSGrenade::DropGrenade()
	{
		CBasePlayer *pPlayer = ToBasePlayer( GetOwner() );
		if ( !pPlayer )
		{
			Assert( false );
			return;
		}

		Vector vForward;
		pPlayer->EyeVectors( &vForward );
		Vector vecSrc = pPlayer->GetAbsOrigin() + pPlayer->GetViewOffset() + vForward * 16; 

		Vector vecVel = pPlayer->GetAbsVelocity();

		EmitGrenade( vecSrc, vec3_angle, vecVel, AngularImpulse(600,random->RandomInt(-1200,1200),0), pPlayer );

		m_bRedraw = true;
		m_fThrowTime = 0.0f;
	}

	void CBaseCSGrenade::EmitGrenade( Vector vecSrc, QAngle vecAngles, Vector vecVel, AngularImpulse angImpulse, CBasePlayer *pPlayer )
	{
		Assert( 0 && "CBaseCSGrenade::EmitGrenade should not be called. Make sure to implement this in your subclass!\n" );
	}

	bool CBaseCSGrenade::AllowsAutoSwitchFrom( void ) const
	{
		return !m_bPinPulled;
	}

#endif

