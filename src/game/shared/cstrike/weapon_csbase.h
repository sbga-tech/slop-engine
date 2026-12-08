//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef WEAPON_CSBASE_H
#define WEAPON_CSBASE_H
#ifdef _WIN32
#pragma once
#endif


#include "terrorplayeranimstate.h"
#include "cs_weapon_parse.h"
#include "terror/weapons/weaponactivities.h"


#if defined( CLIENT_DLL )
	#define CWeaponCSBase C_WeaponCSBase
#endif

extern int  ClassnameToWeaponID( const char *classname );
CSWeaponID SpawnNameToWeaponID( const char *spawnname );
const char *WeaponIDToClassname( CSWeaponID weaponID );
extern int	AliasToWeaponID( const char *alias );
extern const char *WeaponIDToAlias( int id );

#define SHIELD_VIEW_MODEL "models/weapons/v_shield.mdl"
#define SHIELD_WORLD_MODEL "models/weapons/w_shield.mdl"

#ifdef CLIENT_DLL
	#define CCSPlayer C_CSPlayer
	class C_CSPlayer;
#else
	class CCSPlayer;
#endif

#ifndef TERROR
// These are the names of the ammo types that go in the CAmmoDefs and that the 
// weapon script files reference.
#define BULLET_PLAYER_50AE		"BULLET_PLAYER_50AE"
#define BULLET_PLAYER_762MM		"BULLET_PLAYER_762MM"
#define BULLET_PLAYER_556MM		"BULLET_PLAYER_556MM"
#define BULLET_PLAYER_556MM_BOX	"BULLET_PLAYER_556MM_BOX"
#define BULLET_PLAYER_338MAG	"BULLET_PLAYER_338MAG"
#define BULLET_PLAYER_9MM		"BULLET_PLAYER_9MM"
#define BULLET_PLAYER_BUCKSHOT	"BULLET_PLAYER_BUCKSHOT"
#define BULLET_PLAYER_45ACP		"BULLET_PLAYER_45ACP"
#define BULLET_PLAYER_357SIG	"BULLET_PLAYER_357SIG"
#define BULLET_PLAYER_57MM		"BULLET_PLAYER_57MM"
#define AMMO_TYPE_HEGRENADE		"AMMO_TYPE_HEGRENADE"
#define AMMO_TYPE_FLASHBANG		"AMMO_TYPE_FLASHBANG"
#define AMMO_TYPE_SMOKEGRENADE	"AMMO_TYPE_SMOKEGRENADE"
#endif

#define CROSSHAIR_CONTRACT_PIXELS_PER_SECOND	7.0f

// Given an ammo type (like from a weapon's GetPrimaryAmmoType()), this compares it
// against the ammo name you specify.
// MIKETODO: this should use indexing instead of searching and strcmp()'ing all the time.
bool IsAmmoType( int iAmmoType, const char *pAmmoName );

typedef enum
{
	Primary_Mode = 0,
	Secondary_Mode,
} CSWeaponMode;

// Class can be asked for the response rules name of the weapon that it represents
class IResponseRulesWeaponSource
{
public:
	virtual const char *GetResponseRulesWeaponName( void ) const = 0;
};

#if defined( CLIENT_DLL )

	//--------------------------------------------------------------------------------------------------------------
	/**
	*  Returns the client's ID_* value for the currently owned weapon, or ID_NONE if no weapon is owned
	*/
	CSWeaponID GetClientWeaponID( bool primary );

#endif

//--------------------------------------------------------------------------------------------------------------
CCSWeaponInfo * GetWeaponInfo( CSWeaponID weaponID );


class CWeaponCSBase : public CBaseCombatWeapon
{
public:
	DECLARE_CLASS( CWeaponCSBase, CBaseCombatWeapon );
	DECLARE_NETWORKCLASS(); 
	DECLARE_PREDICTABLE();

	CWeaponCSBase();
	virtual ~CWeaponCSBase();

