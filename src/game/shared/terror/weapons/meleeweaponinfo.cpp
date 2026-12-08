//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Weapons Resource implementation
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "meleeweaponinfo.h"
#include "filesystem.h"
#include "bot/shared_util.h"	//clonestring
#include "activitylist.h"
#include "terrorgamerules.h"
#include "gamestringpool.h"

#if defined( GAME_DLL )
#include "director_itemmanager.h"
#include "networkstringtable_gamedll.h"
#else
#include "networkstringtable_clientdll.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------
// FileWeaponInfo_t implementation.
//-----------------------------------------------------------------------------

CMeleeWeaponInfo::CMeleeWeaponInfo( const char *pszWeaponName, KeyValues *pKeyValuesData )
{
	m_szWeaponName[0] = 0;

	Clear();
	Parse( pszWeaponName, pKeyValuesData );
}

CMeleeWeaponInfo::~CMeleeWeaponInfo()
{
	m_PrimaryAttacks.Purge();
	m_SecondaryAttacks.Purge();
}

void CMeleeWeaponInfo::Clear( void )
{
	// do not reset m_szWeaponName here

	m_flFireDelay = 0.0f;

	m_szViewModel[0] = 0;
	m_szWorldModel[0] = 0;
	m_szAnimationPrefix[0] = 0;
	m_szAddonAttachment[0] = 0;
	m_vecAddonOffset = vec3_origin;
	m_vecAddonAngles = vec3_angle;

	m_flDamage = 1;
	m_iDamageFlags = DMG_MELEE;						// DMG_SLICING, DMG_CRUSH etc

	m_iRumbleEffect = -1;

	m_bDecapitates = false;

	m_szActivityIdle[0] = 0;
	m_szActivityWalk[0] = 0;
	m_szActivityRun[0] = 0;
	m_szActivityCrouchIdle[0] = 0;
	m_szActivityCrouchRun[0] = 0;
	m_szActivityIdleInjured[0] = 0;
	m_szActivityWalkInjured[0] = 0;
	m_szActivityRunInjured[0] = 0;
	m_szActivityIdleCalm[0] = 0;
	m_szActivityWalkCalm[0] = 0;
	m_szActivityRunCalm[0] = 0;
	m_szActivityJump[0] = 0;
	m_szActivityDeploy[0] = 0;
	m_szActivityShove[0] = 0;

	memset( m_aShootSounds, 0, sizeof( m_aShootSounds ) );

	m_PlayerAnimEvent = PLAYERANIMEVENT_MELEE_SWEEP;

	m_flWeaponIdleTime = 0.0f;

	m_PrimaryAttacks.RemoveAll();
	m_SecondaryAttacks.RemoveAll();

#if defined( CLIENT_DLL )
	m_szSpriteActiveName[0] = 0;
	m_pSpriteActive = NULL;
#endif
}

void CMeleeWeaponInfo::Precache( void )
{

#if defined( GAME_DLL )
	if ( *m_szViewModel )
		CBaseEntity::PrecacheModel( m_szViewModel );

	if ( *m_szWorldModel )
		CBaseEntity::PrecacheModel( m_szWorldModel );

	for ( int i=0; i<NUM_SHOOT_SOUND_TYPES; i++ )
	{
		if ( *m_aShootSounds[i] )
			CBaseEntity::PrecacheScriptSound( m_aShootSounds[i] );
	}
#else

	LoadHudTextures();

#endif
}

MeleeSwingDirection CMeleeWeaponInfo::GetDirectionEnumFromString( const char *pString )
{
	if( !V_stricmp( pString, "N" ) )
		return SWING_N;
	if( !V_stricmp( pString, "S" ) )
		return SWING_S;
	if( !V_stricmp( pString, "E" ) )
		return SWING_E;
	if( !V_stricmp( pString, "W" ) )
		return SWING_W;

	if( !V_stricmp( pString, "NW" ) )
		return SWING_NW;
	if( !V_stricmp( pString, "SW" ) )
		return SWING_SW;
	if( !V_stricmp( pString, "NE" ) )
		return SWING_NE;
	if( !V_stricmp( pString, "SE" ) )
		return SWING_SE;

	return SWING_INVALID;
}

