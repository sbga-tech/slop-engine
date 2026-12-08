// GasCan.h
// Copyright (c) 2008 Valve Corporation.

#ifndef WEAPON_GASCAN_H
#define WEAPON_GASCAN_H

#include "carriedpropweapon.h"

#ifdef CLIENT_DLL

#define CGasCan C_GasCan

#endif

class CGasCan : public CCarriedPropWeapon 
{
public:
	DECLARE_CLASS( CGasCan, CCarriedPropWeapon );
	DECLARE_NETWORKCLASS();
	DECLARE_PREDICTABLE();
	DECLARE_ACTTABLE();

	CGasCan() {}

	virtual CSWeaponID	GetWeaponID( void ) const		{ return WEAPON_GASCAN; }

	virtual Activity	TranslateViewmodelActivity( Activity vmActivity ) const;
	virtual Activity	GetDeployActivity( void );
	virtual void		SetViewModel();

	virtual float		GetActionDuration( void );

	virtual bool		ShouldHideWeapon( void ) const { return false; }

	virtual UsePriorityType	GetUsePriority( CBaseEntity *pActivator ) 	{ return USE_PRIORITY_HIGH; }

protected:
	virtual bool ShouldStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target );
	virtual bool StartAction( BackpackItemActionType actionType, BackpackItemActionTrigger triggerType );
	virtual void OnStartAction( BackpackItemActionType actionType, CTerrorPlayer *player, CBaseEntity *target, float flActionDuration );
	virtual CBaseEntity *GetTargetEntity( CTerrorPlayer *pOwner, BackpackItemActionType actionType );

private:
	bool	m_bUseTargetOccupied;

#ifdef GAME_DLL
public:
	DECLARE_DATADESC();

	virtual TerrorPlayerUseAction GetUseAction( void ) const;

	virtual void	Spawn( void );
	virtual void	Equip( CBaseCombatCharacter *pOwner );
	virtual int		OnTakeDamage( const CTakeDamageInfo &info );
	virtual void	Event_Killed( const CTakeDamageInfo &info );
	virtual void	Ignite( float flFlameLifetime, bool bNPCOnly = true, float flSize = 0.0f, bool bCalledByLevelDesigner = false );
	virtual void	ItemPostFrame( void );
	virtual float	GetWeaponThrowForce( void ) const;

	COutputEvent	m_OnKilled;

	virtual void	SetSpawner( CBaseEntity *pSpawner );
	bool			IsVulnerableToSpit() { return m_bVulnerableToSpit; }

protected:
	virtual const char *GetPropName( void ) const;
	virtual bool DropCarriedProp( bool bThrow );

	virtual bool ShouldContinueAction( CTerrorPlayer *player, CBaseEntity *target, int iButtonState );
	virtual void OnStopAction( CTerrorPlayer *player );
	virtual void OnActionComplete( CTerrorPlayer *player, CBaseEntity *target );

	void ClearDetonateTimer();

private:
	float	m_flSpawnTime;
	float	m_flLastNoiseTime;
	bool	m_bHasBeenPickedUp;
	float	m_flDetonateTime;
	bool	m_bVulnerableToSpit;
#endif
};


#endif // WEAPON_GASCAN_H