	#ifdef GAME_DLL
		DECLARE_DATADESC();

		virtual void CheckRespawn();
		virtual CBaseEntity* Respawn();
		
		virtual const Vector& GetBulletSpread();
		virtual float	GetDefaultAnimSpeed();

		virtual void	BulletWasFired( const Vector &vecStart, const Vector &vecEnd );
		virtual bool	ShouldRemoveOnRoundRestart();
		virtual bool	DefaultReload( int iClipSize1, int iClipSize2, int iActivity );

		void SendReloadEvents();

		void Materialize();
		void AttemptToMaterialize();
		virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

		virtual bool IsRemoveable();

		// TERROR:
		void FlagForRemoval( void );
		void RemovalThink( void );

	#endif

		// TERROR:
	virtual bool IsHelpingHandExtended( void ) const { return false; }
	virtual bool CanPlayerTouch( CCSPlayer *player );
#if defined( TERROR ) && !defined( CLIENT_DLL )
	void AllowPlayerTouches( bool val ) { m_allowPlayerTouches = val; }
	virtual bool ArePlayerTouchesAllowed( void ) const { return m_allowPlayerTouches; }
#endif

	virtual bool IsAttacking( void ) const	{ return false; }	// TERROR: can we attack yet?

	virtual bool	Holster( CBaseCombatWeapon *pSwitchingTo );
	virtual void	AddViewmodelBob( CBaseViewModel *viewmodel, Vector &origin, QAngle &angles );
	virtual	float	CalcViewmodelBob( void );
	// All predicted weapons need to implement and return true
	virtual bool	IsPredicted() const;

	virtual Activity WeaponTranslateMainActivity( Activity actDesired ){ return actDesired; }
	virtual Activity GetWeaponFireActivity( PlayerAnimEvent_t animEvent, Activity mainActivity );
	virtual Activity GetWeaponReloadActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_RELOAD_RIFLE; }
	virtual Activity GetWeaponDeployActivity( PlayerAnimEvent_t animEvent, Activity mainActivity ){ return ACT_DEPLOY_RIFLE; }

	// Pistols reset m_iShotsFired to 0 when the attack button is released.
	bool			IsPistol() const;

	// Is this an awp?
	virtual bool	IsAwp() const;

	virtual bool CanZoom( void ) const { return false; }	// Reacts to Zoom button
	virtual bool HasScope( void ) const { return CanZoom(); }	// Reacts to Zoom button
	virtual void CycleZoom( void )	{}						// Zoom button pressed, cycle through levels.

	CCSPlayer* GetPlayerOwner() const;

	virtual float GetMaxSpeed() const;	// What's the player's max speed while holding this weapon.

	// Get CS-specific weapon data.
	CCSWeaponInfo const	&GetCSWpnData() const;

	// Get specific CS weapon ID (ie: WEAPON_AK47, etc)
	virtual CSWeaponID GetWeaponID( void ) const		{ return WEAPON_NONE; }

	// return true if this weapon is an instance of the given weapon type (ie: "IsA" WEAPON_GLOCK)
	bool IsA( CSWeaponID id ) const						{ return GetWeaponID() == id; }

	// what kind of weapon is this?
	CSWeaponType GetWeaponType( void ) const			{ return GetCSWpnData().m_WeaponType; }

	// return true if this weapon has a silencer equipped
	virtual bool IsSilenced( void ) const				{ return false; }

	virtual void SetWeaponModelIndex( const char *pName );
	virtual void OnPickedUp( CBaseCombatCharacter *pNewOwner );

	virtual const char *GetPlayerModel( void ) const { return GetWorldModel(); }

	// hide the first aid kit when healing eg
	virtual bool ShouldHideWeapon( void ) const { return false; }

	virtual bool CanWeaponBeAbsorbedBySpawn( void ) const;

