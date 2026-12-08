// Molotov.cpp
// Implementation of the Molotov for Terror
// Author: Michael Booth, October 2005
// Copyright (c) Turtle Rock Studios, Inc.

#include "cbase.h"
#include "weapon_csbase.h"
#include "weapons/carriedprop.h"
#include "terroractivities.h"
#include "weaponactivities.h"
#include "viewmodelactivities.h"
#include "datacache/imdlcache.h"
#include "props_shared.h"

#ifdef CLIENT_DLL

#else

#include "cs_player.h"
#include "items.h"
//#include "molotovprojectile.h"
#include "effects/inferno.h"
extern ConVar player_throwforce;
#endif

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

ConVar prop_use( "prop_use", "0", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY );
//--------------------------------------------------------------------------------------------------------
void CCarriedProp::PrimaryAttack( void )
{
	BaseClass::PrimaryAttack();
}

//--------------------------------------------------------------------------------------------------------
void CCarriedProp::SecondaryAttack( void )
{
	BaseClass::SecondaryAttack();
}

//--------------------------------------------------------------------------------------------------
bool CCarriedProp::ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target )
{
	return BaseClass::ShouldStartAction( actionType, player, target );
}

//--------------------------------------------------------------------------------------------------
bool CCarriedProp::StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType )
{
	bool bRet = BaseClass::StartAction( actionType, triggerType );
#ifdef GAME_DLL
	if ( !bRet && actionType == PERFORM_ACTION_ON_SELF && triggerType != ACTION_TRIGGER_USE )
	{
		// convert this weapon to a thrown physics object
		DropCarriedProp( true );
		bRet = true;
	}
#endif
	return bRet;
}

//--------------------------------------------------------------------------------------------------
CBaseEntity *CCarriedProp::GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType )
{
	return NULL;
}

//--------------------------------------------------------------------------------------------------
CBaseEntity *CCarriedProp::FindPropUseTarget( CTerrorPlayer *pOwner, float flUseRange, float flUseTolerance, int iUseFlags )
{
	if ( !pOwner )
		return NULL;

	CUtlVectorFixedGrowable< CBaseEntity *, 16 > useableEntities;
	float flPotentialUseRangeSqr = Square( flUseRange );

	// view centers on origin when doing range checks so looking around doesn't make ents pop into/out of range
	Vector playerOrigin;
	Vector forward, up;
	pOwner->EyePositionZOnly( &playerOrigin );
	pOwner->EyeVectors( &forward, NULL, &up );

#ifdef GAME_DLL
	CBaseEntity *pEnt = NULL;
	while ( ( pEnt = gEntList.FindEntityByClassname( pEnt, "point_prop_use_target" ) ) != NULL )
	{
		if ( !(pEnt->ObjectCaps() & iUseFlags) )
			continue;

		float distanceToObjectSqr = pEnt->CollisionProp()->CalcSqrDistanceFromPoint( playerOrigin );
		if ( distanceToObjectSqr > flPotentialUseRangeSqr )
			continue;

		useableEntities.AddToTail( pEnt );
	}

#else

	for ( int i = 0; i < gm_UsableObjects.Count(); i++ )
	{
		CBaseEntity *pObject = gm_UsableObjects[i];
		if ( !pObject || pObject == this )
			continue;

		if ( !(pObject->ObjectCaps() & iUseFlags) )
			continue;

		float distanceToObjectSqr = pObject->CollisionProp()->CalcSqrDistanceFromPoint( playerOrigin );
		if ( distanceToObjectSqr > flPotentialUseRangeSqr )
			continue;

		useableEntities.AddToTail( pObject );
	}

#endif

	float bestDot = 0.f;
	CBaseEntity *pUseEnt = NULL;

	// find the closest useable entity
	for ( int i = 0; i < useableEntities.Count(); ++i )
	{
		CBaseEntity *pTestEnt = useableEntities[i];

		Vector dir;
		VectorSubtract( pTestEnt->WorldSpaceCenter(), playerOrigin, dir );
		VectorNormalize( dir );
		float dot = DotProduct( dir, forward );

		// Need to be looking at the object more or less
		if ( dot <= bestDot || dot < flUseTolerance )
			continue;

		bestDot = dot;

		// Make sure the object isn't behind glass or a grate.
		int useableContents = MASK_SOLID_BRUSHONLY | MASK_OPAQUE | CONTENTS_IGNORE_NODRAW_OPAQUE;

		trace_t trCheckOccluded;
		CTraceFilterSimple filter( pOwner, COLLISION_GROUP_NONE );
		UTIL_TraceLine( pOwner->EyePosition(), pTestEnt->WorldSpaceCenter(), useableContents, &filter, &trCheckOccluded );

		if ( trCheckOccluded.fraction < 1.0 && trCheckOccluded.m_pEnt != pTestEnt )
			continue;

		pUseEnt = pTestEnt;
	}

	return pUseEnt;
}