void CMeleeWeaponInfo::ParseSwing( melee_anim_t *pAnim, KeyValues *pKey )
{
	pAnim->m_vmActivity = (Activity)ActivityList_IndexForName( pKey->GetString( "activity", "ACT_INVALID" ) );
	pAnim->m_playerActivity = (Activity)ActivityList_IndexForName( pKey->GetString( "player_activity", "ACT_INVALID" ) );
	pAnim->m_playerActivityIdle = (Activity)ActivityList_IndexForName( pKey->GetString( "player_activity_idle", "ACT_INVALID" ) );
	pAnim->m_startTime = pKey->GetFloat( "starttime", 0.0f );
	pAnim->m_endTime = pKey->GetFloat( "endtime", 0.0f );
	pAnim->m_duration = pKey->GetFloat( "duration", 1.0f );
	pAnim->m_startDir = GetDirectionEnumFromString( pKey->GetString( "startdir", "E" ) );
	pAnim->m_endDir = GetDirectionEnumFromString( pKey->GetString( "enddir", "W" ) );

	ParseVector( pKey, "force_dir", pAnim->m_vecForceDir );
}

void CMeleeWeaponInfo::Parse( const char *pszWeaponName, KeyValues *pKeyValuesData )
{
	Q_strncpy( m_szWeaponName, pszWeaponName, sizeof(m_szWeaponName) );

	m_flFireDelay = pKeyValuesData->GetFloat( "refire_delay", 1.0f );

	Q_strncpy( m_szViewModel, pKeyValuesData->GetString( "viewmodel" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szWorldModel, pKeyValuesData->GetString( "playermodel" ), MAX_WEAPON_STRING );

	Q_strncpy( m_szAddonAttachment, pKeyValuesData->GetString( "addon_attachment", "melee" ), MAX_WEAPON_STRING );
	ParseVector( pKeyValuesData, "addon_offset", m_vecAddonOffset );
	ParseAngles( pKeyValuesData, "addon_angles", m_vecAddonAngles );

	Q_strncpy( m_szAnimationPrefix, pKeyValuesData->GetString( "anim_prefix" ), MAX_WEAPON_STRING );

	m_flDamage = pKeyValuesData->GetInt( "damage", 1 );
	m_iDamageFlags = pKeyValuesData->GetInt( "damage_flags", DMG_GENERIC ) | DMG_MELEE;

	m_iRumbleEffect = pKeyValuesData->GetInt( "rumble_effect", -1 );

	m_bDecapitates = pKeyValuesData->GetBool( "decapitates" );

	Q_strncpy( m_szActivityIdle, pKeyValuesData->GetString( "activity_idle" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityWalk, pKeyValuesData->GetString( "activity_walk" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityRun, pKeyValuesData->GetString( "activity_run" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityCrouchIdle, pKeyValuesData->GetString( "activity_crouchidle" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityCrouchWalk, pKeyValuesData->GetString( "activity_crouchwalk" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityCrouchRun, pKeyValuesData->GetString( "activity_crouchwalk" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityIdleInjured, pKeyValuesData->GetString( "activity_idleinjured" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityWalkInjured, pKeyValuesData->GetString( "activity_walkinjured" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityRunInjured, pKeyValuesData->GetString( "activity_runinjured" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityIdleCalm, pKeyValuesData->GetString( "activity_idlecalm" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityWalkCalm, pKeyValuesData->GetString( "activity_walkcalm" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityRunCalm, pKeyValuesData->GetString( "activity_runcalm" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityJump, pKeyValuesData->GetString( "activity_jump" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityDeploy, pKeyValuesData->GetString( "activity_deploy" ), MAX_WEAPON_STRING );
	Q_strncpy( m_szActivityShove, pKeyValuesData->GetString( "activity_shove" ), MAX_WEAPON_STRING );

	// Now read the weapon sounds
	memset( m_aShootSounds, 0, sizeof( m_aShootSounds ) );
	KeyValues *pSoundData = pKeyValuesData->FindKey( "SoundData" );
	if ( pSoundData )
	{
		for ( int i = EMPTY; i < NUM_SHOOT_SOUND_TYPES; i++ )
		{
			const char *soundname = pSoundData->GetString( pWeaponSoundCategories[i] );
			if ( soundname && soundname[0] )
			{
				Q_strncpy( m_aShootSounds[i], soundname, MAX_WEAPON_STRING );
			}
		}
	}

	m_PlayerAnimEvent = (PlayerAnimEvent_t )pKeyValuesData->GetInt( "player_anim_event", PLAYERANIMEVENT_MELEE );

	m_flWeaponIdleTime = pKeyValuesData->GetFloat( "weapon_idle_time", 2.0f );

	// Parse primary attacks
	KeyValues *pAttacksBlock = pKeyValuesData->FindKey( "primaryattacks" );
	if( pAttacksBlock != NULL )
	{
		melee_anim_t meleeAttack;

		for( KeyValues *pKey = pAttacksBlock->GetFirstTrueSubKey() ; pKey ; pKey = pKey->GetNextTrueSubKey() )
		{
			ParseSwing( &meleeAttack, pKey );
			meleeAttack.m_isPrimaryAttack = true;
			meleeAttack.m_isStrongAttack = false;
			m_PrimaryAttacks.AddToTail( meleeAttack );
		}
	}

	// Parse secondary attacks
	pAttacksBlock = pKeyValuesData->FindKey( "secondaryattacks" );
	if( pAttacksBlock != NULL )
	{
		melee_anim_t meleeAttack;

		for( KeyValues *pKey = pAttacksBlock->GetFirstTrueSubKey() ; pKey ; pKey = pKey->GetNextTrueSubKey() )
		{
			ParseSwing( &meleeAttack, pKey );
			meleeAttack.m_isPrimaryAttack = false;
			meleeAttack.m_isStrongAttack = false;
			m_SecondaryAttacks.AddToTail( meleeAttack );
		}
	}

#if defined( CLIENT_DLL )
	// Parse hud icons
	Q_strncpy( m_szSpriteActiveName, pKeyValuesData->GetString( "sprite_active" ), MAX_WEAPON_STRING );
	// weaponresource will reconcile this with an entry in mod_textures later on
#endif
}

#if defined( CLIENT_DLL )
void FreeHudTextureList( CUtlDict< CHudTexture *, int >& list );

void CMeleeWeaponInfo::LoadHudTextures( void )
{	
	m_pSpriteActive = HudIcons().GetIcon( m_szSpriteActiveName );
	if ( !m_pSpriteActive )
	{
		// Adding support for putting the icon info into the weapon script (useful for addons)
		char sz[128];
		Q_snprintf(sz, sizeof( sz ), "scripts/melee/%s", m_szWeaponName );

		CUtlDict< CHudTexture *, int > tempList;
		::LoadHudTextures( tempList, sz, g_pGameRules->GetEncryptionKey() );

		if ( !tempList.Count() )
			return;

		int idx = tempList.Find( "sprite_active" );
		if ( idx != tempList.InvalidIndex() )
		{
			m_pSpriteActive = HudIcons().AddUnsearchableHudIconToList( *(tempList[ idx ]) );
		}

		FreeHudTextureList( tempList );
	}
}

CHudTexture *CMeleeWeaponInfo::GetSpriteActive( void )
{
	return m_pSpriteActive;
}

#endif // CLIENT_DLL

//============================================================================

CMeleeWeaponInfoStore::CMeleeWeaponInfoStore() : CAutoGameSystem( "MeleeWeaponInfoStore" )
{
	SetDefLessFunc( m_InfoMap );
}

CMeleeWeaponInfoStore::~CMeleeWeaponInfoStore()
{
	DeleteAllInfo();
}

void CMeleeWeaponInfoStore::LevelInitPreEntity( void )
{
#if defined( GAME_DLL )
	LoadScripts( false );
#endif
}

void CMeleeWeaponInfoStore::LevelInitPostEntity( void )
{
#if defined( CLIENT_DLL )
	LoadScripts( false );
#endif

	Precache();
}

void CMeleeWeaponInfoStore::Precache( void )
{
	FOR_EACH_MAP_FAST( m_InfoMap, i )
	{
		m_InfoMap[i]->Precache();
	}
}

void CMeleeWeaponInfoStore::LoadScripts( bool bReload )
{
	MEM_ALLOC_CREDIT();
	DeleteAllInfo();

#if defined( GAME_DLL )
	// ask the mission file for the set of valid melee weapons
	CUtlStringList vecAllowedWeapons;

	if ( KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo() )
	{
		if ( char const *pszAllowedWeapons = pMissionInfo->GetString( "meleeweapons", NULL ) )
		{
			V_SplitString( pszAllowedWeapons, ";", vecAllowedWeapons );
		}
	}

	if ( engine->IsInCommentaryMode() )
	{
		// make sure the fireaxe can spawn
		vecAllowedWeapons.AddToTail( CloneString("fireaxe" ) );
	}

	if ( !Q_stricmp( TheDirector->GetGameMode(), "mutation5" ) )
	{
		vecAllowedWeapons.RemoveAll();
		vecAllowedWeapons.AddToTail( CloneString( "katana" ) );
	}

	if ( vecAllowedWeapons.Count() == 0 || IsX360() )
	{
		LoadScriptsFromManifest( &vecAllowedWeapons );
	}
	else
	{
		LoadScriptsFromDir( &vecAllowedWeapons );
	}
#else
	LoadScriptsFromStringTable();
#endif	
}

#ifdef GAME_DLL

void CMeleeWeaponInfoStore::LoadScriptsFromManifest( CUtlStringList *pVecAllowedWeapons )
{
	// load the manifest file
	KeyValues *manifest = new KeyValues( "meleeweaponinfo" );
	if ( manifest )
	{
		manifest->UsesEscapeSequences( true );
		if ( manifest->LoadFromFile( filesystem, "scripts/melee/melee_manifest.txt", "GAME" ) )
		{
			for ( KeyValues *sub = manifest->GetFirstSubKey(); sub != NULL ; sub = sub->GetNextKey() )
			{
				if ( !Q_stricmp( sub->GetName(), "file" ) )
				{
					char fileBase[512];
					Q_FileBase( sub->GetString(), fileBase, sizeof(fileBase) );

					if ( pVecAllowedWeapons->Count() > 0 )
					{
						bool bFound = false;
						int iCount = pVecAllowedWeapons->Count();
						for ( int i=0; i<iCount; i++ )
						{
							if ( !Q_strcmp( fileBase, pVecAllowedWeapons->Element(i) ) )
							{
								bFound = true;
								break;
							}
						}

						if ( !bFound )
						{
							continue;
						}
					}

					if ( !TheDirector->GetItemManager()->IsMeleeWeaponAllowedToExist( fileBase ) )
						continue;

					g_pStringTableMeleeWeapons->AddString( true, fileBase );

					KeyValues *pkvMeleeWeapon = new KeyValues( "meleeweapon" );
					if ( pkvMeleeWeapon )
					{
						if ( pkvMeleeWeapon->LoadFromFile( filesystem, sub->GetString(), "GAME" ) )
						{
							RegisterMeleeWeaponType( fileBase, pkvMeleeWeapon );
						}

						pkvMeleeWeapon->deleteThis();
					}			
				}
				else
				{
					Error( "Expecting 'file', got %s\n", sub->GetName() );
				}
			}
		}
		manifest->deleteThis();
	}
}

void CMeleeWeaponInfoStore::LoadScriptsFromDir( CUtlStringList *pVecAllowedWeapons )
{
	char buf[MAX_PATH];
	int iCount = pVecAllowedWeapons->Count();
	for ( int i=0;i<iCount;i++ )
	{
		const char *pszName = pVecAllowedWeapons->Element( i );

		if ( !TheDirector->GetItemManager()->IsMeleeWeaponAllowedToExist( pszName ) )
			continue;

		if ( pszName )
		{
			Q_snprintf( buf, sizeof(buf), "scripts/melee/%s.txt", pszName );

			KeyValues *pkvMeleeWeapon = new KeyValues( "meleeweapon" );
			if ( pkvMeleeWeapon )
			{
				if ( pkvMeleeWeapon->LoadFromFile( filesystem, buf, "GAME" ) )
				{
					RegisterMeleeWeaponType( pszName, pkvMeleeWeapon );
					g_pStringTableMeleeWeapons->AddString( true, pszName );
				}

				pkvMeleeWeapon->deleteThis();
			}
		}
	}
}

#else

void CMeleeWeaponInfoStore::LoadScriptsFromStringTable( void )
{
	if ( !g_pStringTableMeleeWeapons )
	{
		Error( "Melee weapons string table not initialized\n" );
		return;
	}

	char buf[MAX_PATH];
	int iCount = g_pStringTableMeleeWeapons->GetNumStrings();
	for ( int i=0;i<iCount;i++ )
	{
		const char *pszName = g_pStringTableMeleeWeapons->GetString( i );
		if ( pszName )
		{
			Q_snprintf( buf, sizeof(buf), "scripts/melee/%s.txt", pszName );

			KeyValues *pkvMeleeWeapon = new KeyValues( "meleeweapon" );
			if ( pkvMeleeWeapon )
			{
				if ( pkvMeleeWeapon->LoadFromFile( filesystem, buf, "GAME" ) )
				{
					RegisterMeleeWeaponType( pszName, pkvMeleeWeapon );
				}

				pkvMeleeWeapon->deleteThis();
			}
		}
	}
}

#endif

void CMeleeWeaponInfoStore::DeleteAllInfo( void )
{
	FOR_EACH_MAP( m_InfoMap, iter )
	{
		CMeleeWeaponInfo *pInfo = m_InfoMap.Element(iter);
		delete pInfo;
	}

	m_InfoMap.RemoveAll();
	m_WeaponNames.RemoveAll();
}

// Register the contents of a weapon script into our list. Makes a new entry or overwrites an existing one.
void CMeleeWeaponInfoStore::RegisterMeleeWeaponType( const char *pszWeaponName, KeyValues *pkvInfo )
{
	if ( !pszWeaponName || !pkvInfo )
		return;

	// Handle will exist if we have already registered this name
	MELEE_WEAPON_INFO_HANDLE handle = HandleForWeaponName( pszWeaponName, true );
	Assert( handle != GetInvalidHandle() );

	// See if the index is already used - unlikely
	int i = m_InfoMap.Find( handle );

	if ( i != m_InfoMap.InvalidIndex() )
	{
		// Hash collision of melee weapon names!!
		Assert( !"Tried to add a weapon with the same hash value for a handle as an existing weapon\n" );		
	}
	else
	{
		// This is a new weapon, add it to the list
		CMeleeWeaponInfo *pInfo = new CMeleeWeaponInfo( pszWeaponName, pkvInfo );
		if ( pInfo )
		{
			m_InfoMap.Insert( handle, pInfo );
		}
	}
}


void CMeleeWeaponInfoStore::DumpWeapons( void )
{
	FOR_EACH_MAP_FAST( m_InfoMap, i )
	{
		CMeleeWeaponInfo *pInfo = m_InfoMap.Element(i);
		if ( pInfo )
		{
			const char *pszWeaponName = pInfo->GetWeaponName();

			MELEE_WEAPON_INFO_HANDLE h = m_InfoMap.Key(i);

			Msg( "(%s)%d: %s (hash=%d) (%x)\n",
#if defined( CLIENT_DLL )
				"Client",
#else
				"Server",
#endif
				i, pszWeaponName, h, pInfo );
		}
	}
}

MELEE_WEAPON_INFO_HANDLE CMeleeWeaponInfoStore::HandleForWeaponName( const char *pszWeaponName, bool bCreateIfNotPresent /*= false*/ )
{
	string_t str = AllocPooledString( pszWeaponName );

	MELEE_WEAPON_INFO_HANDLE handle = m_WeaponNames.Find( str );
	if ( handle == GetInvalidHandle() )
	{
		if ( bCreateIfNotPresent )
		{
			return m_WeaponNames.AddToTail( str );
		}
		else
		{
			return GetInvalidHandle();
		}
	}

	return handle;
}

MELEE_WEAPON_INFO_HANDLE CMeleeWeaponInfoStore::GetInfoHandle( const char *pszWeaponName )
{
	MELEE_WEAPON_INFO_HANDLE handle = HandleForWeaponName( pszWeaponName, false );

	// Is this a valid and loaded weapon?
	if ( handle == GetInvalidHandle() || m_InfoMap.Find( handle ) == m_InfoMap.InvalidIndex() )
	{
		return GetInvalidHandle();
	}

	return handle;
}

MELEE_WEAPON_INFO_HANDLE CMeleeWeaponInfoStore::GetRandomMeleeWeapon( void )
{
	CUtlVector< MELEE_WEAPON_INFO_HANDLE > vecValidChoices;

	FOR_EACH_MAP_FAST( m_InfoMap, index )
	{
		vecValidChoices.AddToTail( index );
	}

	int iCount = vecValidChoices.Count();

	if ( iCount == 0 )
	{
		return GetInvalidHandle();
	}

	int selectedIndex = vecValidChoices.Element( RandomInt( 0, iCount-1 ) );

	return m_InfoMap.Key( selectedIndex );
}

MELEE_WEAPON_INFO_HANDLE CMeleeWeaponInfoStore::GetInvalidHandle( void )
{
	return m_WeaponNames.InvalidIndex();
}

int CMeleeWeaponInfoStore::GetFirstIndex( void )
{
	return m_InfoMap.FirstInorder();
}

int CMeleeWeaponInfoStore::GetNextIndex( int prev )
{
	return m_InfoMap.NextInorder( prev );
}

int CMeleeWeaponInfoStore::GetInvalidIndex( void )
{
	return m_InfoMap.InvalidIndex();
}

CMeleeWeaponInfo *CMeleeWeaponInfoStore::GetMeleeWeaponByIndex( int i )
{
	if ( i == GetInvalidIndex() )
		return NULL;

	return m_InfoMap.Element( i );
}

CMeleeWeaponInfo *CMeleeWeaponInfoStore::GetMeleeWeaponInfo( MELEE_WEAPON_INFO_HANDLE handle )
{
	int i = m_InfoMap.Find( handle );

	if ( i == m_InfoMap.InvalidIndex() )
		return NULL;

	return m_InfoMap.Element( i );
}

CMeleeWeaponInfoStore g_MeleeWeaponInfoStore;


// Console command to reload the scripts
static void MeleeReloadInfo_f()
{
	g_MeleeWeaponInfoStore.LoadScripts( true );

#if defined( CLIENT_DLL )
	engine->ClientCmd( "melee_reload_info_server" );
#endif
}

#if defined( GAME_DLL )
static ConCommand melee_reload_info_server( "melee_reload_info_server", MeleeReloadInfo_f, "Reloads Melee weapon scripts to the MeleeWeaponInfoStore", FCVAR_CHEAT );		
#else
static ConCommand melee_reload_info( "melee_reload_info", MeleeReloadInfo_f, "Reloads Melee weapon scripts to the MeleeWeaponInfoStore", FCVAR_CHEAT );		
#endif

static void MeleeDumpWeapons_f()
{
	g_MeleeWeaponInfoStore.DumpWeapons();

#if defined( CLIENT_DLL )
	engine->ClientCmd( "melee_dump_weapons_server" );
#endif
}

#if defined( GAME_DLL )
static ConCommand melee_dump_weapons_server( "melee_dump_weapons_server", MeleeDumpWeapons_f, "Spew the melee weapon infos that are currently loaded", FCVAR_CHEAT );	
#else
static ConCommand melee_dump_weapons( "melee_dump_weapons", MeleeDumpWeapons_f, "Spew the melee weapon infos that are currently loaded", FCVAR_CHEAT );	
#endif