public:
	#if defined( CLIENT_DLL )
		// TERROR:
		virtual bool InSameTeam( C_BaseEntity *other );
		virtual UseType GetUseType( CBaseEntity *pActivator );
		virtual wchar_t *GetUseString( CBaseEntity *pActivator );

		virtual bool	ShouldDrawThisOrWorldModelClone( void );
		virtual void	ProcessMuzzleFlashEvent();
		virtual void	EjectBrass( void );
		virtual bool	ShouldPredict();

		virtual void	DrawCrosshair();
		virtual void	ClearCrosshair();
		virtual void	ResetCrosshair();

		virtual bool HasWeaponTimerHud(){ return false; }
		virtual float GetWeaponTimerHudPercent(){ return 0.0f; }
		virtual void GetWeaponTimerHudTextureNames(const char **baseTextureName, const char **progressTextureName){*baseTextureName = NULL; *progressTextureName = NULL;}

		virtual void	OnDataChanged( DataUpdateType_t type );

		virtual int		GetMuzzleAttachment( void );
		virtual int		GetShellAttachment( void );
		virtual bool	HideViewModelWhenZoomed( void ) { return true; }

		float			m_flCrosshairDistance;
		int				m_iAmmoLastCheck;
		int				m_iAlpha;
		int				m_iScopeTextureID;
		int				m_iCrosshairTextureID; // for white additive texture

	#else

		virtual bool	Reload();
		virtual void	Spawn();
		virtual bool	KeyValue( const char *szKeyName, const char *szValue );

		virtual bool PhysicsSplash( const Vector &centerPoint, const Vector &normal, float rawSpeed, float scaledSpeed );

		virtual float GetWeaponThrowForce( void ) const { return 64.0f; }

	#endif

	bool IsUseable();
	virtual bool	CanDeploy( void );
	virtual void	UpdateShieldState( void );
	virtual bool	SendWeaponAnim( int iActivity );
	virtual void	SecondaryAttack( void );
	virtual bool	HasSecondaryAttack( void );
	virtual void	Precache( void );
	virtual Activity GetDeployActivity( void );
	virtual bool	DefaultDeploy( char *szViewModel, char *szWeaponModel, int iActivity, char *szAnimExt );
	virtual void 	DefaultTouch( CBaseEntity *pOther );	// default weapon touch
	virtual bool	DefaultPistolReload();
	virtual bool	DeployResetsAttackTime() {return true;}// Most weapons are ready to fire as soon as they are deployed.
	virtual bool	CanBeDropped( void ) const { return true; }

	virtual bool	Deploy();
	virtual void	Drop( const Vector &vecVelocity );
	virtual bool	ShouldDropBehind() { return true; }
	bool PlayEmptySound();
	virtual void	ItemPostFrame();

	virtual const char		*GetViewModel( int viewmodelindex = 0 ) const;


	bool	m_bDelayFire;			// This variable is used to delay the time between subsequent button pressing.
	float	m_flAccuracy;
	
	void SetExtraAmmoCount( int count ) 
	{ 
		Assert( count >= 0 );
		m_iExtraPrimaryAmmo = count; 
	}
	int GetExtraAmmoCount( void ) { return m_iExtraPrimaryAmmo; }

	virtual bool IsWeaponUpgraded( void ) { return false; }

private:

	float	m_flDecreaseShotsFired;

	CWeaponCSBase( const CWeaponCSBase & );

	CNetworkVar( int, m_iExtraPrimaryAmmo ); // TERROR - networking this

	float	m_nextPrevOwnerTouchTime;
	CCSPlayer *m_prevOwner;

	int m_iDefaultExtraAmmo;

#if defined( TERROR ) && !defined( CLIENT_DLL )
	bool m_allowPlayerTouches;
#endif
};

// TERROR: track dropped weapons
#ifdef GAME_DLL
extern CUtlVector< CWeaponCSBase * > TheWeapons;
#endif // GAME_DLL

inline bool CWeaponCSBase::HasSecondaryAttack( void )
{
	return true;
}

#endif // WEAPON_CSBASE_H