//--------------------------------------------------------------------------------------------------------
void CCarriedProp::Equip( CBaseCombatCharacter *pOwner )
{
	// Turn off glows when the prop become a view model
#ifdef GAME_DLL
	m_iGlowState = GlowProp()->GetGlowState();
#endif
	GlowProp()->SetGlowState( GLOWSTATE_OFF );

	BaseClass::Equip( pOwner );
}

//--------------------------------------------------------------------------------------------------
void CCarriedProp::OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration )
{
	CPointPropUseTarget *pUseTarget = assert_cast< CPointPropUseTarget* >( target );
	if ( pUseTarget )
	{
		pUseTarget->OnUseStarted( this );
		m_hUseTarget = pUseTarget;
	}

	BaseClass::OnStartAction( actionType, player, target, flActionDuration );
}

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------
int CCarriedProp::GetActionButtonMask( BackpackItemActionType actionType )
{
	if ( actionType == PERFORM_ACTION_ON_SELF )
	{
		return IN_ATTACK | IN_USE;
	}

	return BaseClass::GetActionButtonMask( actionType );
}

//--------------------------------------------------------------------------------------------------
bool CCarriedProp::ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState )
{
	bool bShouldContinue = BaseClass::ShouldContinueAction( player, target, iButtonState );

	if ( !bShouldContinue )
	{
		CPointPropUseTarget *pUseTarget = assert_cast< CPointPropUseTarget* >( m_hUseTarget.Get() );
		if ( pUseTarget )
		{
			pUseTarget->OnUseCancelled();
		}
	}

	return bShouldContinue;
}

//--------------------------------------------------------------------------------------------------
void CCarriedProp::OnStopAction( CTerrorPlayer *player )
{
	CPointPropUseTarget *pUseTarget = assert_cast< CPointPropUseTarget* >( m_hUseTarget.Get() );
	if ( pUseTarget )
	{
		pUseTarget->SetUseActionOwner( NULL );
	}
	m_hUseTarget = NULL;

	BaseClass::OnStopAction( player );
}

//--------------------------------------------------------------------------------------------------
void CCarriedProp::OnActionComplete( CTerrorPlayer *player, CBaseEntity *target )
{
	CPointPropUseTarget *pUseTarget = assert_cast< CPointPropUseTarget* >( target );
	if ( pUseTarget )
	{
		pUseTarget->OnUseFinished();
	}
	m_hUseTarget = NULL;

	BaseClass::OnActionComplete( player, target );
}

//--------------------------------------------------------------------------------------------------------
bool CCarriedProp::DropCarriedProp( bool bThrow )
{
	CTerrorPlayer *pOwner = ToTerrorPlayer( GetOwner() );
	if ( !pOwner )
		return false;

	CBaseCombatWeapon *pLastWeapon = pOwner->Weapon_GetLast();

	bool bConverted = ConvertToPhysObject( bThrow );

	if ( pLastWeapon )
	{
		pOwner->Weapon_Switch( pLastWeapon );
	}

	return bConverted;
}

//--------------------------------------------------------------------------------------------------------
// Convert to a physics object by creating a new physics object and deleting this (fake) weapon.
// Thrown forward if bThrow is true, otherwise dropped
bool CCarriedProp::ConvertToPhysObject( bool bThrow )
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return false;

	// create the physics prop
	CBaseEntity *pProp = CreatePhysObject();

	if ( bThrow && pProp )
	{
		// throw the prop
		IPhysicsObject *pPhys = pProp->VPhysicsGetObject();
		if ( pPhys )
		{
			Vector vecLaunch;
			pOwner->EyeVectors( &vecLaunch );		
			float massFactor = clamp( pPhys->GetMass(), 0.5, 15 );
			massFactor = RemapVal( massFactor, 0.5, 15, 0.5, 4 );
			vecLaunch *= player_throwforce.GetFloat() * massFactor;
			pPhys->ApplyForceCenter( vecLaunch );
			AngularImpulse aVel = RandomAngularImpulse( -10, 10 ) * massFactor;
			pPhys->ApplyTorqueCenter( aVel );
		}

		IGameEvent *event = gameeventmanager->CreateEvent( "weapon_drop_to_prop" );
		if ( event )
		{
			event->SetInt( "userid", pOwner->GetUserID() );
			const char *weaponName = GetClassname();
			if ( StringHasPrefix( weaponName, "weapon_" ) )
			{
				weaponName += 7;
			}
			event->SetString( "item", weaponName );
			event->SetInt( "propid", pProp->entindex() );
			gameeventmanager->FireEvent( event );
		}
	}

	if ( pProp )
	{
		// Restore the glow state
		pProp->GlowProp()->SetGlowState( m_iGlowState );
	}

	// remove this weapon and destroy ourselves
	UnequipAndDestroySelf();
	return true;
}


