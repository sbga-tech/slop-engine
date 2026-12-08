//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Weapon data file parsing, shared by game & client dlls.
//
// $NoKeywords: $
//=============================================================================//

#ifndef MELEE_WEAPON_INFO_H
#define MELEE_WEAPON_INFO_H
#ifdef _WIN32
#pragma once
#endif

#include "weapon_parse.h"
#include "terrorplayeranimstate.h"

enum MeleeSwingDirection
{
	SWING_INVALID = -1,
	// Cardinals
	SWING_N	= 0,
	SWING_S,
	SWING_E,
	SWING_W,
	// Inter-cardinals
	SWING_NE,
	SWING_SE,
	SWING_SW,
	SWING_NW,
};


struct melee_anim_t
{
	Activity		m_vmActivity;		// The actual activity
	Activity		m_playerActivity;
	Activity		m_playerActivityIdle;
	MeleeSwingDirection	m_startDir;		// The direction the melee swing originates from
	MeleeSwingDirection	m_endDir;		// The direction the melee swing ends 
	float			m_startTime;	// Time where 'effective' anim begins
	float			m_endTime;		// Time where 'effective' anim ends
	float			m_duration;		// Length of the animation sequence in seconds. 
	bool			m_isPrimaryAttack;	// If false, secondary.
	bool			m_isStrongAttack;
	Vector			m_vecForceDir;						// force direction for ragdolls
};

class CUtlStringList;

//-----------------------------------------------------------------------------
// Melee weapon specific script file that layers over top of CTerrorMeleeWeapon to create a new melee weapon
//-----------------------------------------------------------------------------
class CMeleeWeaponInfo
{
public:
	CMeleeWeaponInfo( const char *pszWeaponName, KeyValues *pKeyValuesData );
	~CMeleeWeaponInfo();

public:

	void Clear( void );
	void Precache( void );
	MeleeSwingDirection GetDirectionEnumFromString( const char *pString );
	void ParseSwing( melee_anim_t *pAnim, KeyValues *pKey );
	virtual void Parse( const char *pszWeaponName, KeyValues *pKeyValuesData );
	const char *GetWeaponName() { return m_szWeaponName; }

#if defined( CLIENT_DLL )
	void LoadHudTextures( void );
	CHudTexture *GetSpriteActive( void );
#endif

public:	
	float m_flFireDelay;						// Time to delay between firing

	char m_szViewModel[MAX_WEAPON_STRING];		// View model of this weapon
	char m_szWorldModel[MAX_WEAPON_STRING];		// Model of this weapon seen carried by the player

	char m_szAddonAttachment[MAX_WEAPON_STRING];	// attachment on the player's back to use when this weapon is holstered
	Vector m_vecAddonOffset;
	QAngle m_vecAddonAngles;

	char m_szAnimationPrefix[MAX_WEAPON_PREFIX];// Prefix of the animations that should be used by the player carrying this weapon

	float m_flDamage;							// damage per hit
	int	m_iDamageFlags;							// DMG_SLICING, DMG_CRUSH etc

	int m_iRumbleEffect;						// Which rumble effect to use when fired? (xbox)

	bool m_bDecapitates;

	char m_szActivityIdle[MAX_WEAPON_STRING];
	char m_szActivityWalk[MAX_WEAPON_STRING];
	char m_szActivityRun[MAX_WEAPON_STRING];
	char m_szActivityCrouchIdle[MAX_WEAPON_STRING];
	char m_szActivityCrouchWalk[MAX_WEAPON_STRING];
	char m_szActivityCrouchRun[MAX_WEAPON_STRING];
	char m_szActivityIdleInjured[MAX_WEAPON_STRING];
	char m_szActivityWalkInjured[MAX_WEAPON_STRING];
	char m_szActivityRunInjured[MAX_WEAPON_STRING];
	char m_szActivityIdleCalm[MAX_WEAPON_STRING];
	char m_szActivityWalkCalm[MAX_WEAPON_STRING];
	char m_szActivityRunCalm[MAX_WEAPON_STRING];
	char m_szActivityJump[MAX_WEAPON_STRING];
	char m_szActivityDeploy[MAX_WEAPON_STRING];
	char m_szActivityShove[MAX_WEAPON_STRING];

	// Sound blocks
	char m_aShootSounds[NUM_SHOOT_SOUND_TYPES][MAX_WEAPON_STRING];	

	CUtlVector< melee_anim_t >m_PrimaryAttacks;
	CUtlVector< melee_anim_t >m_SecondaryAttacks;

	PlayerAnimEvent_t m_PlayerAnimEvent;		// player animation to trigger when the player attacks
	float m_flWeaponIdleTime;					// time before the weapon enters it's idle animation phase

#if defined( CLIENT_DLL)
	// HudIcons
	char m_szSpriteActiveName[MAX_WEAPON_STRING];
	CHudTexture	*m_pSpriteActive;
#endif

private:
	char m_szWeaponName[MAX_WEAPON_STRING];		// unique identifier for this weapon, derived from the script file name
};

typedef int MELEE_WEAPON_INFO_HANDLE;

#define MAX_MELEE_WEAPONS	16

class CMeleeWeaponInfoStore : public CAutoGameSystem
{
public:
	CMeleeWeaponInfoStore();
	~CMeleeWeaponInfoStore();

	void LoadScripts( bool bReload );
	void Precache( void );
	void DumpWeapons( void );

	MELEE_WEAPON_INFO_HANDLE GetInfoHandle( const char *pszWeaponName );
	MELEE_WEAPON_INFO_HANDLE GetInvalidHandle( void );

	CMeleeWeaponInfo *GetMeleeWeaponInfo( MELEE_WEAPON_INFO_HANDLE handle );

	// Methods of IGameSystem
	virtual void LevelInitPreEntity( void );
	virtual void LevelInitPostEntity( void );

	// Used to enumerate melee weapons, do not store these indeces for later reference - FIXME
	int GetFirstIndex( void );
	int GetNextIndex( int prev );
	int GetInvalidIndex( void );
	CMeleeWeaponInfo *GetMeleeWeaponByIndex( int i );

	MELEE_WEAPON_INFO_HANDLE GetRandomMeleeWeapon( void );

#ifdef GAME_DLL
	void LoadScriptsFromManifest( CUtlStringList *pVecAllowedWeapons );
	void LoadScriptsFromDir( CUtlStringList *pVecAllowedWeapons );
#else
	void LoadScriptsFromStringTable( void );
#endif

private:
	void DeleteAllInfo( void );

	void RegisterMeleeWeaponType( const char *pszWeaponName, KeyValues *pkvInfo );

	MELEE_WEAPON_INFO_HANDLE HandleForWeaponName( const char *pszWeaponName, bool bCreateIfNotPresent = false );

private:
	CUtlMap< MELEE_WEAPON_INFO_HANDLE, CMeleeWeaponInfo *, int > m_InfoMap;
	CUtlVector< string_t > m_WeaponNames;

};

extern CMeleeWeaponInfoStore g_MeleeWeaponInfoStore;

#define ADDON_MODEL_MELEE_FLAG	0x40

#endif //MELEE_WEAPON_INFO_H
