//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef CS_WEAPON_PARSE_H
#define CS_WEAPON_PARSE_H
#ifdef _WIN32
#pragma once
#endif


#include "weapon_parse.h"
#include "networkvar.h"
#include "tier1/tokenset.h"


//--------------------------------------------------------------------------------------------------------
enum CSWeaponType
{	
	WEAPONTYPE_PISTOL = 0,
	WEAPONTYPE_SUBMACHINEGUN,
	WEAPONTYPE_RIFLE,
	WEAPONTYPE_SHOTGUN,
	WEAPONTYPE_SNIPER_RIFLE,
	WEAPONTYPE_MACHINEGUN,
	WEAPONTYPE_C4,
	WEAPONTYPE_GRENADE,
	WEAPONTYPE_HEALING,
	WEAPONTYPE_REVIVING,
	WEAPONTYPE_MELEE,
	WEAPONTYPE_CHAINSAW,
	WEAPONTYPE_GRENADE_LAUNCHER,
	WEAPONTYPE_CARRIED_PROP,
	WEAPONTYPE_CLAW,
	WEAPONTYPE_UPGRADEPACK,
	WEAPONTYPE_UNKNOWN
};


//--------------------------------------------------------------------------------------------------------
enum CSWeaponID
{
	// WARNING!! IF YOU CHANGE THESE YOU MUST EDIT THE APPROPRIATE ENTRIES IN "scripts/instructor_lessons.txt"!

	// NOTE!!!! IF YOU CHANGE THESE, YOU MUST ALSO KEEP s_WeaponAliasInfo and WeaponNames (BOTH FOUND IN weapon_cbase.cpp) UP TO DATE!!!!

	WEAPON_NONE = 0,

	WEAPON_PISTOL,
	WEAPON_SMG,
	WEAPON_PUMPSHOTGUN,
	WEAPON_AUTOSHOTGUN,
	WEAPON_RIFLE,
	WEAPON_HUNTING_RIFLE,
	WEAPON_SMG_SILENCED,
	WEAPON_SHOTGUN_CHROME,
	WEAPON_RIFLE_DESERT,
	WEAPON_SNIPER_MILITARY,
	WEAPON_SHOTGUN_SPAS,

	WEAPON_FIRST_AID_KIT,
	WEAPON_MOLOTOV,
	WEAPON_PIPE_BOMB,
	WEAPON_PAIN_PILLS,
	WEAPON_GASCAN,
	WEAPON_PROPANETANK,
	WEAPON_OXYGENTANK,

	WEAPON_MELEE,
	WEAPON_CHAINSAW,
	WEAPON_GRENADE_LAUNCHER,

	WEAPON_AMMO_PACK,
	WEAPON_ADRENALINE,
	WEAPON_DEFIBRILLATOR,	// add new weapons below here, so that we don't change the index in instructor messages
	WEAPON_VOMITJAR,

	WEAPON_RIFLE_AK47,

	WEAPON_GNOME,
	WEAPON_COLA_BOTTLES,
	WEAPON_FIREWORKCRATE,

	WEAPON_UPGRADEPACK_INCENDIARY,
	WEAPON_UPGRADEPACK_EXPLOSIVE,

	WEAPON_PISTOL_MAGNUM,

	// CS Weapons
	WEAPON_SMG_MP5,
	WEAPON_RIFLE_SG552,
	WEAPON_SNIPER_AWP,
	WEAPON_SNIPER_SCOUT,

	// DLC 1 weapons
	WEAPON_RIFLE_M60,

	/// Infected Weapons - could merge most of these into a single claw and switch model on the owner's zombie type
	WEAPON_TANK_CLAW,
	WEAPON_HUNTER_CLAW,
	WEAPON_CHARGER_CLAW,
	WEAPON_BOOMER_CLAW,
	WEAPON_SMOKER_CLAW,
	WEAPON_SPITTER_CLAW,
	WEAPON_JOCKEY_CLAW,

	FIRST_FAKE_WEAPON,

	// Move all these out of this enum
	WEAPON_MACHINEGUN = FIRST_FAKE_WEAPON,
	WEAPON_VOMIT,
	WEAPON_SPLAT,
	WEAPON_POUNCE,
	WEAPON_LOUNGE,
	WEAPON_PULL,
	WEAPON_CHOKE,
	WEAPON_ROCK,
	WEAPON_PHYSICS,
	WEAPON_AMMO,	// fake weapon - not tied to a class
	WEAPON_UPGRADE_ITEM,

	WEAPON_MAX,		// number of weapons weapon index
};

enum TerrorWeaponTier
{	
	WEAPON_TIER_UNDEFINED = 0,
	WEAPON_TIER_ONE,
	WEAPON_TIER_TWO,
};

//--------------------------------------------------------------------------------------------------------
extern const tokenset_t< CSWeaponType > s_weaponTypeInfo[];


