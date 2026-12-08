// CarriedProp.h
// Copyright (c) 2008 Valve Corporation.

#ifndef WEAPON_CARRIED_PROP_H
#define WEAPON_CARRIED_PROP_H

#ifdef GAME_DLL
#include "baseentity.h"
#endif
#include "basebackpackitem.h"

#ifdef CLIENT_DLL
#define CCarriedProp C_CarriedProp
#endif

class CCarriedProp : public CBaseBackpackItem 
{
public:
	DECLARE_CLASS( CCarriedProp, CBaseBackpackItem);
//	DECLARE_NETWORKCLASS();
//	DECLARE_PREDICTABLE();

	CCarriedProp() {}

	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_GASCAN; }
	virtual void PrimaryAttack( void );
	virtual void SecondaryAttack( void );				// do "+ATTACK2"
	virtual bool HasSecondaryAttack( void ) { return true; }
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_GREN; }

	virtual bool SendWeaponAnim( int iActivity );
	virtual bool CanFidget( void );
	virtual bool VisibleInWeaponSelection( void ) { return false; }
	virtual bool IsDroppedWhenHolstered( void ) const { return true; }
	virtual bool ShouldDropBehind() { return false; }

	virtual bool Holster( CBaseCombatWeapon *pSwitchingTo = NULL );

	virtual bool IsGrenade( void ) const
	{
		return true;
	}

	virtual void Equip( CBaseCombatCharacter *pOwner );

protected:
	virtual bool ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target );
	virtual bool StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration );
	virtual CBaseEntity *GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType );
	CBaseEntity *FindPropUseTarget( CTerrorPlayer *pOwner, float flUseRange, float flUseTolerance, int iUseFlags );

private:
	EHANDLE m_hUseTarget;

#ifdef GAME_DLL
public:
	virtual void SetSpawner( CBaseEntity *pSpawner ) { m_hSpawner = pSpawner; }
	virtual CBaseEntity *GetSpawner( void ) { return m_hSpawner; }

	virtual int	 GetActionButtonMask( BackpackItemActionType actionType );
	virtual bool ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState );
	virtual void OnStopAction( CTerrorPlayer *player );
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target );

protected:
	virtual const char *GetPropName( void ) const = 0;
	virtual bool DropCarriedProp( bool bThrow );

private:
	bool ConvertToPhysObject( bool bThrow );
	CBaseEntity *CreatePhysObject();
	void UnequipAndDestroySelf();

	int m_iGlowState;
	EHANDLE m_hSpawner;
#endif
};


//--------------------------------------------------------------------------------------------------------
// Simple point entity that acts as a use target for players who have a physics prop equipped.
//--------------------------------------------------------------------------------------------------------
class CPointPropUseTarget : public CBaseEntity
{
public:
	DECLARE_CLASS( CPointPropUseTarget, CBaseEntity );
	DECLARE_NETWORKCLASS();

#ifdef GAME_DLL
	DECLARE_DATADESC();

	virtual int UpdateTransmitState();

	void OnUseCancelled( void );
	void OnUseFinished( void );

	void InputActivate(inputdata_t &data);
	void InputDeactivate(inputdata_t &data);
#else
	virtual bool IsAbleToGlow( void );
#endif
	virtual void Spawn( void );
	CBaseEntity *GetGasNozzle() { return m_hGasNozzle.Get(); }

	void OnUseStarted( CBaseEntity *pEnt );
	virtual int	ObjectCaps( void ) ;
	void SetUseActionOwner( CBaseEntity *pEnt );
	CBaseEntity *GetUseActionOwner( void );
	bool CanUse( void );

private:
	CNetworkVar( EHANDLE, m_useActionOwner );	// Player who is performing an action on me
	CNetworkVar( EHANDLE, m_hGasNozzle );

	int m_iCaps;
	bool m_bActive;
#ifdef GAME_DLL
	COutputEvent m_onUseStarted;
	COutputEvent m_onUseCancelled;
	COutputEvent m_onUseFinished;

	string_t m_sGasNozzleName;
#endif
};

#define SF_TARGET_USEABLE_BY_GASCAN	1
#define SF_TARGET_USEABLE_BY_COLA	2

// Custom flags for point_prop_use_target
#define FCAP_PROP_USE_GASCAN	0x01000000
#define FCAP_PROP_USE_COLA		0x02000000

#endif // WEAPON_CARRIED_PROP_H