//--------------------------------------------------------------------------------------------------------
CBaseEntity *CCarriedProp::CreatePhysObject()
{
	CBasePlayer *pOwner = ToBasePlayer( GetOwner() );
	if ( !pOwner )
		return NULL;
	
	QAngle angles = vec3_angle;

	MDLCACHE_CRITICAL_SECTION();

	const char *pModelName = GetPropName();
	MDLHandle_t h = mdlcache->FindMDL( pModelName );
	if ( h == MDLHANDLE_INVALID )
		return NULL;

	// Must have vphysics to place as a physics prop
	studiohdr_t *pStudioHdr = mdlcache->GetStudioHdr( h );
	if ( !pStudioHdr )
		return NULL;

	// Must have vphysics to place as a physics prop
	if ( !mdlcache->GetVCollide( h ) )
		return NULL;

	trace_t tr;
	Vector vecCenterProp = ( pStudioHdr->hull_max + pStudioHdr->hull_min ) * 0.5f;
	Vector vecForward;
	pOwner->EyeVectors( &vecForward );
	// try to spawn just in front of eye position
	Vector posSpawn = pOwner->EyePosition() + vecForward * 20 - vecCenterProp;
	// see if there's an obstruction between eye position and desired spawn point
	UTIL_TraceLine( pOwner->EyePosition(), posSpawn, MASK_SOLID, pOwner, COLLISION_GROUP_NONE, &tr );
	if ( tr.fraction < 1.0f )
	{	
		// if there is, back off from the obstruction by the hull size of the object
		Vector delta = pOwner->EyePosition() - tr.endpos;
		delta.NormalizeInPlace();
		delta *= ( MAX( pStudioHdr->hull_max.x, pStudioHdr->hull_max.y ) );
		posSpawn = tr.endpos + delta;
	}

	bool bAllowPrecache = CBaseEntity::IsPrecacheAllowed();
	CBaseEntity::SetAllowPrecache( true );

	// Try to create entity
	CBaseEntity *pProp = CreateEntityByName( "physics_prop" );
	if ( pProp )
	{
		char buf[512];
		// Pass in standard key values
		Q_snprintf( buf, sizeof(buf), "%.10f %.10f %.10f", posSpawn.x, posSpawn.y, posSpawn.z );
		pProp->KeyValue( "origin", buf );
		Q_snprintf( buf, sizeof(buf), "%.10f %.10f %.10f", angles.x, angles.y, angles.z );
		pProp->KeyValue( "angles", buf );
		pProp->KeyValue( "model", pModelName );
		pProp->KeyValue( "fademindist", "-1" );
		pProp->KeyValue( "fademaxdist", "0" );
		pProp->KeyValue( "fadescale", "1" );
		pProp->KeyValue( "inertiaScale", "1.0" );
		pProp->KeyValue( "physdamagescale", "0.1" );
		pProp->KeyValue( "glow", "1" );
		pProp->Precache();
		DispatchSpawn( pProp );
		pProp->Activate();

		// players will not stand on it, it doesn't make people fall through elevators when thrown at them
		pProp->SetCollisionGroup( COLLISION_GROUP_WEAPON );	

		pProp->SetOwnerEntity( pOwner );
	}
	CBaseEntity::SetAllowPrecache( bAllowPrecache );

	return pProp;
}


//--------------------------------------------------------------------------------------------------------
void CCarriedProp::UnequipAndDestroySelf()
{
	SetWeaponVisible( false );

	CBaseCombatCharacter *pOwner = GetOwner();
	if ( pOwner )
	{		
		pOwner->Weapon_Detach( this );
		UTIL_Remove( this );
	}
}

#endif

//--------------------------------------------------------------------------------------------------------
Activity CCarriedProp::GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity )
{
	switch ( animEvent )
	{
	case PLAYERANIMEVENT_MELEE_SWEEP:
	case PLAYERANIMEVENT_MELEE_SHOVE:
	case PLAYERANIMEVENT_MELEE_STRAIGHT:
	case PLAYERANIMEVENT_MELEE_STOMP:
		return ACT_MELEE_SWEEP_GASCAN;

	default:
		return ACT_INVALID;
	}
}


//--------------------------------------------------------------------------------------------------------
bool CCarriedProp::SendWeaponAnim( int iActivity )
{
	iActivity = TranslateViewmodelActivity( (Activity)iActivity );
	return BaseClass::SendWeaponAnim( iActivity );
}