//--------------------------------------------------------------------------------------------------------
CSWeaponType WeaponTypeFromWeaponID( CSWeaponID weaponID );


//--------------------------------------------------------------------------------------------------------
class CCSWeaponInfo : public FileWeaponInfo_t
{
public:
	DECLARE_CLASS_GAMEROOT( CCSWeaponInfo, FileWeaponInfo_t );
	
	CCSWeaponInfo();
	
	virtual void Parse( ::KeyValues *pKeyValuesData, const char *szWeaponName );

	virtual void Precache( void ) const;

	int GetRealWeaponPrice( void ) { return m_iWeaponPrice; }

	const char *GetResponseRulesName( void ) const { return m_szResponseRulesName; }
	const char *GetMuzzleFlashEffectName_1stPerson( void ) const { return m_szMuzzleFlashEffectName_1stPerson; }
	const char *GetMuzzleFlashEffectName_3rdPerson( void ) const { return m_szMuzzleFlashEffectName_3rdPerson; }
	const char *GetEjectBrassEffectName( void ) const { return m_szEjectBrassEffectName; }
	float GetMusicGunfireRate( void ) const { return m_flMusicDynamicSpeed; }

	const char *GetDisplayName( void ) const { return m_szDisplayName; }
	const char *GetDisplayNameAllCaps( void ) const { return m_szDisplayNameAllCaps; }

	CSWeaponType GetWeaponType( void ) const { return m_WeaponType; }
	TerrorWeaponTier GetWeaponTier( void ) const { return m_WeaponTier; }
 
	bool IsNewInL4D2( void ) const { return m_bNewInL4D2; }
	bool IsCSWeapon( void ) const { return m_bCSWeapon; }

public:

	float m_flMaxSpeed;			// How fast the player can run while this is his primary weapon.

	CSWeaponType m_WeaponType;

	int m_iTeam;				// Which team can have this weapon. TEAM_UNASSIGNED if both can have it.
	float m_flBotAudibleRange;	// How far away a bot can hear this weapon.
	float m_flArmorRatio;

	int	  m_iCrosshairMinDistance;
	int	  m_iCrosshairDeltaDistance;
	
	bool  m_bCanUseWithShield;
	
	char m_WrongTeamMsg[32];	// Reference to a string describing the error if someone tries to buy
								// this weapon but they're on the wrong team to have it.
								// Zero-length if no specific message for this weapon.

	char m_szAnimExtension[16];
	char m_szShieldViewModel[64];

	char m_szAddonModel[MAX_WEAPON_STRING];		// If this is set, it is used as the addon model. Otherwise, szWorldModel is used.
	char m_szAddonAttachment[MAX_WEAPON_STRING];

	int	  m_iMuzzleFlashStyle;
	float m_flMuzzleScale;
	
	// Parameters for FX_FireBullets:
	int		m_iPenetration;
	int		m_iDamage;
	float	m_flRange;
	float	m_flRangeModifier;
	int		m_iBullets;
	float	m_flCycleTime;

	// Variables that control how fast the weapon's accuracy changes as it is fired.
	bool	m_bAccuracyQuadratic;
	float	m_flAccuracyDivisor;
	float	m_flAccuracyOffset;
	float	m_flMaxInaccuracy;

	// Delay until the next idle animation after shooting.
	float	m_flTimeToIdleAfterFire;
	float	m_flIdleInterval;

	// TERROR
	float	m_flNoiseFactor;	///< A noise level produced when firing for things that detect noise.
   
	int		GetWeaponPrice( void );
	int		GetDefaultPrice( void );
	int		GetPrevousPrice( void );
	void	SetWeaponPrice( int iPrice ) { m_iWeaponPrice = iPrice; }
	void	SetDefaultPrice( int iPrice ) { m_iDefaultPrice = iPrice; }
	void	SetPreviousPrice( int iPrice ) { m_iPreviousPrice = iPrice; }
    
private:

	int m_iWeaponPrice;
	int m_iDefaultPrice;
	int m_iPreviousPrice;

	char	m_szResponseRulesName[MAX_WEAPON_STRING];
	char	m_szMuzzleFlashEffectName_1stPerson[MAX_WEAPON_STRING];
	char	m_szMuzzleFlashEffectName_3rdPerson[MAX_WEAPON_STRING];
	char	m_szEjectBrassEffectName[MAX_WEAPON_STRING];

	char	m_szDisplayName[MAX_WEAPON_STRING];
	char	m_szDisplayNameAllCaps[MAX_WEAPON_STRING];

	TerrorWeaponTier m_WeaponTier;
	float m_flMusicDynamicSpeed;

	bool	m_bNewInL4D2;
	bool	m_bCSWeapon;
};


#endif // CS_WEAPON_PARSE_H