//--------------------------------------------------------------------------------------------------------
bool CCarriedProp::Holster( CBaseCombatWeapon *pSwitchingTo )
{
	bool bRet = true;
#ifdef GAME_DLL
	CBaseCombatCharacter *pOwner = GetOwner();
	if ( pOwner && pOwner->GetMoveType() == MOVETYPE_LADDER )
	{
		// Don't drop carried props when climbing ladders
		BaseClass::Holster( pSwitchingTo );
	}
	else
	{
		// drop ourselves whenever we get switched away from -- convert ourselves to dropped physics object
		bRet = DropCarriedProp( false );
	}
#endif
	return bRet;
}

//--------------------------------------------------------------------------------------------------------
bool CCarriedProp::CanFidget( void )
{
	return false;
}


//--------------------------------------------------------------------------------------------------------
// Simple point entity that acts as a use target for players who have a physics prop equipped.
//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL

BEGIN_DATADESC( CPointPropUseTarget )
	DEFINE_KEYFIELD( m_sGasNozzleName, FIELD_STRING, "nozzle" ),

	DEFINE_INPUTFUNC( FIELD_VOID, "Activate", InputActivate ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Deactivate", InputDeactivate ),

	DEFINE_OUTPUT( m_onUseStarted, "OnUseStarted" ),
	DEFINE_OUTPUT( m_onUseCancelled, "OnUseCancelled" ),
	DEFINE_OUTPUT( m_onUseFinished, "OnUseFinished" ),
END_DATADESC()

int CPointPropUseTarget::UpdateTransmitState()
{
	return SetTransmitState( FL_EDICT_ALWAYS );
}

void CPointPropUseTarget::OnUseCancelled( void )
{
	SetUseActionOwner( NULL );

	m_onUseCancelled.FireOutput( this, this );
}

void CPointPropUseTarget::OnUseFinished( void )
{
	SetUseActionOwner( NULL );

	m_onUseFinished.FireOutput( this, this );
}

void CPointPropUseTarget::InputActivate( inputdata_t &data )
{
	m_bActive = true;
}

void CPointPropUseTarget::InputDeactivate(inputdata_t &data)
{
	m_bActive = false;
}

#else

bool CPointPropUseTarget::IsAbleToGlow( void )
{
	return false;
}

#endif

void CPointPropUseTarget::Spawn( void )
{
	BaseClass::Spawn();

	m_iCaps = 0;
	if ( HasSpawnFlags( SF_TARGET_USEABLE_BY_COLA ) )
	{
		m_iCaps |= FCAP_PROP_USE_COLA;
	}
	if ( HasSpawnFlags( SF_TARGET_USEABLE_BY_GASCAN ) )
	{
		m_iCaps |= FCAP_PROP_USE_GASCAN;
	}

	if ( !m_iCaps )
	{
		// Default case for maps that haven't been recompiled
		m_iCaps = FCAP_PROP_USE_GASCAN;
	}

	m_bActive = true;
#ifdef GAME_DLL
	DispatchUpdateTransmitState();
	m_hGasNozzle = gEntList.FindEntityByName( NULL, m_sGasNozzleName );
#endif
}

int	CPointPropUseTarget::ObjectCaps( void ) 
{ 
	return BaseClass::ObjectCaps() | m_iCaps | FCAP_IMPULSE_USE; 
}

void CPointPropUseTarget::OnUseStarted( CBaseEntity *pEnt )
{
	SetUseActionOwner( pEnt );
#ifdef GAME_DLL
	m_onUseStarted.FireOutput( this, this );
#endif
}


void CPointPropUseTarget::SetUseActionOwner( CBaseEntity *pEnt )
{
	m_useActionOwner = pEnt;
}

CBaseEntity *CPointPropUseTarget::GetUseActionOwner( void )
{
	return m_useActionOwner.Get();
}

bool CPointPropUseTarget::CanUse( void )
{
	return m_bActive && m_useActionOwner.Get() == NULL;
}

//-----------------------------------------------------------------------------
IMPLEMENT_NETWORKCLASS_DT( CPointPropUseTarget, DT_PointPropUseTarget )
#ifdef GAME_DLL
SendPropEHandle( SENDINFO( m_useActionOwner ) ),
SendPropEHandle( SENDINFO( m_hGasNozzle ) ),
#else
RecvPropEHandle( RECVINFO( m_useActionOwner ) ),
RecvPropEHandle( RECVINFO( m_hGasNozzle ) ),
#endif
END_NETWORK_TABLE()

#ifdef GAME_DLL
LINK_ENTITY_TO_CLASS( point_prop_use_target, CPointPropUseTarget );
#endif
