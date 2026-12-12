// TerrorGamerules.cpp
// Stub gamerules for Terror
// Copyright (c) 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#ifdef GAME_DLL
#include "namedpoints.h"
static ServerHooks::CNamedPoint s_PhysicsDamage_operator( "PhysicsDamage::operator()",
	ServerHooks::Type::Void, ServerHooks::Type::Bool,
	ServerHooks::CParameter{ ServerHooks::Type::Entity, ServerHooks::Pass::Pointer } );
#include "zoneswitches.h"
#endif
#include "vprof.h"
#include "terrorgamerules.h"
#include "terrorammodef.h"
#include "weapon_csbase.h"
#include "cs_shareddefs.h"
#include "keyvalues.h"

#ifdef CLIENT_DLL

#include "filesystem.h"
#include "ixboxsystem.h"
#include "clientterrorplayerresource.h"
#include "c_l4d_gamestats.h"

#else
	
	#include "cs_team.h"
	#include "player_resource.h"
	#include "fmtstr.h"
	#include "voice_gamemgr.h"

	#include "vote_controller.h"
	#include "terrorvoteissues.h"

	#include "terror.h"
	#include "zombiemanager.h"
	#include "terrornav.h"
	#include "director.h"
	#include "checkpoint.h"
	#include "terrorfunctorutils.h"
	#include "playerreport.h"
	#include "playerspawn.h"
	#include "itemweaponspawn.h"
	#include "nextbotmanager.h"
	#include "zombiebot/infected/infected.h"
	#include "in_buttons.h"
	#include "props.h"
	#include "weapons/terrorgun.h"
	#include "eventqueue.h"
	#include "teamplayroundbased_gamerules.h"
	#include "mapentities.h"
	#include "gameinterface.h"
	#include "steam/steam_api.h"
	#include "steam/steam_gameserver.h"
	#include "gameinterface.h"
	#include "ixboxsystem.h"
	#include "director_versus.h"
	#include "director_scriptedevents.h"
	#include "weapons/spitterprojectile.h"
	#include "effects/inferno.h"
	#include "director.h"
	#include "director_challenge.h"

	extern void Commentary_AbortCurrentNode( void );
	extern bool Commentary_IsCommentaryEntity( CBaseEntity *pEntity );
#endif


#define SURVIVAL_EXPLOIT_THRESHOLD 16.0f


#ifdef TERROR

#include "matchmaking/left4dead/imatchext_l4d.h"

#ifdef GAME_DLL
ConVar sv_gametypes( "sv_gametypes", "", FCVAR_RELEASE, "Allowable game types, usually set on server launch command line." );
ConVar mp_roundlimit( "mp_roundlimit", "3", FCVAR_RELEASE, "Maximum number of rounds" );
#endif

ConVar vs_survival_bonus( "vs_survival_bonus", "25", FCVAR_CHEAT | FCVAR_REPLICATED, "Bonus score per survivor for completing a chapter" );
ConVar vs_incap_bonus( "vs_incap_bonus", "10", FCVAR_CHEAT | FCVAR_REPLICATED, "Bonus score for infected, per incap in a chapter" );
ConVar vs_tiebreak_bonus( "vs_tiebreak_bonus", "25", FCVAR_CHEAT | FCVAR_REPLICATED, "Score awarded for winning a versus tiebreaker" );
ConVar vs_defib_penalty( "vs_defib_penalty", "25", FCVAR_CHEAT | FCVAR_REPLICATED, "Score penalty for each time a defibrillator is used" );

#endif

static unsigned int s_iSurvivorSet = 0;


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
/**
 * Player hull & eye position for standing, ducking, etc.  This version has a taller
 * player height, but goldsrc-compatible collision bounds.
 */
static CViewVectors g_TerrorViewVectors(
	Vector( 0, 0, 62 ),		// eye position

	Vector(-16, -16, 0 ),	// hull min
	Vector( 16,  16, 71 ),	// hull max

	Vector(-16, -16, 0 ),	// duck hull min
	Vector( 16,  16, 55 ),	// duck hull max

	Vector( 0, 0, 44 ),		// duck view

	Vector(-10, -10, -10 ),	// observer hull min
	Vector( 10,  10,  10 ),	// observer hull max

	Vector( 0, 0, 14 )		// dead view height
);


//--------------------------------------------------------------------------------------------------------
REGISTER_GAMERULES_CLASS( CTerrorGameRules );

// @todo: ummm, not sure why im copying this from screenoverlay as opposed to it being general?
static void SendProxy_String_tToString( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID )
{
	string_t *pString = (string_t*)pData;
	pOut->m_pString = (char*)STRING( *pString );
}
// add a RecvProxy dirty bit thing here? or unneeded?

//--------------------------------------------------------------------------------------------------------
BEGIN_NETWORK_TABLE_NOBASE( CTerrorGameRules, DT_TerrorGameRules )
	#ifdef CLIENT_DLL
		RecvPropBool( RECVINFO( m_bFreezePeriod ) ),
		RecvPropInt( RECVINFO( m_iRoundTime ) ),
		RecvPropFloat( RECVINFO( m_fLevelStartTime ) ),
		RecvPropFloat( RECVINFO( m_flGameStartTime ) ),
		RecvPropArray3( RECVINFO_ARRAY(m_iSurvivorScore), RecvPropInt( RECVINFO(m_iSurvivorScore[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iCampaignScore), RecvPropInt( RECVINFO(m_iCampaignScore[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iChapterScore), RecvPropInt( RECVINFO(m_iChapterScore[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iChapterDamage), RecvPropInt( RECVINFO(m_iChapterDamage[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iScavengeTeamScore), RecvPropInt( RECVINFO(m_iScavengeTeamScore[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iScavengeMatchScore), RecvPropInt( RECVINFO(m_iScavengeMatchScore[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_flTeamRoundTime), RecvPropFloat( RECVINFO(m_flTeamRoundTime[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iVersusDistancePerSurvivor), RecvPropInt( RECVINFO(m_iVersusDistancePerSurvivor[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iVersusSurvivorDeathDistance), RecvPropInt( RECVINFO(m_iVersusSurvivorDeathDistance[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iVersusSurvivalMultiplier), RecvPropInt( RECVINFO(m_iVersusSurvivalMultiplier[0]))),
		RecvPropArray3( RECVINFO_ARRAY(m_iVersusDefibsUsed), RecvPropInt( RECVINFO(m_iVersusDefibsUsed[0]))),
		RecvPropBool( RECVINFO( m_bInIntro ) ),
		RecvPropInt( RECVINFO( m_iServerRank ) ),
		RecvPropInt( RECVINFO( m_iServerPlayerCount ) ),
		RecvPropBool( RECVINFO( m_bIsDedicatedServer ) ),
		RecvPropInt( RECVINFO( m_iServerSteamGroupID ) ),
		RecvPropFloat( RECVINFO( m_flRoundStartTime ) ),
		RecvPropFloat( RECVINFO( m_flRoundEndTime ) ),
		RecvPropFloat( RECVINFO( m_flAccumulatedTime ) ),
		RecvPropInt( RECVINFO( m_nRoundNumber ) ),
		RecvPropInt( RECVINFO( m_nRoundLimit ) ),
		RecvPropArray3( RECVINFO_ARRAY(m_iWinningTeamNumber), RecvPropInt( RECVINFO(m_iWinningTeamNumber[0]))),
		RecvPropFloat( RECVINFO( m_flTeamBestRoundTime ) ),
		RecvPropArray3( RECVINFO_ARRAY(m_flRoundDuration), RecvPropFloat( RECVINFO(m_flRoundDuration[0]))),
		RecvPropInt( RECVINFO( m_nScavengeItemsRemaining ) ),
		RecvPropInt( RECVINFO( m_nScavengeItemsGoal ) ),
		RecvPropBool( RECVINFO( m_bAreTeamsFlipped ) ),
		RecvPropBool( RECVINFO( m_bInSecondHalfOfRound ) ),
		RecvPropBool( RECVINFO( m_bIsTransitioningToNextMap ) ),
		RecvPropBool( RECVINFO( m_bIsVersusVoteRestarting ) ),
		RecvPropBool( RECVINFO( m_bChallengeModeActive ) ),
		RecvPropInt( RECVINFO( m_iSacrificeEscapees ) ),
		RecvPropFloat( RECVINFO( m_flHoldoutCooldownEndTime ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_iScriptedHUDInts ), RecvPropInt( RECVINFO( m_iScriptedHUDInts[0] ) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_fScriptedHUDFloats ), RecvPropFloat( RECVINFO( m_fScriptedHUDFloats[0] ) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_iScriptedHUDFlags ), RecvPropInt( RECVINFO( m_iScriptedHUDFlags[0] ) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_fScriptedHUDTimerBase ), RecvPropFloat( RECVINFO( m_fScriptedHUDTimerBase[0] ) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_fScriptedHUDTimerAdd ), RecvPropFloat( RECVINFO( m_fScriptedHUDTimerAdd[0] ) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_iScriptedHUDTimerMode ), RecvPropInt( RECVINFO( m_iScriptedHUDTimerMode[0] ) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_fScriptedHUDPosX ), RecvPropFloat( RECVINFO( m_fScriptedHUDPosX[0]) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_fScriptedHUDPosY ), RecvPropFloat( RECVINFO( m_fScriptedHUDPosY[0]) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_fScriptedHUDWidth ), RecvPropFloat( RECVINFO( m_fScriptedHUDWidth[0]) ) ),
		RecvPropArray3( RECVINFO_ARRAY( m_fScriptedHUDHeight ), RecvPropFloat( RECVINFO( m_fScriptedHUDHeight[0]) ) ),
		RecvPropArray( RecvPropString( RECVINFO( m_szScriptedHUDStringSet[0]) ), m_szScriptedHUDStringSet ),
	#else
		SendPropBool( SENDINFO( m_bFreezePeriod ) ),
		SendPropInt( SENDINFO( m_iRoundTime ), 16 ),
		SendPropFloat( SENDINFO( m_fLevelStartTime ), 32, SPROP_NOSCALE ),
		SendPropFloat( SENDINFO( m_flGameStartTime ), 32, SPROP_NOSCALE ),
		SendPropArray3( SENDINFO_ARRAY3(m_iSurvivorScore), SendPropInt( SENDINFO_ARRAY(m_iSurvivorScore), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_iCampaignScore), SendPropInt( SENDINFO_ARRAY(m_iCampaignScore), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_iChapterScore), SendPropInt( SENDINFO_ARRAY(m_iChapterScore), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_iChapterDamage), SendPropInt( SENDINFO_ARRAY(m_iChapterDamage), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_iScavengeTeamScore), SendPropInt( SENDINFO_ARRAY(m_iScavengeTeamScore), 6, SPROP_UNSIGNED  ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_iScavengeMatchScore), SendPropInt( SENDINFO_ARRAY(m_iScavengeMatchScore), 4, SPROP_UNSIGNED ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_flTeamRoundTime), SendPropFloat( SENDINFO_ARRAY(m_flTeamRoundTime), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_iVersusDistancePerSurvivor), SendPropInt( SENDINFO_ARRAY(m_iVersusDistancePerSurvivor), 8, SPROP_UNSIGNED ) ),	//[0,255]
		SendPropArray3( SENDINFO_ARRAY3(m_iVersusSurvivorDeathDistance), SendPropInt( SENDINFO_ARRAY(m_iVersusSurvivorDeathDistance), 9, 0 ) ),	//[-1. 0,255]
		SendPropArray3( SENDINFO_ARRAY3(m_iVersusSurvivalMultiplier), SendPropInt( SENDINFO_ARRAY(m_iVersusSurvivalMultiplier), 4, SPROP_UNSIGNED ) ),	// [0,4]
		SendPropArray3( SENDINFO_ARRAY3(m_iVersusDefibsUsed), SendPropInt( SENDINFO_ARRAY(m_iVersusDefibsUsed), 4, SPROP_UNSIGNED ) ),	// [0,4]
		SendPropBool( SENDINFO( m_bInIntro ) ),
		SendPropInt( SENDINFO( m_iServerRank ), 16, SPROP_UNSIGNED ),
		SendPropInt( SENDINFO( m_iServerPlayerCount ), 16, SPROP_UNSIGNED ),
		SendPropBool( SENDINFO( m_bIsDedicatedServer ) ),
		SendPropInt( SENDINFO( m_iServerSteamGroupID ), 32, SPROP_UNSIGNED ),
		SendPropTime( SENDINFO( m_flRoundStartTime ) ),
		SendPropTime( SENDINFO( m_flRoundEndTime ) ),
		SendPropTime( SENDINFO( m_flAccumulatedTime ) ),
		SendPropInt( SENDINFO( m_nRoundNumber ) ),
		SendPropInt( SENDINFO( m_nRoundLimit ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_iWinningTeamNumber), SendPropInt( SENDINFO_ARRAY(m_iWinningTeamNumber), 2, SPROP_UNSIGNED ) ),
		SendPropTime( SENDINFO( m_flTeamBestRoundTime ) ),
		SendPropArray3( SENDINFO_ARRAY3(m_flRoundDuration), SendPropFloat( SENDINFO_ARRAY(m_flRoundDuration) ) ),
		SendPropInt( SENDINFO( m_nScavengeItemsRemaining ) ),
		SendPropInt( SENDINFO( m_nScavengeItemsGoal ) ),
		SendPropBool( SENDINFO( m_bAreTeamsFlipped ) ),
		SendPropBool( SENDINFO( m_bInSecondHalfOfRound ) ),
		SendPropBool( SENDINFO( m_bIsTransitioningToNextMap ) ),
		SendPropBool( SENDINFO( m_bIsVersusVoteRestarting ) ),		
		SendPropBool( SENDINFO( m_bChallengeModeActive ) ),
		SendPropInt( SENDINFO( m_iSacrificeEscapees ), -1, SPROP_UNSIGNED ),
		SendPropFloat( SENDINFO( m_flHoldoutCooldownEndTime ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_iScriptedHUDInts ), SendPropInt( SENDINFO_ARRAY( m_iScriptedHUDInts ), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_fScriptedHUDFloats ), SendPropFloat( SENDINFO_ARRAY( m_fScriptedHUDFloats ), 16, SPROP_NOSCALE ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_iScriptedHUDFlags ), SendPropInt( SENDINFO_ARRAY( m_iScriptedHUDFlags ), 16, SPROP_UNSIGNED ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_fScriptedHUDTimerBase ), SendPropFloat( SENDINFO_ARRAY( m_fScriptedHUDTimerBase ), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_fScriptedHUDTimerAdd ), SendPropFloat( SENDINFO_ARRAY( m_fScriptedHUDTimerAdd ), 16 ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_iScriptedHUDTimerMode ), SendPropInt( SENDINFO_ARRAY( m_iScriptedHUDTimerMode ), 4 ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_fScriptedHUDPosX ), SendPropFloat( SENDINFO_ARRAY( m_fScriptedHUDPosX), 16, SPROP_NOSCALE ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_fScriptedHUDPosY ), SendPropFloat( SENDINFO_ARRAY( m_fScriptedHUDPosY), 16, SPROP_NOSCALE ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_fScriptedHUDWidth ), SendPropFloat( SENDINFO_ARRAY( m_fScriptedHUDWidth), 16, SPROP_NOSCALE ) ),
		SendPropArray3( SENDINFO_ARRAY3( m_fScriptedHUDHeight ), SendPropFloat( SENDINFO_ARRAY( m_fScriptedHUDHeight), 16, SPROP_NOSCALE ) ),
		SendPropArray( SendPropString( SENDINFO_ARRAY( m_szScriptedHUDStringSet ) ), m_szScriptedHUDStringSet ),
	#endif
END_NETWORK_TABLE()

//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( terror_gamerules, CTerrorGameRulesProxy );
IMPLEMENT_NETWORKCLASS_ALIASED( TerrorGameRulesProxy, DT_TerrorGameRulesProxy )


//--------------------------------------------------------------------------------------------------------
#ifdef CLIENT_DLL
	void RecvProxy_TerrorGameRules( const RecvProp *pProp, void **pOut, void *pData, int objectID )
	{
		CCSGameRules *pRules = CSGameRules();
		Assert( pRules );
		*pOut = pRules;
	}

	BEGIN_RECV_TABLE( CTerrorGameRulesProxy, DT_TerrorGameRulesProxy )
		RecvPropDataTable( "terror_gamerules_data", 0, 0, &REFERENCE_RECV_TABLE( DT_TerrorGameRules ), RecvProxy_TerrorGameRules )
	END_RECV_TABLE()
#else
	void* SendProxy_TerrorGameRules( const SendProp *pProp, const void *pStructBase, const void *pData, CSendProxyRecipients *pRecipients, int objectID )
	{
		CCSGameRules *pRules = CSGameRules();
		Assert( pRules );
		pRecipients->SetAllRecipients();
		return pRules;
	}

	BEGIN_SEND_TABLE( CTerrorGameRulesProxy, DT_TerrorGameRulesProxy )
		SendPropDataTable( "terror_gamerules_data", 0, &REFERENCE_SEND_TABLE( DT_TerrorGameRules ), SendProxy_TerrorGameRules )
	END_SEND_TABLE()
#endif

//--------------------------------------------------------------------------------------------------------


ConVar tank_raffle_debug("tank_raffle_debug", "0", FCVAR_REPLICATED | FCVAR_CHEAT, "Fill the tank raffle with dummy values for debugging");

//--------------------------------------------------------------------------------------------------------
static void RevertGameModeConvar( const char *oldMode, const char *name )
{
	// Remove any 360 only prefix
	const char *varname = StringAfterPrefix( name, "360_" );
	if ( !varname )
	{
		varname = name;
	}
	ConVarRef cvRef( varname );
	if ( cvRef.IsValid() )
	{	
		cvRef.SetValue( cvRef.GetDefault() );
		DevMsg( 2, "%s reverting %s\n", oldMode, varname );
	}
}

//--------------------------------------------------------------------------------------------------------
static void SetGameModeConvar( const char *newMode, const char *name, const char *value )
{
	// Check 360 only prefix
	const char *varname = StringAfterPrefix( name, "360_" );
	if ( varname )
	{
#ifdef GAME_DLL
		if ( !IsX360() || !engine->IsDedicatedServerForXbox() )
		{
			return; // Only set this on 360/dedicated xbox
		}
#else //!GAME_DLL
		if ( !IsX360() )
		{
			return; // Only set this on 360/dedicated xbox
		}
#endif //GAME_DLL
	}
	else
	{
		varname = name;
	}
	ConVarRef cvRef( varname );
	if ( cvRef.IsValid() )
	{	
		cvRef.SetValue( value );
		DevMsg( 2, "%s setting %s to %s\n", newMode, varname, value );
	}
}

//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL

static void ValidateMpGameMode( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef c( var );
	const char *pNewValue = c.GetString();

	// Allow cvars to get set, even if the gamemode isn't changing. Dedicated servers reset all
	// cvars when they hibernate, so we need to initialize them again here. KWD
//	if ( Q_strcmp( pNewValue, pOldValue ) == 0 )
//		return; // No change

	static bool bSelfChanging;
	if ( !bSelfChanging )
	{
		bSelfChanging = true;
		KeyValues *pGameModeKV = g_pMatchExtL4D->GetGameModeInfo( pNewValue );

		if ( !pGameModeKV )
		{
			Msg( "Invalid mp_gamemode value '%s', keeping old value '%s'.\n", pNewValue, pOldValue );
			Assert( !"Invalid mp_gamemode value" );
			c.SetValue( pOldValue );
		}
		else
		{
			// Set the consistent gamemode value
			const int BUFFER_SIZE = 32;
			if ( Q_strlen(pNewValue) >= BUFFER_SIZE )
			{
				Error( "Game mode name too long for buffer size\n" );
			}

			char buf[BUFFER_SIZE];
			V_strncpy( buf, pNewValue, sizeof(buf) );
			V_strlower( buf );
			c.SetValue( buf );
			
			// Revert previous cvars if the gamemode has changed
			if ( Q_stricmp( buf, pOldValue ) != 0 )
			{
				KeyValues *pOldModeKV = g_pMatchExtL4D->GetGameModeInfo( pOldValue );
				if ( pOldModeKV )
				{
					// Revert convars adjusted for the old game mode
					KeyValues *pOldConvarKV = pOldModeKV->FindKey( "convar" );
					if ( pOldConvarKV )
					{
						for ( KeyValues *val = pOldConvarKV->GetFirstValue(); val; val = val->GetNextValue() )
						{
							RevertGameModeConvar( pOldValue, val->GetName() );
						}
					}

					// Also revert convars for the base game mode
					const char *pOldBaseMode = pOldModeKV->GetString( "base", NULL );
					if ( pOldBaseMode && !FStrEq( pOldBaseMode, pOldValue ) )
					{
						KeyValues *pOldBaseModeKV = g_pMatchExtL4D->GetGameModeInfo( pOldBaseMode );
						if ( pOldBaseModeKV )
						{
							KeyValues *pOldBaseConvarKV = pOldBaseModeKV->FindKey( "convar" );
							if ( pOldBaseConvarKV )
							{
								for ( KeyValues *val = pOldBaseConvarKV->GetFirstValue(); val; val = val->GetNextValue() )
								{
									RevertGameModeConvar( pOldBaseMode, val->GetName() );
								}
							}
						}
					}
				}
			}

			// Set cvars for this game mode
			KeyValues *pNewModeKV = g_pMatchExtL4D->GetGameModeInfo( pNewValue );
			if ( pNewModeKV )
			{
				// Set convars for the base of this mode
				const char *pNewBaseMode = pNewModeKV->GetString( "base", NULL );
				if ( pNewBaseMode && !FStrEq( pNewBaseMode, pNewValue ) )
				{
					KeyValues *pNewBaseModeKV = g_pMatchExtL4D->GetGameModeInfo( pNewBaseMode );
					if ( pNewBaseModeKV )
					{
						KeyValues *pNewBaseConvarKV = pNewBaseModeKV->FindKey( "convar" );
						if ( pNewBaseConvarKV )
						{
							for ( KeyValues *val = pNewBaseConvarKV->GetFirstValue(); val; val = val->GetNextValue() )
							{
								SetGameModeConvar( pNewBaseMode, val->GetName(), val->GetString() );
							}
						}
					}
				}

				// Establish convars required for the new game mode
				KeyValues *pNewConvarKV = pNewModeKV->FindKey( "convar" );
				if ( pNewConvarKV )
				{
					for ( KeyValues *val = pNewConvarKV->GetFirstValue(); val; val = val->GetNextValue() )
					{
						SetGameModeConvar( pNewValue, val->GetName(), val->GetString() );
					}
				}
			}
		}
		bSelfChanging = false;
	}
}
#endif

ConVar mp_gamemode( "mp_gamemode", "coop", FCVAR_REPLICATED | FCVAR_DEVELOPMENTONLY, "Current game mode, acceptable values are coop, realism, versus, survival, scavenge and holdout; changed using map command, eg: map mapname versus", false, 0.0f, false, 0.0f
#ifdef GAME_DLL
						, ValidateMpGameMode
#endif // GAME_DLL
						);

//--------------------------------------------------------------------------------------------------------
ConVar survival_generate_fake_times( "survival_generate_fake_times", "1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY | FCVAR_REPLICATED );

extern ConVar sv_stopspeed;

// TERROR: Made fall distance less forgiving
// Damage has been ramping from no damage at 400 to 100 at 720, but no damage was happening until 580.
float FatalFallSpeed = 720;
float SafeFallSpeed = 560;

// Computes falling damage based on Z velocity.  Input velocity should already be reduced by PLAYER_MAX_SAFE_FALL_SPEED
// to match the usage of DAMAGE_FOR_FALL_SPEED.  Positive velocity is downward, negative is upward.
float FallingDamageForSpeed( float fallVelocity )
{
	// Check for upward velocity, since squaring the damagePercent below will lose the sign.
	if ( fallVelocity < 0 )
		return 0.0f;

	float damagePercent = fallVelocity / (PLAYER_FATAL_FALL_SPEED - PLAYER_MAX_SAFE_FALL_SPEED);
	damagePercent *= damagePercent;
	float fallDamage = 100 * damagePercent;

	return fallDamage;
}

#if defined(GAME_DLL) && !defined(NO_STEAM)
//-----------------------------------------------------------------------------
// Purpose: Called when Steam tells us whether a player has an achievement
//-----------------------------------------------------------------------------
void CTerrorGameRules::OnGSGetGameplayStatsResponse( GSGameplayStats_t *pResponse )
{
	if ( pResponse->m_eResult == k_EResultOK )
	{
		m_iServerRank = pResponse->m_nRank+1;					// Overall rank of the server (0-based)
		m_iServerPlayerCount = pResponse->m_unTotalConnects;	// Total number of clients who have ever connected to the server
	}
	else
	{
		m_iServerRank = 0;
		m_iServerPlayerCount = 0;
	}
}
#endif

// --------------------------------------------------------------------------------------------------- //
// CTerrorGameRules implementation.
// --------------------------------------------------------------------------------------------------- //

CTerrorGameRules::CTerrorGameRules()
#if defined(GAME_DLL) && !defined(NO_STEAM)
:	m_CallbackGSGetGameplayStatsResponse( this, &CTerrorGameRules::OnGSGetGameplayStatsResponse )
#endif
{
#ifdef GAME_DLL
	m_flRestartRoundTime = 0.0f; // Don't actually restart the round

	m_hSurvivalExploiter = NULL;
	m_fSurvivalExploitAmount = 0.0f;
	m_fSurvivalExploitPreviousAmount = 0.0f;
	m_fSurvivalExploitNextDecayTime = 0.0f;
	m_fSurvivalExploitNextDamageTime = 0.0f;
	m_fSurvivalExploitNextSpitTime = 0.0f;
	m_nSurvivalExploitSpitCount = 0;

	ClearPlayerZombieDamage();		
	ClearTeamScores( true );

	m_flRoundStartTime = 0.f;
	m_flRoundEndTime = 0.f;
	m_flAccumulatedTime = 0.f;
	m_flTeamBestRoundTime = 0.f;
	m_nScavengeItemsRemaining = 0;
	m_nScavengeItemsGoal = 0;
	m_nRoundNumber = 0;
	m_nRoundLimit = mp_roundlimit.GetInt();

	m_iServerRank = 0;
	m_iServerPlayerCount = 0;
	m_iServerSteamGroupID = 0;

	m_bAreTeamsFlipped = false;
	m_bInSecondHalfOfRound = false;
	m_bIsTransitioningToNextMap = false;
	
	m_bIsDedicatedServer = engine->IsDedicatedServer();

	ClearRoundDurations();

	// Initialize server-supported game types if they haven't been set
	// on command line or server config file
	if ( !sv_gametypes.GetString()[0] )
	{
		CUtlVector<CUtlString> baseGameModeVec;

		KeyValues *pGameModes = g_pMatchExtL4D->GetGameModeInfo();

		for ( KeyValues *modeName = pGameModes->GetFirstTrueSubKey(); modeName;	modeName = modeName->GetNextTrueSubKey() )
		{
			const char *baseGameMode = modeName->GetString( "base" );
			if ( baseGameMode && *baseGameMode && baseGameModeVec.Find( baseGameMode ) == -1 )
			{
				baseGameModeVec.AddToTail( baseGameMode );
			}
		}

		if ( baseGameModeVec.Count() )
		{
			CUtlString gameTypesString;

			FOR_EACH_VEC( baseGameModeVec, i )
			{
				if ( !gameTypesString.IsEmpty() )
				{
					gameTypesString += ",";
				}
				gameTypesString += baseGameModeVec[i];
			}
	
			sv_gametypes.SetValue( gameTypesString.String() );
		}
	}

	SetChallengeModeActive( false );

	// Init the holiday
	int day, month, year;
	GetCurrentDate( &day, &month, &year );

	if ( ( month == 12 && day >= 1 ) || ( month == 1 && day <= 2 ) )
	{
		m_bWinterHolidayActive = true;
	}
	else
	{
		m_bWinterHolidayActive = false;
	}

#endif

	m_iVersusMaxCompletionScore = 400;	// default
}

void CTerrorGameRules::LevelInitPreEntity()
{
	BaseClass::LevelInitPreEntity();

	InitVersusCompletionScore();

	m_flTeamBestRoundTime = 0.f;
	s_iSurvivorSet = 0; // reset our cache of the current survivor set we are running
}

void CTerrorGameRules::LevelInitPostEntity()
{
	BaseClass::LevelInitPostEntity();

#ifdef CLIENT_DLL
	if ( IsSurvivalMode() )
	{
		DownloadSurvivalStats();
	}
#endif

#ifdef GAME_DLL
	m_iServerSteamGroupID = 0;
	ConVarRef steamgroup( "sv_steamgroup" );
	if ( steamgroup.IsValid() )
	{
		m_iServerSteamGroupID = steamgroup.GetInt();
	}
#endif
}

char const * CTerrorGameRules::GetSurvivalLeaderboardName( char *chBuffer, int nBytes )
{
	if ( !nBytes || !chBuffer )
		return NULL;
	chBuffer[0] = 0;

	KeyValues *pMissionInfo = NULL;
	KeyValues *pChapterInfo = GetMissionCurrentMap( &pMissionInfo );
	if ( !pMissionInfo || !pChapterInfo )
		return NULL;

	Q_snprintf( chBuffer, nBytes, "survival_%s", pChapterInfo->GetString( "map" ) );

	return chBuffer;
}

#ifdef CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::DownloadSurvivalStats( void )
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
		return;

	// Use leaderboard for game mode and map name
	char chLeaderboardName[128] = {0};
	if ( !GetSurvivalLeaderboardName( chLeaderboardName, ARRAYSIZE( chLeaderboardName ) ) )
		return;

	FOR_EACH_VALID_SPLITSCREEN_PLAYER( i )
	{
		// Prepare the leaderboard request
		KeyValues *pLeaderboardRequest = new KeyValues( "Leaderboard" );
		KeyValues::AutoDelete autodelete( pLeaderboardRequest );

		KeyValues *pLeaderboardData = new KeyValues( chLeaderboardName );
		pLeaderboardRequest->AddSubKey( pLeaderboardData );

		pLeaderboardData->SetInt( ":refresh", 1 );		// requesting a refresh
		pLeaderboardData->SetUint64( "besttime", 0 );	// fetching "besttime" field

#ifdef _X360
		int iCtrlr = XBX_GetUserId( i );
#else
		int iCtrlr = 0;
#endif
		IPlayerLocal *pPlayer = g_pMatchFramework->GetMatchSystem()->GetPlayerManager()->GetLocalPlayer( iCtrlr );
		if ( pPlayer )
		{
			pPlayer->GetLeaderboardData( pLeaderboardRequest );
			OnSurvivalStatsDownloaded( i, pLeaderboardData->GetUint64( "besttime" ) );
		}
	}
}

void CTerrorGameRules::OnSurvivalStatsDownloaded( int iPlayerSlot, uint64 uiValue )
{
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer( iPlayerSlot );
	if ( !pPlayer || !TerrorPlayerResource() )
		return;

	player_info_t pi;
	if ( !engine->GetPlayerInfo( pPlayer->entindex(), &pi ) )
		return;

	char cookie[256];
	Q_snprintf( cookie, sizeof( cookie ), "%s*%llu", engine->GetLevelNameShort(), pi.xuid );
	Q_strlower( cookie );
	unsigned int nCookie = ( unsigned int ) CRC32_ProcessSingleBuffer( cookie, Q_strlen( cookie ) );

	// XOR the lower part of the value against the cookie
	unsigned int nRandom = RandomInt( 0x0F, 0x7F );
	uiValue |= uint64( nRandom & 0xFF ) << ( 7 * 8 );
	nCookie ^= nRandom;

	// Send the time to server
	char cmd[ 256 ];
	Q_snprintf( cmd, sizeof( cmd ), "cmd%d survival_record %llu %u\n", iPlayerSlot + 1, uiValue, nCookie );
	engine->ClientCmd_Unrestricted( cmd );

	// Store the time locally as well so client code has access to it right away
	// without waiting for the server to network it back down.
	TerrorPlayerResource()->SetSurvivalRecordTime( pPlayer->entindex(), uint32( uiValue ) * 0.01f );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::AreTeamsFlipped( void ) const
{ 
	return m_bAreTeamsFlipped;
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetTotalCompletionScore( void ) const
{
	int iCompletionSum = 0;

	int i;
	for ( i=0;i<NUM_SURVIVOR_CHARACTERS;i++ )
	{
		iCompletionSum += MAX( 0, GetVersusCompletionPerCharacter( (SurvivorCharacterType)i ) );
	}

	return iCompletionSum;
}

#endif // CLIENT_DLL

#ifdef GAME_DLL

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetVersusCompletionPerCharacter( SurvivorCharacterType character, int iTeam /* = TEAM_SURVIVOR */, int iValue )
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	int iIndex = NUM_SURVIVOR_CHARACTERS * iVersusTeam + (int)character;

	m_iVersusDistancePerSurvivor.Set( iIndex, iValue );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetVersusDeathDistancePerCharacter( SurvivorCharacterType character, int iTeam, int iValue )
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	int iIndex = NUM_SURVIVOR_CHARACTERS * iVersusTeam + (int)character;

	m_iVersusSurvivorDeathDistance.Set( iIndex, iValue );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetVersusSurvivalMultiplier( int iTeam, int iValue )
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	m_iVersusSurvivalMultiplier.Set( iVersusTeam, iValue );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::IncrementVersusDefibsUsed( void )
{
	int iVersusTeam = GetVersusTeamFor( TEAM_SURVIVOR ) - 1;

	int nCount = m_iVersusDefibsUsed[iVersusTeam];
	m_iVersusDefibsUsed.Set( iVersusTeam, nCount + 1 );
}

#endif // GAME_DLL 

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetVersusCompletionPerCharacter( SurvivorCharacterType character, int iTeam /* = TEAM_SURVIVOR */ ) const
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	int iIndex = NUM_SURVIVOR_CHARACTERS * iVersusTeam + (int)character;

	return m_iVersusDistancePerSurvivor[iIndex];
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetVersusDeathDistancePerCharacter( SurvivorCharacterType character, int iTeam /*= TEAM_SURVIVOR*/ ) const
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	int iIndex = NUM_SURVIVOR_CHARACTERS * iVersusTeam + (int)character;

	return m_iVersusSurvivorDeathDistance[iIndex];
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetVersusTotalCompletion( int iTeam /*= TEAM_SURVIVOR */ ) const
{
	int iTotal = 0;

	// Sum of completions
	for ( int i=0; i<NUM_SURVIVOR_CHARACTERS; i++ )
	{
		SurvivorCharacterType character = (SurvivorCharacterType)i;
		iTotal += GetVersusCompletionPerCharacter( character, iTeam );
	}

	return iTotal;
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetVersusSurvivalMultiplier( int iTeam /*= TEAM_SURVIVOR */ ) const
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	return m_iVersusSurvivalMultiplier[iVersusTeam];
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetVersusDefibsUsed( int iTeam /*= TEAM_SURVIVOR */ ) const
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	return m_iVersusDefibsUsed[iVersusTeam];
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetVersusInfectedDamage( int iTeam /*= TEAM_SURVIVOR */ ) const
{
	int iVersusTeam = GetVersusTeamFor( iTeam ) - 1;

	return m_iChapterDamage[iVersusTeam];
}

#ifdef GAME_DLL

void CTerrorGameRules::UpdateGameplayStatsFromSteam( void )
{
	m_iServerRank = 0;
	m_iServerPlayerCount = 0;
#ifndef NO_STEAM
	if ( Steam3Server().SteamGameServer() && IsDedicatedServer() )
	{
		Steam3Server().SteamGameServer()->GetGameplayStats();
	}
#endif
}


bool CanCausePlayerPhysicsDamage( CBaseEntity *pPhysics )
{
	if ( pPhysics->GetMoveType() == MOVETYPE_VPHYSICS )
	{
		return true;
	}

	return false;
}

bool CTraceFilterOnlyPhysicsDamage::ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
{
	CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
	if ( !pEntity )
	  return false;

	return CanCausePlayerPhysicsDamage( pEntity ) && CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask );
}

// These entities are preserved each round restart. The rest are removed and recreated.
static const char *s_TerrorPreserveEnts[] =
{
	"ai_network",
	"ai_hint",
	"cs_team_manager",
	"terror_gamerules",
	"terror_player_manager",
	"survivor_bot",
	"env_tonemap_controller",
	"env_tonemap_controller_infected",
	"env_tonemap_controller_ghost",
	"vote_controller",
	"env_soundscape",
	"env_soundscape_proxy",
	"env_soundscape_triggerable",
	"env_sun",
	"env_wind",
	"env_fog_controller",
	"func_wall",
	"func_illusionary",
	"infodecal",
	"info_projecteddecal",
	"info_node",
	"info_target",
	"info_node_hint",
	"info_map_parameters",
	"info_map_parameters_versus",
	"info_ladder",
	"info_survivor_position",
	"func_simpleladder",
	"player",
	"point_viewcontrol",
	"scene_manager",
	"shadow_control",
	"sky_camera",
	"soundent",
	"trigger_soundscape",
	"viewmodel",
	"predicted_viewmodel",
	"worldspawn",
	"point_devshot_camera",
	"weapon_scavenge_item_spawn",
	"logic_versus_random",
	"", // END Marker
};

static void FatalFallSpeedChanged( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef c( var );
	FatalFallSpeed = c.GetFloat();
}
ConVar fall_speed_fatal( "fall_speed_fatal", "720", FCVAR_NONE, "", false, 0, false, 0, FatalFallSpeedChanged );

static void SafeFallSpeedChanged( IConVar *var, const char *pOldValue, float flOldValue )
{
	ConVarRef c( var );
	SafeFallSpeed = c.GetFloat();
}
ConVar fall_speed_safe( "fall_speed_safe", "560", FCVAR_NONE, "", false, 0, false, 0, SafeFallSpeedChanged );

	// --------------------------------------------------------------------------------------------------- //
	// Globals.
	// --------------------------------------------------------------------------------------------------- //

	ConVar ZombiePushMaxMass( "z_push_mass_max", "200", FCVAR_CHEAT );
	ConVar ZombiePushForce( "z_push_force", "2000", FCVAR_CHEAT );
	ConVar ZombieSpawnFlowLimit( "z_spawn_flow_limit", "1500", FCVAR_CHEAT );

	ConVar ZombieTanksBlockMolotovs( "z_tanks_block_molotovs", "1", FCVAR_CHEAT );

	ConVar sv_turbophysics_shadow( "sv_turbophysics_shadow", "0", FCVAR_CHEAT, "players have physics shadows even when sv_turbophysics is 1" );

	// --------------------------------------------------------------------------------------------------- //
	// Voice helper
	// --------------------------------------------------------------------------------------------------- //

	class CVoiceGameMgrHelper : public IVoiceGameMgrHelper
	{
		float m_lastPASUpdate;
		EHANDLE m_lastTalker;
		CPlayerBitVec m_playerbits;

	public:
		virtual bool CanPlayerHearPlayer( CBasePlayer *pListener, CBasePlayer *pTalker, bool &bProximity )
		{
			bProximity = false;

			return ( pListener->InSameTeam( pTalker ) );

			// Zombies will play a growl for all non-zombies to hear instead
	/*		if ( pTalker->GetTeamNumber() == TEAM_ZOMBIE && pListener->GetTeamNumber() != TEAM_ZOMBIE )
			{
				bProximity = false;
				return false;
			}

			// Cache off the player bits, so we don't compute extra data
			if ( m_lastPASUpdate != gpGlobals->curtime || pTalker != m_lastTalker )
			{
				m_lastPASUpdate = gpGlobals->curtime;
				m_lastTalker = pTalker;
				engine->Message_DetermineMulticastRecipients( true, pTalker->GetAbsOrigin(), m_playerbits );
			}

			bProximity = pTalker->IsAlive() && ToTerrorPlayer(pListener)->GetClientSettings()->GetInt( "voice_spatialize", 0 );

			int index = pListener->entindex() - 1;
			return m_playerbits.IsBitSet( index );*/
		}
	};
	CVoiceGameMgrHelper g_VoiceGameMgrHelper;
	IVoiceGameMgrHelper *g_pVoiceGameMgrHelper = &g_VoiceGameMgrHelper;

	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	CTerrorGameRules::~CTerrorGameRules()
	{
#ifdef CLIENT_DLL
		ClearAsyncData();
#endif
	}

	//-----------------------------------------------------------------------------
	// Purpose: Expose our difficulty in the server browser
	//-----------------------------------------------------------------------------
	extern const char *GetGameDescription( void );
	const char *CTerrorGameRules::GetGameDescription( void )
	{
		Assert( false );
		return ::GetGameDescription();
	}

	//-----------------------------------------------------------------------------
	// Purpose: Player has just spawned. Equip them.
	//-----------------------------------------------------------------------------
	void CTerrorGameRules::PlayerSpawn( CBasePlayer *pBasePlayer )
	{
		CTerrorPlayer *pPlayer = ToTerrorPlayer( pBasePlayer );
		if ( !pPlayer )
			Error( "PlayerSpawn" );

		if ( pPlayer->State_Get() != STATE_ACTIVE )
			return;

		pPlayer->SetArmorValue( 0 );
		pPlayer->m_bHasNightVision = false;
		pPlayer->m_bNightVisionOn = false;
		pPlayer->RemoveDefuser();
		if ( !pPlayer->IsTransitioned() || TheDirector->IsTransitionScenarioRestart() )
		{
			// Transitions handle weapons themselves.
			pPlayer->RemoveAllWeapons();
			VPROF_SCOPE_BEGIN( "GiveDefaultItems" );
			pPlayer->GiveDefaultItems();
			VPROF_SCOPE_END();
		}
	}

	bool CTerrorGameRules::DoesEntityBlockExplosions( CBaseEntity *entity ) const
	{
		return ( entity->ClassMatches( "func_door*" ) || entity->ClassMatches( "prop_door*" ) || entity->ClassMatches( "func_breakable" ) || entity->ClassMatches("func_movelinear") );
	}

	void CTerrorGameRules::PopulateDeathEvent( IGameEvent *event, const CBaseEntity *attacker, const CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
	{
		bool deleteKeyValues = true;
		KeyValues *populatedDeathEvent = NULL;

		const CTerrorPlayer *victimPlayer = ToTerrorPlayer( victim );
		if ( victimPlayer )
		{
			populatedDeathEvent = victimPlayer->GetPopulatedDeathEvent();
			if ( populatedDeathEvent )
			{
				deleteKeyValues = false;
			}
		}

		if ( !populatedDeathEvent )
		{
			populatedDeathEvent = new KeyValues( "death" );
			PopulateDeathEvent( populatedDeathEvent, attacker, victim, info );
		}

		// Death event data is populated into a KeyValues so it can be saved off at the start of the death anim,
		// then copied into the IGameEvent here.  We'll do this in non-delayed cases also to avoid code duplication.
		for ( KeyValues *pValue = populatedDeathEvent->GetFirstValue(); pValue; pValue = pValue->GetNextValue() )
		{
			switch ( pValue->GetDataType() )
			{
			case KeyValues::TYPE_INT:
				event->SetInt( pValue->GetName(), pValue->GetInt() );
				break;
			case KeyValues::TYPE_FLOAT:
				event->SetFloat( pValue->GetName(), pValue->GetFloat() );
				break;
			case KeyValues::TYPE_STRING:
				event->SetString( pValue->GetName(), pValue->GetString() );
				break;
			default:
				Assert( false );
			}
		}

		if ( deleteKeyValues )
		{
			populatedDeathEvent->deleteThis();
		}
	}

	CBasePlayer *CTerrorGameRules::GetDeathScorer( CBaseEntity *pKiller, CBaseEntity *pInflictor )
	{
		if ( pKiller)
		{
			if ( pKiller->Classify() == CLASS_PLAYER )
				return (CBasePlayer*)pKiller;
		}
		return NULL;
	}

#ifdef GAME_DLL
	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::DeathNoticeForInfected( CBaseCombatCharacter *pVictim, const CTakeDamageInfo &info )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "infected_death", false );
	
		if ( event )
		{
			// Find the killer & the scorer
			CBaseEntity *pInflictor = info.GetInflictor();
			CBaseEntity *pKiller = info.GetAttacker();
			CBasePlayer *pScorer = GetDeathScorer( pKiller, pInflictor );
			CTerrorWeapon* pWeapon = ToTerrorWeapon( info.GetWeapon() );

			bool bHeadshot = false;
			bool bMinigun = false;
			bool bBlast = false;

			if( info.GetDamageType() & DMG_HEADSHOT )
			{
				//to enable drawing the headshot icon as well as the weapon icon, 
				bHeadshot = true;
			}

			if( info.GetDamageType() & DMG_BLAST )
			{
				bBlast = true;
			}

			if ( pInflictor && Q_stricmp( pInflictor->GetClassname(), "prop_minigun" ) == 0 )
			{
				bMinigun = true;
			}

			if ( pInflictor && Q_stricmp( pInflictor->GetClassname(), "prop_minigun_l4d1" ) == 0 )
			{
				bMinigun = true;
			}

			if ( pInflictor && Q_stricmp( pInflictor->GetClassname(), "grenade_launcher_projectile" ) == 0 )
			{
				event->SetInt( "weapon_id", WEAPON_GRENADE_LAUNCHER );
			}

			if ( pScorer )	// Is the killer a client?
			{
				event->SetInt("attacker", pScorer->GetUserID() );
			}
			else
			{
				event->SetInt("attacker", 0 );
			}

			if ( pWeapon )
			{
				event->SetInt( "weapon_id", pWeapon->GetWeaponID() );
			}

			if ( pVictim )
			{
				event->SetInt( "gender", pVictim->GetGender() );
				event->SetBool( "submerged", pVictim->GetWaterLevel() >= WL_Feet );
			}

			event->SetBool("headshot", bHeadshot );
			event->SetBool("minigun", bMinigun );
			event->SetBool("blast", bBlast );

			gameeventmanager->FireEvent( event );
		}
	}

	void CTerrorGameRules::IncreaseSurvivalExploitAmount( float flAmount, const CBaseEntity *pExploiter )
	{
		if ( !pExploiter || !pExploiter->IsPlayer() )
			return;

		// Don't add to the counter if this is a bot or they're already in serious trouble
		const CTerrorPlayer *pExploiterPlayer = static_cast<const CTerrorPlayer *>( pExploiter );
		if ( pExploiterPlayer->IsBot() || 
			 pExploiterPlayer->IsIncapacitated() || pExploiterPlayer->IsHangingFromLedge() ||
			 pExploiterPlayer->IsTongueVictim() || pExploiterPlayer->IsPounceVictim() || 
			 pExploiterPlayer->IsPummelVictim() || pExploiterPlayer->IsJockeyVictim() )
			return;

		m_hSurvivalExploiter = pExploiterPlayer;
		m_fSurvivalExploitAmount += flAmount;
	}
#endif // GAME_DLL

	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::PopulateDeathEvent( KeyValues *eventKeys, const CBaseEntity *attacker, const CBaseCombatCharacter *victim, const CTakeDamageInfo &info )
	{
		MEM_ALLOC_CREDIT();
		const CTerrorPlayer *attackingPlayer = ToTerrorPlayer( attacker );
		const CTerrorPlayer *victimPlayer = ToTerrorPlayer( victim );

		const char *killer_weapon_name = "world";		// by default, the player is killed by the world

		// Find the killer & the scorer
		CBaseEntity *pInflictor = info.GetInflictor();
		CBaseEntity *pKiller = info.GetAttacker();
		CBasePlayer *pScorer = GetDeathScorer( pKiller, pInflictor );

		bool bHeadshot = false;

		if ( pScorer )	// Is the killer a client?
		{
			eventKeys->SetInt("attacker", pScorer->GetUserID() );

			if( info.GetDamageType() & DMG_HEADSHOT )
			{
				//to enable drawing the headshot icon as well as the weapon icon, 
				bHeadshot = true;
			}

			if ( pInflictor )
			{
				if ( pInflictor == pScorer )
				{
					// If the inflictor is the killer,  then it must be their current weapon doing the damage
					if ( pScorer->GetActiveWeapon() )
					{
						killer_weapon_name = pScorer->GetActiveWeapon()->GetClassname(); //GetDeathNoticeName();
					}
				}
				else
				{
					if( ToTerrorPlayer(pInflictor) && ToTerrorPlayer(pInflictor)->IsA(ZOMBIE_BOOMER) )
					{
						// Boomer damage is special cased for scoring hits like this.  Attacker is person who popped him, inflictor is him
						killer_weapon_name = "boomer";
					}
					else
					{
						killer_weapon_name = STRING( pInflictor->m_iClassname );  // it's just that easy
					}
				}
			}
		}
		else
		{
			if ( !pInflictor || !pKiller )
				return;

			killer_weapon_name = STRING( pInflictor->m_iClassname );
			// For backwards compatibility, a non-player killer used to set this to 0, not leave unset.
			eventKeys->SetInt("attacker", 0 );
			eventKeys->SetInt("attackerentid", pKiller->entindex() );
		}

		// strip the NPC_* or weapon_* from the inflictor's classname
		if ( strncmp( killer_weapon_name, "weapon_", 7 ) == 0 )
		{
			killer_weapon_name += 7;
		}
		else if ( strncmp( killer_weapon_name, "func_", 5 ) == 0 )
		{
			killer_weapon_name += 5;
		}
		else if( strncmp( killer_weapon_name, "pipe_bomb", 9 ) == 0 )	//"pipe_bomb_projectile"	
		{
			killer_weapon_name = "pipe_bomb";
		}

		if( FStrEq( killer_weapon_name, "pistol") && pScorer )
		{
			CTerrorPlayer *pTerrorScorer = assert_cast< CTerrorPlayer * >( pScorer );
			CTerrorWeapon *currentWeapon = pTerrorScorer->GetActiveTerrorWeapon();
			if( currentWeapon && currentWeapon->IsDualWielding() )
				killer_weapon_name = "dual_pistols";
		}

		eventKeys->SetString("weapon", killer_weapon_name );
		eventKeys->SetInt("headshot", bHeadshot ? 1 : 0 );
		eventKeys->SetInt("type", info.GetDamageType() );
		eventKeys->SetInt("priority", bHeadshot ? 8 : 7 );	// HLTV event priority, not transmitted

		if ( victimPlayer )
		{
			eventKeys->SetInt( "abort", !victimPlayer->ShouldShowDeathMessage() );
		}

		eventKeys->SetFloat( "victim_x", victim->WorldSpaceCenter().x );
		eventKeys->SetFloat( "victim_y", victim->WorldSpaceCenter().y );
		eventKeys->SetFloat( "victim_z", victim->WorldSpaceCenter().z );

		eventKeys->SetString("victimname", "" );
		eventKeys->SetInt( "attackerisbot", !attackingPlayer || attackingPlayer->IsBot() );

		if ( attacker && attacker->GetTeamNumber() == TEAM_ZOMBIE )
		{
			ZombieClassType attackerClass = ZOMBIE_NORMAL;
			if ( attackingPlayer )
			{
				attackerClass = attackingPlayer->GetClass();
			}
			else
			{
				const Infected *infected = dynamic_cast< const Infected * >( attacker );
				if ( infected )
				{
					attackerClass = infected->GetClass();
				}
			}

			switch ( attackerClass )
			{
			case ZOMBIE_TANK:
				eventKeys->SetString( "attackername", "Tank" );
				break;
			case ZOMBIE_HUNTER:
				eventKeys->SetString( "attackername", "Hunter" );
				break;
			case ZOMBIE_BOOMER:
				eventKeys->SetString( "attackername", "Boomer" );
				break;
			case ZOMBIE_SMOKER:
				eventKeys->SetString( "attackername", "Smoker" );
				break;
			case ZOMBIE_JOCKEY:
				eventKeys->SetString( "attackername", "Jockey" );
				break;
			case ZOMBIE_SPITTER:
				eventKeys->SetString( "attackername", "Spitter" );
				break;
			case ZOMBIE_CHARGER:
				eventKeys->SetString( "attackername", "Charger" );
				break;
			case ZOMBIE_WITCH:
				eventKeys->SetString( "attackername", "Witch" );
				break;
			default:
				// If you hit this assert, you missed putting in a case for your special infected.
				assert( !IsSpecialType( attackerClass ) );
				eventKeys->SetString( "attackername", "Infected" );
				break;
			}
		}

		if ( victim && victim->GetTeamNumber() == TEAM_ZOMBIE )
		{
			ZombieClassType victimClass = ZOMBIE_NORMAL;
			if ( victimPlayer )
			{
				victimClass = victimPlayer->GetClass();
				eventKeys->SetInt( "victimisbot", victimPlayer->IsBot() );
			}
			else
			{
				eventKeys->SetInt( "victimisbot", true );
				const Infected *infected = dynamic_cast< const Infected * >( victim );
				if ( infected )
				{
					victimClass = infected->GetClass();
				}
			}

			switch ( victimClass )
			{
			case ZOMBIE_TANK:
				eventKeys->SetString( "victimname", "Tank" );
				break;
			case ZOMBIE_HUNTER:
				eventKeys->SetString( "victimname", "Hunter" );
				break;
			case ZOMBIE_BOOMER:
				eventKeys->SetString( "victimname", "Boomer" );
				break;
			case ZOMBIE_SMOKER:
				eventKeys->SetString( "victimname", "Smoker" );
				break;
			case ZOMBIE_JOCKEY:
				eventKeys->SetString( "victimname", "Jockey" );
				break;
			case ZOMBIE_SPITTER:
				eventKeys->SetString( "victimname", "Spitter" );
				break;
			case ZOMBIE_CHARGER:
				eventKeys->SetString( "victimname", "Charger" );
				break;
			case ZOMBIE_WITCH:
				eventKeys->SetString( "victimname", "Witch" );
				break;
			default:
				eventKeys->SetString( "victimname", "Infected" );
				break;
			}
		}
	}

	bool CTerrorGameRules::InRoundRestart( void )
	{ 
		// need to fudge this because logic_auto checks 1st frame after transition; consider us in restart
		// if we are actually in midst of transition or shortly thereafter
		return ( TheDirector->IsInTransition() || ( TheDirector->IsTransitioned() && gpGlobals->curtime < m_fLevelStartTime + 1.0f ) );
	}

	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::PlayerKilled( CBasePlayer *pVictim, const CTakeDamageInfo &info )
	{
		// Skip CS's TK punishment - gotta vote the punk off!
		CCSGameRules::BaseClass::PlayerKilled( pVictim, info );
	}


	//--------------------------------------------------------------------------------------------------------
	ConVar ZombieSplatSurvivorPitchMin("z_splat_survivor_pitch_min","15", FCVAR_CHEAT);
	ConVar ZombieSplatSurvivorPitchMax("z_splat_survivor_pitch_max","25", FCVAR_CHEAT);
	ConVar ZombieSplatSurvivorYawMin("z_splat_survivor_yaw_min","-10", FCVAR_CHEAT);
	ConVar ZombieSplatSurvivorYawMax("z_splat_survivor_yaw_max","10", FCVAR_CHEAT);
	ConVar ZombieSplatSurvivorShakeAmplitude("z_splat_survivor_shake_amplitude","50", FCVAR_CHEAT);
	ConVar ZombieSplatSurvivorShakeFrequency("z_splat_survivor_shake_frequency","150", FCVAR_CHEAT);
	ConVar ZombieSplatSurvivorShakeDuration("z_splat_survivor_shake_duration","1", FCVAR_CHEAT);
	ConVar ZombieSplatSurvivorShakeRadius("z_splat_survivor_shake_radius","10", FCVAR_CHEAT);


	//--------------------------------------------------------------------------------------------------------
	float CTerrorGameRules::FlPlayerFallDamage( CBasePlayer *basePlayer )
	{
		CTerrorPlayer *player = ToTerrorPlayer(basePlayer);
		if ( !player )
		{
			return BaseClass::FlPlayerFallDamage( basePlayer );
		}

		if ( player->GetGroundEntity() && player->GetGroundEntity()->IsPlayer() )
		{
			if ( player->GetTeamNumber() == TEAM_ZOMBIE && IsASurvivorTeam( player->GetGroundEntity()->GetTeamNumber() ) )
			{				
				// A zombie that lands on a player punches his view.  You will still take damage (or not if zombie) below.
				CTerrorPlayer *them = (CTerrorPlayer *)player->GetGroundEntity();
				float punchPitch = RandomFloat(ZombieSplatSurvivorPitchMin.GetFloat(),ZombieSplatSurvivorPitchMax.GetFloat());
				float punchYaw = RandomFloat(ZombieSplatSurvivorYawMin.GetFloat(),ZombieSplatSurvivorYawMin.GetFloat());
				QAngle punchQangle(punchPitch,punchYaw,0);
				them->SetPunchAngle(punchQangle);
				UTIL_ScreenShakeObject( them, 
										them->GetAbsOrigin(), 
										ZombieSplatSurvivorShakeAmplitude.GetFloat(), 
										ZombieSplatSurvivorShakeFrequency.GetFloat(), 
										ZombieSplatSurvivorShakeDuration.GetFloat(), 
										ZombieSplatSurvivorShakeRadius.GetFloat(), 
										SHAKE_START 
										);
				them->SpeakIfAllowed( "PlayerShoved", SPEECH_PRIORITY_NORMAL );
			}
		}

		if ( !player->IsGhost() )
		{
			player->EmitSound( "Player.StopVoice" );	// stop the Player.Fall that should be playing
		}

		// NOTE: falling damage is ramped from 0 at SafeFallSpeed to 100 at FatalFallSpeed.
		// Modify those vars to control the damage.
		player->m_Local.m_flFallVelocity -= PLAYER_MAX_SAFE_FALL_SPEED;
		float fallDamage = FallingDamageForSpeed( player->m_Local.m_flFallVelocity );

		// Zombies don't take falling damage
		if (player->GetTeamNumber() == TEAM_ZOMBIE)
		{
			player->OnFallDamage( fallDamage ); // let the player know how much he would have taken
			return 0.0f;
		}

		if ( fallDamage > 0.0f )
		{
			player->OnFallDamage( fallDamage );

			// let the bots know
			// TODO: What if causer is a Witch?
			IGameEvent * event = gameeventmanager->CreateEvent( "player_falldamage" );
			if ( event )
			{
				event->SetInt( "userid", player->GetUserID() );
				event->SetFloat( "damage", fallDamage );

				if ( player->GetRecentPusher() && player->GetRecentPusher()->IsPlayer() )
				{
					CTerrorPlayer *pusher = (CTerrorPlayer *)player->GetRecentPusher();
					event->SetInt("causer", pusher->GetUserID() );
				}
				else if ( player->GetRecentPullPlayer() )
				{
					event->SetInt("causer", player->GetRecentPullPlayer()->GetUserID() );
				}
				else if ( player->IsTongueVictim() )
				{
					event->SetInt("causer", player->GetTongueOwner()->GetUserID() );
				}
				else if ( player->GetOtherResponsibleForMovement() && player->GetOtherResponsibleForMovement()->IsPlayer() )
				{
					CTerrorPlayer *mover = (CTerrorPlayer *)player->GetOtherResponsibleForMovement();
					event->SetInt( "causer", mover->GetUserID() );
				}

				event->SetInt( "priority", 4 );	// HLTV event priority, not transmitted
				
				gameeventmanager->FireEvent( event );
			}
		}
		else
		{
			fallDamage = 0.0f; // don't report negative values
		}

		return fallDamage;
	}


	//--------------------------------------------------------------------------------------------------------
	bool CTerrorGameRules::FShouldSwitchWeapon( CBasePlayer *pPlayer, CBaseCombatWeapon *pWeapon )
	{
		// if this is a fake weapon to carry a phys object, always switch to it
		if ( pWeapon->GetSlot() == WEAPON_SLOT_CARRIED_PROP )
			return true;

		return BaseClass::FShouldSwitchWeapon( pPlayer, pWeapon );
	}

	int CTerrorGameRules::GetMaxHumanPlayers() const
	{
		static ConVarRef maxPlayers( "sv_maxplayers" );
		static ConVarRef removeLimit( "sv_removehumanlimit" );
		if ( maxPlayers.GetInt() >= 0 )
			return MIN( maxPlayers.GetInt(), gpGlobals->maxClients );
		if ( removeLimit.GetBool() )
			return gpGlobals->maxClients;

		if ( HasPlayerControlledZombies() )
		{
			return 8;
		}
		
		return 4;
	}

	//--------------------------------------------------------------------------------------------------------
	bool CTerrorGameRules::ClientConnected( edict_t *pEntity, const char *pszName, const char *pszAddress, char *reject, int maxrejectlen )
	{
		int count = 0;
		for ( int i = 1; i <= gpGlobals->maxClients; ++i )
		{
			CBasePlayer *player = UTIL_PlayerByIndex( i );
			if ( player && !player->IsBot() )
			{
				++count;
			}
		}

		int nMaxHumans = GetMaxHumanPlayers();

		if ( count >= nMaxHumans )
		{
			Q_snprintf( reject, maxrejectlen, "Human player limit reached (%d/%d)", count, nMaxHumans );
			return false;
		}

		return BaseClass::ClientConnected( pEntity, pszName, pszAddress, reject, maxrejectlen );
	}


	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::ClientDisconnected( edict_t *pClient )
	{
		CBasePlayer *player = ( CBasePlayer * )CBaseEntity::Instance( pClient );
		TheDirector->OnPlayerDisconnected( ToTerrorPlayer(player) );
		BaseClass::ClientDisconnected( pClient );

		// Do this last, so no more data comes down after the reports have been closed
		ThePlayerReporter->OnPlayerDisconnected( ToTerrorPlayer(player) );
	}


	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::ClientSettingsChanged( CBasePlayer *player )
	{
		// CS Gamerules handles name changes and hint settings
		BaseClass::ClientSettingsChanged( player );

		if ( player->IsBot() )
		{
			player->SetDefaultFOV( 90 );
		}
		else
		{
			// Don't do any of this since FOV is handled client-side for L4D, except for sniper zooming and outro cameras.
//			const char *pszFov = engine->GetClientConVarValue( player->entindex(), "fov_desired" );
//			int iFov = atoi(pszFov);
//			iFov = clamp( iFov, 75, 110 );
//			player->SetDefaultFOV( iFov );
//			player->SetFOV( player, iFov );
		}

		CTerrorPlayer *terrorPlayer = ToTerrorPlayer( player );
		if ( terrorPlayer )
		{
			terrorPlayer->OnClientSettingsChanged();
		}
	}


	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::CheckRestartRound( void )
	{
		// TheDirector handles mp_restartgame logic...
	}

	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::RestartRound( void )
	{
		// Reset game variables
		m_flIntermissionEndTime = 0;
		m_flRestartRoundTime = 0.0;
		m_iRoundWinStatus = WINNER_NONE;

		m_iVersusDistance = 0;
		m_flRecomputeVersusScoreAt = 0;

		for ( int i = 0; i < 4; i++ )
		{
			m_bEscapedOnRescueVehicle[i] = false;
		}

		m_hSurvivalExploiter = NULL;
		m_fSurvivalExploitAmount = 0.0f;
		m_fSurvivalExploitPreviousAmount = 0.0f;
		m_fSurvivalExploitNextDecayTime = 0.0f;
		m_fSurvivalExploitNextDamageTime = 0.0f;
		m_fSurvivalExploitNextSpitTime = 0.0f;
		m_nSurvivalExploitSpitCount = 0;

		m_flRoundStartTime = 0;
		m_flRoundEndTime = 0;
		m_flAccumulatedTime = 0;

		m_iTotalRoundsPlayed++;
		
		m_bFreezePeriod = true;

		ClearSacrificeEscapees();

		ReadMultiplayCvars();

		//the level time stamp must be set before players are spawned
		m_fLevelStartTime = gpGlobals->curtime;

		for ( int i = 1; i <= gpGlobals->maxClients; i++ )
		{
			CTerrorPlayer *pPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

			if ( !pPlayer )
				continue;

			// TERROR: unlink us so we don't get deleted
			pPlayer->SetParent( NULL );
			pPlayer->SetUseEntity( NULL );

			pPlayer->m_iNumSpawns	= 0;
			pPlayer->m_bTeamChanged	= false;
	
			// tricky, make players non solid while moving to their spawn points
			if ( (pPlayer->GetTeamNumber() == TEAM_CT) || (pPlayer->GetTeamNumber() == TEAM_TERRORIST) )
			{
				pPlayer->AddSolidFlags( FSOLID_NOT_SOLID );
			}

			// clear screen fades
			color32 clr = { 0, 0, 0, 0 };
			UTIL_ScreenFade( pPlayer, clr, 0.01, 0.0, FFADE_OUT | FFADE_PURGE );
		}

		// fire global game event
		IGameEvent * event = gameeventmanager->CreateEvent( "round_start_pre_entity" );
		if ( event )
		{
			gameeventmanager->FireEvent( event );
		}

		Commentary_AbortCurrentNode();

		// Respawn entities (glass, doors, etc..)
		CleanUpMap();
	
		// let info_gamemode entities manipulate the map
		FireGameModeOutputsPostSpawn();

		TheDirector->OnRoundStart();
		TheNextBots().OnRoundRestart();
		TheZombieManager->RestartRound();

		// fire global game event
		event = gameeventmanager->CreateEvent( "round_start" );
		if ( event )
		{
			MEM_ALLOC_CREDIT();
			event->SetInt("timelimit", m_iRoundTime );
			event->SetInt("fraglimit", 0 );
			event->SetString("objective","ESCAPE");
			gameeventmanager->FireEvent( event );
		}

		// let info_gamemode entities manipulate the map
		FireGameModeOutputsPreRound();
	}


	//--------------------------------------------------------------------------------------------------------
	bool FindEmptySpace( CBaseEntity *pEntity, unsigned int mask, const Vector &testVector, Vector *testOrigin )
	{
		trace_t trace;
		Vector mins, maxs;
		QAngle angles = pEntity->GetAbsAngles();
		pEntity->CollisionProp()->WorldSpaceSurroundingBounds( &mins, &maxs );
		Vector vPosition = pEntity->GetAbsOrigin();

		// max the bounds relative to the entity origin, not the world origin
		mins -= vPosition;
		maxs -= vPosition;
		
		// shrink the box slightly to account for expanded bounds
		mins += Vector(1,1,1);
		maxs -= Vector(1,1,1);

		// now move up the bottom - assume it is resting on the ground and the bounds
		// need to be moved in order for traces to succeed.
		if ( (maxs.z - mins.z) > 4.0f )
		{
			mins.z += 2.0f;
		}


		Vector dir( -testVector.x, -testVector.y, 0 );
		if ( dir.IsZero() )
		{
			dir.x = RandomFloat( -1, 1 );
			dir.y = RandomFloat( -1, 1 );
		}
		dir.NormalizeInPlace();

		for ( int i=1; i<=100; i += 10 )
		{
			Vector origin = dir * i + vPosition;
			UTIL_TraceHull( origin, origin, mins, maxs, mask, pEntity, COLLISION_GROUP_NONE, &trace );
			if ( !trace.allsolid )
			{
				// don't tunnel through other geometry, quick ray trace heuristic to reject those positions
				CTraceFilterWorldOnly worldFilter;
				UTIL_TraceLine( vPosition, origin, MASK_SOLID, &worldFilter, &trace );
				//NDebugOverlay::Line( vPosition, origin, 255, 255, 0, true, 10 );
				if ( !trace.startsolid && !trace.DidHit() )
				{
					//NDebugOverlay::Box( origin, mins, maxs, 0, 255, 0, 32, 10 );
					*testOrigin = origin;
					return true;
				}
			}
			//NDebugOverlay::Box( origin, mins, maxs, 255, 0, 0, 0, 10 );
		}

		return false;
	}


	//--------------------------------------------------------------------------------------------------------
	bool MovePropAway( CBaseEntity *physicsProp, CBasePlayer *player )
	{
		Vector testOrigin;
		unsigned int mask = physicsProp->PhysicsSolidMaskForEntity();
		Vector oldOrigin = physicsProp->GetAbsOrigin();
		QAngle angles = physicsProp->GetAbsAngles();

		bool foundSpot = false;
		Vector propToPlayer = player->GetAbsOrigin() - physicsProp->GetAbsOrigin();
		if ( FindEmptySpace( physicsProp, mask, propToPlayer, &testOrigin ) )
		{
			foundSpot = true;
		}
		else
		{
			if ( propToPlayer.IsZero() )
			{
				propToPlayer.x = RandomFloat( -1, 1 );
				propToPlayer.y = RandomFloat( -1, 1 );
			}
			propToPlayer.NormalizeInPlace();

			Vector right, up;
			VectorVectors( propToPlayer, right, up );
			if ( FindEmptySpace( physicsProp, mask, right, &testOrigin ) )
			{
				foundSpot = true;
			}
			else
			{
				if ( FindEmptySpace( physicsProp, mask, -right, &testOrigin ) )
				{
					foundSpot = true;
				}
			}
		}

		if ( foundSpot )
		{
			Vector propVelocity;
			AngularImpulse impulse;
			propVelocity.Init();
			impulse.Init();
			physicsProp->SetAbsOrigin( testOrigin );
			physicsProp->VPhysicsGetObject()->SetVelocity( &propVelocity, &impulse );
			physicsProp->VPhysicsGetObject()->SetPosition( testOrigin, angles, true );
		}

		return foundSpot;
	}

	//--------------------------------------------------------------------------------------------------------
	class PhysicsDamage
	{
	public:
		bool operator()( CTerrorPlayer *player )
		{
#ifdef GAME_DLL
			return s_PhysicsDamage_operator.Invoke( [&]() -> bool
			{
#endif
			if ( !player->IsAlive() || player->IsGhost() || player->GetMoveType() == MOVETYPE_NOCLIP )
				return true;

			trace_t trace;
			CTraceFilterOnlyPhysicsDamage traceFilter( player, COLLISION_GROUP_NONE );
			UTIL_TraceEntity( player, player->GetAbsOrigin(), player->GetAbsOrigin(), player->PlayerSolidMask(), &traceFilter, &trace );
			if ( trace.fraction != 0.0f || !trace.m_pEnt )
				return true;

			// collision!
			CPhysicsProp *physicsProp = dynamic_cast< CPhysicsProp * >(trace.m_pEnt);
			if ( !physicsProp || !physicsProp->VPhysicsGetObject() )
				return true;

			float mass = physicsProp->GetMass();
			if ( mass == 1 )
			{
				// held object?  make it move back
				for ( int i=1; i<=gpGlobals->maxClients; ++i )
				{
					CTerrorPlayer *propMover = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );
					if ( propMover && propMover != player && propMover->IsHoldingEntity( physicsProp ) )
					{
						propMover->ForceDropOfCarriedPhysObjects( physicsProp );

						Vector propVelocity;
						AngularImpulse impulse;
						physicsProp->VPhysicsGetObject()->GetVelocity( &propVelocity, &impulse );

						propVelocity *= -0.5f;
						physicsProp->VPhysicsGetObject()->SetVelocity( &propVelocity, &impulse );
						return true;
					}
				}
			}

			if ( mass <= 20 )
			{
				MovePropAway( physicsProp, player );
				return true;	// skip held objects and other small objects
			}

			Vector propVelocity;
			AngularImpulse impulse;
			physicsProp->VPhysicsGetObject()->GetVelocity( &propVelocity, &impulse );
			Vector velocity = (propVelocity - player->GetAbsVelocity());
			float propSpeed = propVelocity.NormalizeInPlace();
			float speed = velocity.NormalizeInPlace();
			speed = MIN( speed, propSpeed );

			if ( mass <= 100.0f && player->IsOnASurvivorTeam() )
			{
				CTerrorPlayer *propMover = ToTerrorPlayer( physicsProp->HasPhysicsAttacker( 1.0f ) );
				if ( propMover && propMover->IsOnASurvivorTeam() )
				{
					// survivor just threw this object at another survivor.  ignore damage.
					MovePropAway( physicsProp, player );
					return true;
				}
			}

			CTerrorPlayer *propMover = ToTerrorPlayer( physicsProp->HasPhysicsAttacker( 10.0f ) );

			const float MinMass = 20.0f;
			const float MaxMass = 1000.0f;

			const float MinSpeed = 0.0f;
			const float MaxSpeed = 100.0f;

			const float MaxDamage = 100.0f;

			mass = clamp( mass, MinMass, MaxMass );
			speed = clamp( speed, MinSpeed, MaxSpeed );
			float damage = MaxDamage;

			// Smaller objects need to move at high speed to deal damage
			const float massLimit = g_Zone.PropMassLimit ? g_Zone.ReadPropMassLimit() : 900.0f;
			if ( speed < 100 && mass < massLimit )
			{
				if ( !sv_turbophysics_shadow.GetBool() )
				{
					if ( g_Zone.NoPropPush || MovePropAway( physicsProp, player ) )
					{
						return true;
					}
					else
					{
						Vector toPlayer = player->GetAbsOrigin() - physicsProp->GetAbsOrigin();
						float flDot = DotProduct( toPlayer, propVelocity );
						if ( flDot < 0 ) // not moving toward the player
							return true;

						// Without a physics shadow, the prop will roll right through us.  This will help.
						propVelocity *= -40.0f;
						impulse.Init();
						physicsProp->VPhysicsGetObject()->SetVelocity( &propVelocity, &impulse );
						return true;
					}
				}
				return true;
			}


			if ( !player->IsIncapacitated() && speed < 50.0f )
			{
				// See about warping the player above the prop
				Vector start = player->GetAbsOrigin();
				Vector end( start );

				Vector mins, maxs;
				physicsProp->CollisionProp()->WorldSpaceSurroundingBounds( &mins, &maxs );

				for ( float z=start.z; z<=maxs.z + 1.0f; ++z )
				{
					end.z = z;
					UTIL_TraceEntity( player, end, end, player->PlayerSolidMask(), player, COLLISION_GROUP_NONE, &trace );
					if ( !trace.allsolid && trace.fraction > 0.0f )
					{
						if ( g_Zone.NoPropLift )
							return true;
						UTIL_LogPrintf( "(PHYSICS) %s was moved above a prop (%f %f %f) to (%f %f %f)\n",
							player->GetPlayerName(),
							start.x, start.y, start.z,
							trace.endpos.x, trace.endpos.y, trace.endpos.z );
						player->SetAbsOrigin( trace.endpos );
						return true;
					}
				}
			}

			const float MinSpeedAmount = (mass <= 100.0f ) ? 0.0f : 0.5f;

			// Adjust damage by mass
			float massRange = MaxMass - MinMass;
			float massScale = 1.0f - (MaxMass - mass) / massRange;

			// Adjust damage by speed
			float speedRange = MaxSpeed - MinSpeed;
			float speedScale = MinSpeedAmount + (1.0f - MinSpeedAmount) * ( 1.0f - (MaxSpeed - speed) / speedRange );

			damage = damage * massScale * speedScale;
			if ( damage <= 0.0f )
				return true;

			if ( propSpeed < 50.0f )
				return true;

			UTIL_LogPrintf( "(PHYSICS) %s was hit for %.1f damage by a physics obs of mass %.2f(%.2f), moving at a relative speed %.2f(%.2f), moved by %s\n",
				player->GetPlayerName(), damage, mass, massScale, speed, speedScale,
				(propMover)?propMover->GetPlayerName():"nobody" );

			CTakeDamageInfo damageInfo( physicsProp, propMover, damage, DMG_CRUSH );
			CalculateMeleeDamageForce( &damageInfo, velocity, player->WorldSpaceCenter(), damage );
			ClearMultiDamage();
			player->DispatchTraceAttack( damageInfo, velocity, &trace ); 
			ApplyMultiDamage();

			return true;
#ifdef GAME_DLL
			}, this, player );
#endif
		}
	};

	//--------------------------------------------------------------------------------------------------------
	class MarkAsNotPresentAtSurvivalStart
	{
	public:
		bool operator()( CTerrorPlayer *player )
		{
			player->SetWasPresentAtSurvivalStart( false );
			return true;
		}
	};

	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::Think( void )
	{
		// add EF_NOINTERP to players who just teleported.
		for ( int i=m_teleportedPlayers.Count()-1; i>=0; --i )
		{
			TeleportedPlayer teleport = m_teleportedPlayers[i];
			bool prune = (teleport.time + 0.25f < gpGlobals->curtime);
			if ( teleport.player.Get() )
			{
				teleport.player.Get()->AddEffects( EF_NOINTERP );
			}
			else
			{
				prune = true;
			}
			if ( prune )
			{
				m_teleportedPlayers.Remove( i );
			}
		}

		BaseClass::Think();

		PhysicsDamage physicsDamage;
		ForEachTerrorPlayer( physicsDamage );

		CUtlVector< CBaseEntity * > pushedEntities;
		CTeam *survivors = GetGlobalTeam( TEAM_SURVIVOR );
		for ( int i=0; i<survivors->GetNumPlayers(); ++i )
		{
			CTerrorPlayer *player = ToTerrorPlayer( survivors->GetPlayer( i ) );
			if ( player && player->GetPushEntity() )
			{
				CBaseEntity *pushEntity = player->GetPushEntity();
				IPhysicsObject *pObj = pushEntity->VPhysicsGetObject();
				if ( !pObj )
					continue;

				Vector vel;
				AngularImpulse impulse;
				pObj->GetVelocity( &vel, &impulse );

				if ( vel.IsLengthGreaterThan( 100.0f ) )
					continue;

				if ( impulse.IsLengthGreaterThan( 100.0f ) )
					continue;

				bool pushing = ( player->m_nButtons & IN_FORWARD ) != 0;
				bool pulling = ( player->m_nButtons & IN_BACK ) != 0;

				if ( pushedEntities.HasElement( pushEntity ) )
				{
					continue;
				}

				pushedEntities.AddToTail( pushEntity );

				Vector pushDir( vec3_origin );
				Vector pushOrigin( vec3_origin );

				Vector forward;
				player->EyeVectors( &forward, NULL, NULL );
				forward.z = 0;
				forward.NormalizeInPlace();
				if ( pulling && !pushing )
				{
					forward *= -1;
				}
				if ( !pushing && !pulling )
				{
					forward = vec3_origin;
				}
				pushDir += forward;
				pushOrigin += player->EyePosition();

				float forceScale = 1.0f;

				float distance = pushEntity->CollisionProp()->CalcDistanceFromPoint( player->WorldSpaceCenter() );
				if ( distance > 64 )
				{
					forceScale = 0;
				}

				CUtlVector< CTerrorPlayer * > pushingPlayers;
				pushingPlayers.AddToTail( player );
				int numPushingPlayers = 1;
				for ( int j=i+1; j<survivors->GetNumPlayers(); ++j )
				{
					CTerrorPlayer *otherPlayer = ToTerrorPlayer( survivors->GetPlayer( j ) );
					if ( otherPlayer && otherPlayer->GetPushEntity() == pushEntity )
					{
						bool pushing = ( otherPlayer->m_nButtons & IN_FORWARD ) != 0;
						bool pulling = ( otherPlayer->m_nButtons & IN_BACK ) != 0;

						++numPushingPlayers;
						pushingPlayers.AddToTail( otherPlayer );

						Vector forward;
						player->EyeVectors( &forward, NULL, NULL );
						forward.z = 0;
						forward.NormalizeInPlace();
						if ( pulling && !pushing )
						{
							forward *= -1;
						}
						if ( !pushing && !pulling )
						{
							forward = vec3_origin;
						}
						pushDir += forward;
						pushOrigin += player->EyePosition();

						float distance = pushEntity->CollisionProp()->CalcDistanceFromPoint( otherPlayer->WorldSpaceCenter() );
						if ( distance < 64 )
						{
							forceScale++;
						}
					}
				}

				pushOrigin /= numPushingPlayers;
				Vector pushForce = pushDir * ZombiePushForce.GetFloat() * forceScale;

				if ( pObj && !pushForce.IsZero() )
				{
					float mass = pObj->GetMass();
					if ( mass <= ZombiePushMaxMass.GetFloat() * numPushingPlayers )
					{
						pObj->ApplyForceOffset( pushForce, pushOrigin );
					}
				}
			}
		}

		// Network to the client
		m_bAreTeamsFlipped = TheDirector->AreTeamsFlipped();
		m_bInSecondHalfOfRound = TheDirector->InSecondHalfOfRound();
		m_bIsTransitioningToNextMap = TheDirector->IsTransitioningToNextMap();
		m_bIsVersusVoteRestarting = TheDirector->GetVersusMode()->IsVersusVoteRestarting();

		// If the game is running, update team scores regularly to catch distance travelled
		if ( m_flRecomputeVersusScoreAt < gpGlobals->curtime && IsVersusMode() ) 
		{
			if ( !TheDirector->IsMissionOver() )
			{
				RecomputeTeamScores( false );
			}
			m_flRecomputeVersusScoreAt = gpGlobals->curtime + 1.0;
		}

		if ( IsSurvivalMode() )
		{
			// This code catches the obscure unknown cases where players get to a place that infected
			// can't path to in Survival mode. If they accumulate enough cases of failed nav it 
			// dumps acid on the area to give an indication of where the bad area is and hurts them 
			// directly in case the acid can't reach them in that area.
			//
			// If they've invoked the acid wrath too many times it invalidates their score because
			// they're probably doing something shady to exploit the exploit catcher.
			if ( m_fSurvivalExploitAmount > 0.0f )
			{
				float flChangeAmount = m_fSurvivalExploitAmount - m_fSurvivalExploitPreviousAmount;
				if ( flChangeAmount > 0.0f )
				{
					// Cap how much it can increase in a single think
					m_fSurvivalExploitPreviousAmount += MIN( 4.0f, flChangeAmount );
					m_fSurvivalExploitAmount = m_fSurvivalExploitPreviousAmount;

					// It's increased since the last think, so reset the decay delay to 2.5 seconds
					m_fSurvivalExploitNextDecayTime = gpGlobals->curtime + 2.5f;

					if ( m_fSurvivalExploitAmount > SURVIVAL_EXPLOIT_THRESHOLD )
					{
						// The threshold has been reached!
						CBasePlayer *pExploiter = m_hSurvivalExploiter.Get();
						if ( pExploiter )
						{
							if ( gpGlobals->curtime > m_fSurvivalExploitNextDamageTime )
							{
								// Hurt them 10 damage per second
								pExploiter->TakeDamage( CTakeDamageInfo( pExploiter, pExploiter, 10, DMG_GENERIC ) );
								m_fSurvivalExploitNextDamageTime = gpGlobals->curtime + 1.0f;
							}

							if ( gpGlobals->curtime > m_fSurvivalExploitNextSpitTime )
							{
								// Unleash acid straight down every 7 seconds
								m_nSurvivalExploitSpitCount++;
								CSpitterProjectile::Create( pExploiter->WorldSpaceCenter(), QAngle( -90.0f, 0.0f, 0.0f ), Vector( 0.0f, 0.0f, -5.0f ), AngularImpulse( RandomFloat( -10, 10 ), RandomFloat( -10, 10 ), 0.0f ), pExploiter );
								m_fSurvivalExploitNextSpitTime = gpGlobals->curtime + SPITTER_ACID_LIFETIME;
							}
						}
					}
				}
				else if ( gpGlobals->curtime > m_fSurvivalExploitNextDecayTime )
				{
					// It hasn't increased for 2.5 seconds, so start decaying the accumulated exploit amount
					// Start the decay at half the threshold so that massive accumulated amount aren't held
					// steady above the threshold by false positive path fail cases
					float flNewExploitAmount = MIN( SURVIVAL_EXPLOIT_THRESHOLD * 0.5f, m_fSurvivalExploitAmount ) - gpGlobals->frametime;
					m_fSurvivalExploitAmount = MAX( 0.0f, flNewExploitAmount );
					m_fSurvivalExploitPreviousAmount = m_fSurvivalExploitAmount;
				}

				//DevMsg( "Survival exploit amount: %.1f\n", m_fSurvivalExploitAmount );
			}

			// If cheats are ever on, or they caused acid to spawn in unnavable areas 4 times,
			// mark the players as not being present when the round started, so they don't
			// get valid times and upload them to the leaderboard
			static ConVarRef sv_cheats( "sv_cheats" );
			
			if ( ( sv_cheats.IsValid() && sv_cheats.GetBool() ) || m_nSurvivalExploitSpitCount >= 4 )
			{
				MarkAsNotPresentAtSurvivalStart notPresent;
				ForEachTerrorPlayer( notPresent, true );
			}
		}
	}	


	//--------------------------------------------------------------------------------------------------------
	bool CTerrorGameRules::TeamFull( int team_id )
	{
		CheckLevelInitialized();

		switch ( team_id )
		{
			case TEAM_SURVIVOR:
			case TEAM_L4D1_SURVIVOR:
				return TheDirector->IsTeamFull( team_id, CDirector::ALL_PLAYERS );

			case TEAM_ZOMBIE:
				return false;
		}

		return false;
	}


	//--------------------------------------------------------------------------------------------------------
	bool CTerrorGameRules::FPlayerCanRespawn( CBasePlayer *pBasePlayer )
	{
		CCSPlayer *pPlayer = ToCSPlayer( pBasePlayer );
		if ( !pPlayer )
			Error( "FPlayerCanRespawn: pPlayer=0" );

		// Tabulate the number of players on each team.
		m_iNumCT = GetGlobalTeam( TEAM_CT )->GetNumPlayers();
		m_iNumTerrorist = GetGlobalTeam( TEAM_TERRORIST )->GetNumPlayers();

		if ( m_iNumTerrorist > 0 )
		{
			if ( pPlayer->GetTeamNumber() == TEAM_SURVIVOR && m_iNumTerrorist == 1 )
			{
				// We're the first survivor in, so we can spawn
				return true;
			}

			// Zombies always spawn alive, Give survivors more time to start
			if ( pPlayer->GetTeamNumber() == TEAM_SURVIVOR )
			{
				// If at least one survivor is still *in* the spawn area, allow him to spawn in.
				if ( TheDirector->IsAnySurvivorInStartArea() || !TheDirector->HasAnySurvivorLeftSafeArea() )
				{
					return true;
				}

				// If at least one survivor is still close to the spawn area, allow him to spawn in.
				LowestFlowDistance lowestFlow( TEAM_SURVIVOR );
				ForEachTerrorPlayer( lowestFlow );

				if ( lowestFlow.m_flow < ZombieSpawnFlowLimit.GetFloat() )
				{
					return true;
				}

				//If this player just connected and fadetoblack is on, then maybe
				//the server admin doesn't want him peeking around.
				color32_s clr = {0,0,0,0};
				if ( mp_fadetoblack.GetInt() != 0 )
					UTIL_ScreenFade( pPlayer, clr, 3, 3, FFADE_OUT | FFADE_STAYOUT );

				return false;
			}
		}

		// Player cannot respawn twice in a round
		if ( pPlayer->m_iNumSpawns > 0 && m_bFirstConnected )
			return false;

		return true;
	}

	
	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::TerminateRound(float tmDelay, int iReason )
	{
		variant_t emptyVariant;
		int iWinnerTeam = WINNER_NONE;
		const char *text = "#Game_Commencing";

		switch ( iReason )
		{
			case Target_Bombed:	
				text = "The helicopter has arrived!"; // TERROR
				iWinnerTeam = WINNER_TER;
				break;

			case Terrorists_Win:
				text = "#Terrorists_Win";
				iWinnerTeam = WINNER_TER;
				break;

			case Bomb_Defused:
				text = "The radio has been destroyed!"; // TERROR
				iWinnerTeam = WINNER_CT;
				break;

			case CTs_Win:
				text = "#CTs_Win";
				iWinnerTeam = WINNER_CT;
				break;

			case Game_Commencing:
				text = "#Game_Commencing";
				iWinnerTeam = WINNER_DRAW;
				break;

			case Round_Draw:
				text = "#Round_Draw";
				iWinnerTeam = WINNER_DRAW;
				break;

			default:
				DevMsg("TerminateRound: unknown round end ID %i\n", iReason );
				break;
		}

		m_iRoundWinStatus = iWinnerTeam;

		if ( !TheDirector->IsTransitioned() )
		{
			m_flRestartRoundTime = gpGlobals->curtime + tmDelay;
		}

		IGameEvent * event = gameeventmanager->CreateEvent( "round_end" );
		if ( event )
		{
			event->SetInt( "winner", iWinnerTeam );
			event->SetInt( "reason", iReason );
			event->SetString( "message", text );
			gameeventmanager->FireEvent( event );
		}
	}

    
	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::CleanUpMap( void )
	{
		// don't need to clean up map unless we are restarting the same map we've been playing
		if ( !TheDirector->IsMapRestart() )
			return;

		if (IsLogoMap())
			return;

		// Recreate all the map entities from the map data (preserving their indices),
		// then remove everything else except the players.

		TheDirector->GetChallengeMode()->RemoveScriptSpawnedEntities();

		// Get rid of all entities except players.
		CBaseEntity *pCur = gEntList.FirstEnt();
		while ( pCur )
		{
			CWeaponCSBase *pWeapon = dynamic_cast< CWeaponCSBase* >( pCur );
			// Weapons with owners don't want to be removed..
			if ( pWeapon )
			{
				if ( pWeapon->ShouldRemoveOnRoundRestart() )
				{
					UTIL_Remove( pCur );
				}
			}
			// remove entities that has to be restored on roundrestart (breakables etc)
			else if ( !FindInList( s_TerrorPreserveEnts, pCur->GetClassname() ) 
					&& !Commentary_IsCommentaryEntity( pCur ) )
			{
				UTIL_Remove( pCur );
			}

			pCur = gEntList.NextEnt( pCur );
		}

		// Really remove the entities so we can have access to their slots below.
		gEntList.CleanupDeleteList();
		engine->AllowImmediateEdictReuse();

		// Cancel all queued events, in case a func_bomb_target fired some delayed outputs that
		// could kill respawning CTs
		g_EventQueue.Clear();

		// unblock all nav areas
		FOR_EACH_VEC( TheNavAreas, it )
		{
			TheNavAreas[it]->UnblockArea();
		}

		// Initialize the script system so it can modify entity spawns if desired
		InitScripts();

		// Now reload the map entities.
		class CTerrorMapEntityFilter : public IMapEntityFilter
		{
		public:
			virtual bool ShouldCreateEntity( const char *pClassname )
			{
				// Don't create entities restored by the ItemManager revisit code
				if ( IsVersusMode() && !TheDirector->GetItemManager()->ShouldRecreateEntityOnCleanupMap( pClassname ) )
 				{
 					return false;
 				}
				// Don't recreate the preserved entities.
				else if ( !FindInList( s_TerrorPreserveEnts, pClassname ) )
				{
					return true;
				}
				else
				{
					// Increment our iterator since it's not going to call CreateNextEntity for this ent.
					if ( m_iIterator != g_MapEntityRefs.InvalidIndex() )
						m_iIterator = g_MapEntityRefs.Next( m_iIterator );

					return false;
				}
			}


			virtual CBaseEntity* CreateNextEntity( const char *pClassname )
			{
				if ( m_iIterator == g_MapEntityRefs.InvalidIndex() )
				{
					// This shouldn't be possible. When we loaded the map, it should have used 
					// CCSMapLoadEntityFilter, which should have built the g_MapEntityRefs list
					// with the same list of entities we're referring to here.
					Assert( false );
					return NULL;
				}
				else
				{
					CMapEntityRef &ref = g_MapEntityRefs[m_iIterator];
					m_iIterator = g_MapEntityRefs.Next( m_iIterator );	// Seek to the next entity.

					if ( ref.m_iEdict == -1 || INDEXENT( ref.m_iEdict ) )
					{
						// Doh! The entity was delete and its slot was reused.
						// Just use any old edict slot. This case sucks because we lose the baseline.
						return CreateEntityByName( pClassname );
					}
					else
					{
						// Cool, the slot where this entity was is free again (most likely, the entity was 
						// freed above). Now create an entity with this specific index.
						return CreateEntityByName( pClassname, ref.m_iEdict );
					}
				}
			}

		public:
			int m_iIterator; // Iterator into g_MapEntityRefs.
		};
		CTerrorMapEntityFilter filter;
		filter.m_iIterator = g_MapEntityRefs.Head();

		// DO NOT CALL SPAWN ON info_node ENTITIES!

		MapEntity_ParseAllEntities( engine->GetMapEntitiesString(), &filter, true );

		extern void ApplyCommentaryModifications();
		ApplyCommentaryModifications();
	}


	//--------------------------------------------------------------------------------------------------------
	// info_gamemode entities add/delete entities based on the current game mode. They will also flush the
	// event queue to ensure that all entitiy IO is completed before the game continues.
	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::FireGameModeOutputsPostSpawn( void )
	{
		CBaseEntity *pTarget = NULL;
		while( 1 )
		{
			pTarget = gEntList.FindEntityByClassname( pTarget, "info_gamemode" );
			if ( !pTarget )
				break;

			variant_t emptyVariant;
			pTarget->AcceptInput( "PostSpawnActivate", NULL, NULL, emptyVariant, 0 );
		}		
	}

	//--------------------------------------------------------------------------------------------------------
	// info_gamemode entities add/delete entities based on the current game mode. They will also flush the
	// event queue to ensure that all entitiy IO is completed before the game continues.
	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::FireGameModeOutputsPreRound( void )
	{
		CBaseEntity *pTarget = NULL;
		while( 1 )
		{
			pTarget = gEntList.FindEntityByClassname( pTarget, "info_gamemode" );
			if ( !pTarget )
				break;

			variant_t emptyVariant;
			pTarget->AcceptInput( "PreRoundActivate", NULL, NULL, emptyVariant, 0 );
		}		
	}


	//--------------------------------------------------------------------------------------------------------
	// functor to find the nearest (visible) player on a team
	class TeamScan
	{
	public:
		TeamScan( CBasePlayer *me, int team, const Vector &ground )
		{
			m_me = me;
			m_team = team;
			m_ground = ground;

			m_visiblePlayer = m_hiddenPlayer = NULL;
			m_visibleRange = m_hiddenRange = 9999999.0f;
		}

		bool operator() ( CBasePlayer *player )
		{
			if (player != m_me && player->IsAlive() && (m_team == TEAM_ANY || player->GetTeamNumber() == m_team))
			{
				Vector to = player->GetAbsOrigin() - m_ground;
				float range = to.NormalizeInPlace();

				if (range > m_hiddenRange)
					return true;

				bool isVisible = false;

				if (range < m_visibleRange)
				{
					// check LOS to gut
					trace_t trace;
					CTraceFilterNoNPCsOrPlayer traceFilter( m_me, COLLISION_GROUP_NONE );
					UTIL_TraceLine( m_ground + VEC_VIEW, player->WorldSpaceCenter(), MASK_L4D_VISION, &traceFilter, &trace );
					if (!trace.DidHit())
					{
						isVisible = true;
					}
					else
					{
						// trace to eye
						UTIL_TraceLine( m_ground + VEC_VIEW, player->EyePosition(), MASK_L4D_VISION, &traceFilter, &trace );
						if (!trace.DidHit())
						{
							isVisible = true;
						}
						else
						{
							// trace to feet
							UTIL_TraceLine( m_ground + VEC_VIEW, player->GetAbsOrigin(), MASK_L4D_VISION, &traceFilter, &trace );
							if (!trace.DidHit())
							{
								isVisible = true;
							}
						}
					}
				}

				if (isVisible)
				{
					if (range < m_visibleRange)
					{
						m_visibleRange = range;
						m_visiblePlayer = player;
					}
				}
				else
				{
					m_hiddenRange = range;
					m_hiddenPlayer = player;
				}
			}

			return true;
		}

		CBasePlayer *GetVisiblePlayer( void ) const
		{
			return m_visiblePlayer;
		}

		CBasePlayer *GetHiddenPlayer( void ) const
		{
			return m_hiddenPlayer;
		}

	private:
		CBasePlayer *m_me;
		int m_team;
		Vector m_ground;

		CBasePlayer *m_visiblePlayer;
		float m_visibleRange;

		CBasePlayer *m_hiddenPlayer;
		float m_hiddenRange;
	};


	//--------------------------------------------------------------------------------------------------------
	Vector DropToGround( CBaseEntity *pMainEnt, const Vector &vPos, const Vector &vMins, const Vector &vMaxs );
	extern CBaseEntity *g_ActiveRescue;
	CBaseEntity *CTerrorGameRules::GetPlayerSpawnSpot( CBasePlayer *pPlayer )
	{
		// get valid spawn point
		QAngle angles( vec3_angle );
		Vector spot( vec3_origin );
		if (pPlayer->GetTeamNumber() == TEAM_ZOMBIE)
		{
			if ( TheZombieManager->IsZombieSpawnPosValid() )
			{
				spot = TheZombieManager->GetZombieSpawnPos();
			}			
		}
		else	// TEAM_SURVIVOR
		{
			const Checkpoint *checkpoint = g_RespawningCheckpoint;
			if ( !g_RespawningCheckpoint )
			{
				checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
			}

			if ( g_ActiveRescue )
			{
				spot = g_ActiveRescue->GetAbsOrigin() + Vector( 0, 0, 1 );
				angles = g_ActiveRescue->GetAbsAngles();
			}
			else if (checkpoint)
			{
				// use pre-selected spawn
				checkpoint->GetSpawnPosition( &spot, &angles);
			}
			else
			{
				GetPlayerSpawnPosition( INVALID_SURVIVOR_CHARACTER, &spot, &angles );
			}
		}


		// drop down to ground
		Vector ground = DropToGround( pPlayer, spot, VEC_HULL_MIN, VEC_HULL_MAX );

		// PC zombies spawn facing the nearest visible survivor (or nearest survivor, if none are visible)
		if ( pPlayer->GetTeamNumber() == TEAM_ZOMBIE && !pPlayer->IsBot() )
		{
			TeamScan scan( pPlayer, TEAM_SURVIVOR, ground );
			ForEachPlayer( scan );

			CBasePlayer *target = scan.GetVisiblePlayer();
			if ( !target )
			{
				target = scan.GetHiddenPlayer();
			}

			if ( target )
			{
				VectorAngles( target->GetAbsOrigin() - ground, angles );
			}
		}

		// relocate the player
		pPlayer->Teleport( &ground, &angles, &vec3_origin );
		pPlayer->m_Local.m_vecPunchAngle = vec3_angle;

		// track teleported players to set EF_NOINTERP for a short duration afterwards.
		// This fixes people seeing the teleporting player whip through the air.
		TeleportedPlayer teleport = { pPlayer, gpGlobals->curtime };
		m_teleportedPlayers.AddToTail( teleport );

		return NULL;
	}


	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::OnPlayerTeleported( CTerrorPlayer *player )
	{
		TeleportedPlayer teleport = { player, gpGlobals->curtime };
		m_teleportedPlayers.AddToTail( teleport );
	}


	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::InitScripts( void )
	{
		TheDirector->InitScripts();
	}


	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::CreateStandardEntities( void )
	{
		// Create the player resource
		g_pPlayerResource = (CPlayerResource*)CBaseEntity::Create( "terror_player_manager", vec3_origin, vec3_angle );

		CBaseEntity::Create("vote_controller", vec3_origin, vec3_angle);
		new CChangeDifficultyIssue;
		new CRestartGameIssue;
		new CKickIssue;
		new CChangeMissionIssue;
		new CReturnToLobbyIssue;
		new CChangeChapterIssue;
		new CChangeAllTalkIssue;

		if ( gpGlobals->eLoadType == MapLoad_NewGame )
		{
			// Create the entity that will send our data to the client.
			CBaseEntity *pEnt = gEntList.FindEntityByClassname( NULL, "terror_gamerules" );
			if ( pEnt )
				UTIL_RemoveImmediate( pEnt );

			pEnt = CBaseEntity::Create( "terror_gamerules", vec3_origin, vec3_angle );
			Assert( pEnt );
		}
	}

	//--------------------------------------------------------------------------------------------------------
	class CTraceFilterIgnoreActors : public CTraceFilterSimple
	{
		bool m_bHitTanks;
		int m_teamNumber;
	public:
		DECLARE_CLASS( CTraceFilterIgnoreActors, CTraceFilterSimple );
		CTraceFilterIgnoreActors( const IHandleEntity *passentity, int collisionGroup, int teamNumber, bool bHitTanks = false ) : BaseClass( passentity, collisionGroup )
		{
			m_teamNumber = teamNumber;
			m_bHitTanks = bHitTanks;
		}
		virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
		{
			if ( CTraceFilterSimple::ShouldHitEntity( pHandleEntity, contentsMask ) )
			{
				CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );
				if ( pEntity && pEntity->MyCombatCharacterPointer() )
				{
					if ( m_teamNumber == TEAM_ANY || m_teamNumber == pEntity->GetTeamNumber() )
					{
						if ( !m_bHitTanks || !pEntity->MyCombatCharacterPointer()->IsA( ZOMBIE_TANK ) )
						{
							return false;
						}
						else
						{
							return true;
						}
					}
				}
				return true;
			}

			return false;
		}
	};
	//--------------------------------------------------------------------------------------------------------
	// trace line rules
	float CTerrorGameRules::WeaponTraceEntity( CBaseEntity *pEntity, const Vector &vecStart, const Vector &vecEnd,
		unsigned int mask, trace_t *ptr )
	{
		// molotovs don't hit actors
		if ( pEntity->GetDamageType() & DMG_BURN )
		{
			CTraceFilterIgnoreActors traceFilter( pEntity, pEntity->GetCollisionGroup(), TEAM_ANY, ZombieTanksBlockMolotovs.GetBool() );
			UTIL_TraceEntity( pEntity, vecStart, vecEnd, mask, &traceFilter, ptr );
			return 1.0f;
		}

		// pipe bombs do so they can explode on impact
		if ( pEntity->GetDamageType() & DMG_BLAST )
		{
			CTraceFilterIgnoreActors traceFilter( pEntity, pEntity->GetCollisionGroup(), TEAM_ANY );
			UTIL_TraceEntity( pEntity, vecStart, vecEnd, mask, &traceFilter, ptr );
			return 1.0f;
		}

		// grenade launcher projectiles don't collide with survivors for the first portion of their life
		if ( pEntity->GetDamageType() & DMG_DIRECT )
		{
			CTraceFilterIgnoreActors traceFilter( pEntity, pEntity->GetCollisionGroup(), TEAM_SURVIVOR );
			UTIL_TraceEntity( pEntity, vecStart, vecEnd, mask, &traceFilter, ptr );
			return 1.0f;
		}

		// Spit doesn't hit other infected
		if ( pEntity->GetDamageType() & DMG_SPITTER_ACID )
		{
			CTraceFilterIgnoreActors traceFilter( pEntity, pEntity->GetCollisionGroup(), TEAM_ZOMBIE, false );
			UTIL_TraceEntity( pEntity, vecStart, vecEnd, mask, &traceFilter, ptr );
			return 1.0f;
		}

		UTIL_TraceEntity( pEntity, vecStart, vecEnd, mask, ptr );
		return 1.0f;
	}


	//--------------------------------------------------------------------------------------------------------
	const char *CTerrorGameRules::GetChatFormat( bool bTeamOnly, CBasePlayer *pPlayer )
	{
		if ( !pPlayer )  // dedicated server output
		{
			return NULL;
		}

		const char *pszFormat = NULL;

		// team only
		if ( bTeamOnly == TRUE )
		{
			switch( pPlayer->GetTeamNumber() )
			{
			case TEAM_ZOMBIE:
				pszFormat = "L4D_Chat_Infected";
				break;
			case TEAM_SURVIVOR:
				pszFormat = "L4D_Chat_Survivor";
				break;
			case TEAM_SPECTATOR:
				pszFormat = "L4D_Chat_Spec";
				break;
			default:
				break;
			}
		}
		// everyone
		else
		{
			switch( pPlayer->GetTeamNumber() )
			{
			case TEAM_ZOMBIE:
			case TEAM_SURVIVOR:
				pszFormat = "L4D_Chat_All";
				break;
			case TEAM_SPECTATOR:
			default:
				pszFormat = "L4D_Chat_AllSpec";
				break;
			}
		}

		return pszFormat;
	}


	//--------------------------------------------------------------------------------------------------------
	const char *CTerrorGameRules::GetChatPrefix( bool bTeamOnly, CBasePlayer *pPlayer )
	{
		char *pszPrefix = NULL;

		if ( !pPlayer )  // dedicated server output
		{
			pszPrefix = "";
		}
		else
		{
			// team only
			if ( bTeamOnly == TRUE )
			{
				if ( pPlayer->GetTeamNumber() == TEAM_ZOMBIE )
				{
					if ( pPlayer->m_lifeState == LIFE_ALIVE && !pPlayer->IsGhost() )
					{
						pszPrefix = "(Infected)";
					}
					else 
					{
						pszPrefix = "*DEAD*(Infected)";
					}
				}
				else if ( IsASurvivorTeam( pPlayer->GetTeamNumber() ) )
				{
					if ( pPlayer->m_lifeState == LIFE_ALIVE )
					{
						pszPrefix = "(Survivor)";
					}
					else
					{
						pszPrefix = "*DEAD*(Survivor)";
					}
				}
				else if ( pPlayer->GetTeamNumber() == TEAM_SPECTATOR )
				{
					pszPrefix = "(Spectator)";
				}
			}
			// everyone
			else
			{
				if ( pPlayer->m_lifeState == LIFE_ALIVE && !pPlayer->IsGhost() )
				{
					pszPrefix = "";
				}
				else
				{
					if ( pPlayer->GetTeamNumber() == TEAM_ZOMBIE || IsASurvivorTeam( pPlayer->GetTeamNumber() ) )
					{
						pszPrefix = "*DEAD*";
					}
					else
					{
						pszPrefix = "*SPEC*";
					}
				}
			}
		}

		return pszPrefix;
	}

	void CTerrorGameRules::RunVersusTieBreaker( void )
	{
		Assert( GetVersusSurvivalMultiplier( TEAM_SURVIVOR ) == 4 );
		Assert( GetVersusSurvivalMultiplier( TEAM_ZOMBIE ) == 4 );

		if ( m_iChapterDamage[0] > m_iChapterDamage[1] )
		{
			int iScore = m_iSurvivorScore[0];
			m_iSurvivorScore.Set( 0, iScore + vs_tiebreak_bonus.GetInt() );
		}
		else if ( m_iChapterDamage[1] > m_iChapterDamage[0] )
		{
			int iScore = m_iSurvivorScore[1];
			m_iSurvivorScore.Set( 1, iScore + vs_tiebreak_bonus.GetInt() );
		}
	}

	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::RecomputeTeamScores( bool bRoundIsOver )
	{
		if ( !TheDirector->GetVersusMode()->IsVersusActive() )
		{
			// Don't recalculate after the round ends
			return;
		}

		int iTotalCompletion = RecomputeVersusCompletion( bRoundIsOver );

		// Don't ever allow them to lose distance achieved, which shouldn't really be possible.
		if ( iTotalCompletion > m_iVersusDistance )
		{
			m_iVersusDistance = iTotalCompletion;
		}

		int iSurvivalBonus = GetVersusSurvivalMultiplier() * vs_survival_bonus.GetInt();
		int iDefibPenalty = GetVersusDefibsUsed() * vs_defib_penalty.GetInt();

		int iTotalScore = MAX( 0, m_iVersusDistance + iSurvivalBonus - iDefibPenalty );
		
		// Teams are survivors = 0, infected = 1, before any flipping
		// After the mid round flip, we should be dealing with 1
		int iTeam = GetVersusTeamFor( TEAM_SURVIVOR ) - 1;

		Assert( iTeam == 0 || iTeam == 1 );

		m_iSurvivorScore.Set( iTeam, iTotalScore );

		// Reset the other team's score ( used to be stomped by incap bonus )
		int iOtherTeam = ( iTeam == 0 ) ? 1 : 0;
		m_iSurvivorScore.Set( iOtherTeam, 0 );
	}

	int CTerrorGameRules::RecomputeVersusCompletion( bool bRoundIsOver )
	{
		// maintain an array of the max completion values per survivor character
		// once they die, their max will remain in the array
		
		int iSumOfCompletions = 0;

		for ( int i = 0; i < 4; i++ )
		{
			SurvivorCharacterType character = (SurvivorCharacterType)i;

			CTerrorPlayer *pPlayer = CTerrorPlayer::GetPlayerByCharacter( character );
			if ( pPlayer && pPlayer->IsAlive() )
			{
				int iVersusCompletion = GetVersusCompletion( pPlayer );
				if ( iVersusCompletion > GetVersusCompletionPerCharacter( character ) )
				{
					SetVersusCompletionPerCharacter( character, TEAM_SURVIVOR, iVersusCompletion );
				}

				// clear their death incase they were revived
				if ( GetVersusDeathDistancePerCharacter( character ) != -1 )
				{
					SetVersusDeathDistancePerCharacter( character, TEAM_SURVIVOR, -1 );
				}
			}
			else
			{
				// mark their current distance as their 'death' distance
				SetVersusDeathDistancePerCharacter( character, TEAM_SURVIVOR, GetVersusCompletionPerCharacter( character ) );
			}

			if ( bRoundIsOver )
			{
				// in finales, you must actually be on the exit vehicle, which will leave without incapped players
				if ( TheDirector->IsFinale() )
				{
					if ( !m_bEscapedOnRescueVehicle[i] )
					{
						// You're dead!
						SetVersusDeathDistancePerCharacter( character, TEAM_SURVIVOR, GetVersusCompletionPerCharacter( character ) );
					}
				}
				else
				{
					// Non-finale
					// After the round ends, if the survivors lost, count everyone as dead
					if ( GetVersusSurvivalMultiplier() == 0 )
					{
						// player will be dead soon
						SetVersusDeathDistancePerCharacter( character, TEAM_SURVIVOR, GetVersusCompletionPerCharacter( character ) );
					}
				}
			}

			iSumOfCompletions += GetVersusCompletionPerCharacter( character );

			// if survivor is dead, they either already registered a score with this character when they were alive, or never got past 0
			// so we don't need to update their score.
		}

		Assert( iSumOfCompletions >= 0 && iSumOfCompletions <= m_iVersusMaxCompletionScore );

		return iSumOfCompletions;
	}

	int CTerrorGameRules::GetVersusCompletion( CTerrorPlayer *pPlayer )
	{
		if ( !pPlayer || pPlayer->GetTeamNumber() != TEAM_SURVIVOR )
			return 0;

		const int iMaxCompletionPerSurvivor = MAX( m_iVersusMaxCompletionScore >> 2, 0 );

		if ( TheDirector->IsFinaleWon() )
		{
			return iMaxCompletionPerSurvivor;
		}

		// Slam to 0% or 100% if we are at the start or end of a level
		TerrorNavArea *area = (TerrorNavArea *)pPlayer->GetLastKnownArea();
		if ( area )
		{
			if ( TheDirector->IsFinale() && TheDirector->IsFinaleVehicleReady() && area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
			{
				return iMaxCompletionPerSurvivor;
			}

			if ( TheTerrorNavMesh()->IsInInitialCheckpoint_NoLandmark( area ) )
			{
				return 0;
			}

			if ( TheTerrorNavMesh()->IsInExitCheckpoint_NoLandmark( area ) )
			{
				return iMaxCompletionPerSurvivor;
			}
		}

		float flMaxFlowDist = TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance();

		if ( flMaxFlowDist <= 0.0f )
			return 0;

		float flFlowDistance = MAX( 0, pPlayer->GetFlowDistance() );
		float flFlowPercent = clamp( flFlowDistance / TheTerrorNavMesh()->GetMaxNonCheckpointFlowDistance(), 0.0f, 1.0f );

		int iFinaleCompletionScore = 0;

		FinaleType_t finaleType = TheDirector->GetVersusMode()->GetFinaleType();

		if ( TheDirector->GetVersusMode()->InFinaleMap() && ( finaleType == FT_SCAVENGE || finaleType == FT_CUSTOM ) )
		{
			float flFinaleTravelComponent = TheDirector->GetVersusMode()->GetFinaleTravelCompletionValue();

			// some portion of the score is travel
			if ( TheDirector->GetScriptedEventManager()->IsFinale() )	// finale has started
			{
				// The finale has started, award all of the travel component
				int iTravelScore = ceil( flFinaleTravelComponent * iMaxCompletionPerSurvivor );

				// award the rest as finale progression
				float flFinaleCompletionComponent = ( 1.0 - flFinaleTravelComponent );

				switch( finaleType )
				{
				case FT_SCAVENGE:
					{
						// cans!
						int nScavengeItemsCollected = GetScavengeTeamScore( TEAM_SURVIVOR );

						int nScavengeItemsGoal = GetScavengeItemsGoal();

						if ( nScavengeItemsGoal > 0 )
						{
							float flCanPercent = (float)nScavengeItemsCollected / (float)nScavengeItemsGoal;
							iFinaleCompletionScore = ceil( flCanPercent * flFinaleCompletionComponent * iMaxCompletionPerSurvivor );
						}
					}
					break;

				case FT_CUSTOM:
					{
						// waves!
						int iNumStages = TheDirector->GetScriptedEventManager()->GetNumCustomFinaleStages() + 2;	// 2 more than scripted, 1 for escape stage, and 1 to award when they reach the escape vehicle
						int iCurrentStage = TheDirector->GetScriptedEventManager()->GetCurrentCustomFinaleStage();

						if ( iNumStages > 0 && iCurrentStage > 0 )	// starts with a FINALE_CUSTOM_DELAY
						{
							float flTimeInCurrentStage = TheDirector->GetScriptedEventManager()->GetTimeSpentInCurrentStage();

							float flProgressPerStage = 1.0f / (float)iNumStages;

							float flCompletedStagePercent =  ( iCurrentStage - 1 ) * flProgressPerStage;	// stages are 0-based, so at stage 1, we've passed the initial wait

							// 10% of the stage's value every 5 seconds, up to a max of 100% of the stage's value
							float flPartialStageProgress = clamp( (int)( flTimeInCurrentStage / 5 ) * ( flProgressPerStage * 0.1 ), 0.0f, flProgressPerStage );

							iFinaleCompletionScore = ceil( ( flCompletedStagePercent + flPartialStageProgress ) * flFinaleCompletionComponent * iMaxCompletionPerSurvivor );
						}
					}
					break;

				default:
					break;
				}

				return clamp( iTravelScore + iFinaleCompletionScore, 0, iMaxCompletionPerSurvivor );
			}
			else
			{
				// similar to regular flow calc, but the max attainable score is ( flFinaleTravelComponent * iMaxCompletionPerSurvivor )		
				return clamp( ((int)ceil( flFlowPercent * iMaxCompletionPerSurvivor * flFinaleTravelComponent )), 0, iMaxCompletionPerSurvivor );
			}
		}

		// non-finale, it is our flow distance only

		return clamp( ((int)ceil( flFlowPercent * iMaxCompletionPerSurvivor )), 0, iMaxCompletionPerSurvivor );
	}


	//---------------------------------------------------------------------------------------------------------------------------
	// Count the number of players contributing to the survival multiplier
	class SurvivorMultiplierCounter
	{
	public:
		SurvivorMultiplierCounter( void )
		{
			m_count = 0;
		}

		bool operator() ( CBasePlayer *player )
		{
			CTerrorPlayer *terrorPlayer = ToTerrorPlayer( player );
			if (terrorPlayer && terrorPlayer->IsAlive() && terrorPlayer->GetTeamNumber() == TEAM_SURVIVOR)
			{
				// Incapacitated survivors need to be in the safe room
				if ( terrorPlayer->IsIncapacitated() )
				{
					TerrorNavArea *area = (TerrorNavArea *)terrorPlayer->GetLastKnownArea();
					if ( !area )
						return true;
					if ( !area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
						return true;

					const Checkpoint *checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
					if ( checkpoint )
					{
						if ( checkpoint->ContainsArea( area ) )
							return true;
					}
				}

				++m_count;
			}
			return true;
		}

		int GetCount( void ) const
		{
			return m_count;
		}

	private:
		unsigned int m_skip;
		int m_count;
	};

	void CTerrorGameRules::CalculateSurvivalMultiplier( bool bSurvivorsWon )
	{
		if ( bSurvivorsWon )
		{
			if ( TheDirector->IsFinale() )
			{
				// count the number that left in the rescue vehicle
				int iCount = 0;
				for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; i++ )
				{
					if ( m_bEscapedOnRescueVehicle[i] )
					{
						iCount++;
					}					
				}

				SetVersusSurvivalMultiplier( TEAM_SURVIVOR, iCount );
			}
			else
			{
				SurvivorMultiplierCounter alive;
				ForEachTerrorPlayer( alive );
				SetVersusSurvivalMultiplier( TEAM_SURVIVOR, alive.GetCount() );
			}
		}
		else
		{
			SetVersusSurvivalMultiplier( TEAM_SURVIVOR, 0 );
		}
	}

	void CTerrorGameRules::OnFinaleEscape( const CUtlVector< CTerrorPlayer * > &survivors )
	{
		// This is the list of survivors that made it
		// Mark all as dead, and we'll revive them if they are in the list

		for ( int i = 0; i < 4; i++ )
		{
			m_bEscapedOnRescueVehicle[i] = false;
		}

		for ( int i = 0; i < survivors.Count(); ++i )
		{
			CTerrorPlayer *pPlayer = survivors[i];

			/*
			// FIX in TU! Find a reliable way to test for an incap inside the rescue vehicle
			// not checking results in incapped survivors in the vehicle being counted as dead

			// If they're incapped, they must be in the rescue vehicle for it to count
			if ( pPlayer->IsIncapacitated() || pPlayer->IsDominatedBySpecialInfected() )
			{
			TerrorNavArea *area = (TerrorNavArea *)pPlayer->GetLastKnownArea();
			if ( area && !area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_VEHICLE ) )
			{
			continue;
			}
			}*/

			if ( pPlayer && pPlayer->IsAlive() && !pPlayer->IsIncapacitated() )
			{
				SurvivorCharacterType character = pPlayer->GetCharacter();
				if ( character >= 0 && character < NUM_SURVIVOR_CHARACTERS )
				{
					m_bEscapedOnRescueVehicle[character] = true;
				}
			}
		}
		
	}

	//--------------------------------------------------------------------------------------------------------
	void CTerrorGameRules::TrackPlayerZombieDamage( CTerrorPlayer *zombie, int amount, bool isAssist )
	{
		if ( !zombie || zombie->GetClass() < ZOMBIE_NORMAL || zombie->GetClass() >= NUM_ZOMBIE_CLASSES )
			return;

		if ( isAssist )
		{
			m_iPlayerZombieAssistDamage[ zombie->GetClass() ] += amount;
		}
		else
		{
			m_iPlayerZombieDirectDamage[ zombie->GetClass() ] += amount;
		}

		RecordInfectedDamageForVersus( amount );

		//DevMsg( "zombie damage: %d, zombie type: %d, assist? %s\n", amount, zombie->GetClass(), isAssist ? "yes" : "no" );
	}

	int CTerrorGameRules::GetPlayerZombieDamage( ZombieClassType ZombieClass, bool bAssist )
	{
		if ( ZombieClass < ZOMBIE_NORMAL || ZombieClass >= NUM_ZOMBIE_CLASSES )
			return 0;

		return bAssist ? m_iPlayerZombieAssistDamage[ ZombieClass ] : m_iPlayerZombieDirectDamage[ ZombieClass ];
	}

	void CTerrorGameRules::ClearPlayerZombieDamage()
	{
		for ( int i=0; i<NUM_ZOMBIE_CLASSES; i++ )
		{
			m_iPlayerZombieDirectDamage[ i ] = 0;
			m_iPlayerZombieAssistDamage[ i ] = 0;
		}
	}

	//--------------------------------------------------------------------------------------------------------
	void pz_damages_f( const CCommand &args )
	{
		if ( !TerrorGameRules() )
			return;

		Msg(" Smoker direct damage = %d  assist damage = %d\n", TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_SMOKER, false ), TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_SMOKER, true ) );
		Msg(" Hunter direct damage = %d  assist damage = %d\n", TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_HUNTER, false ), TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_HUNTER, true ) );
		Msg(" Boomer direct damage = %d  assist damage = %d\n", TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_BOOMER, false ), TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_BOOMER, true ) );
		Msg(" Tank direct damage = %d  assist damage = %d\n", TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_TANK, false ), TerrorGameRules()->GetPlayerZombieDamage( ZOMBIE_TANK, true ) );
	}
	static ConCommand pz_damages( "pz_damages", pz_damages_f, "List player zombie damages", FCVAR_CHEAT );

#endif	// GAME_DLL

//--------------------------------------------------------------------------------------------------------
ConVar ammo_turret_survivor_damage( "ammo_turret_survivor_damage", "1", FCVAR_REPLICATED, "Turret damage per shot against survivors (turret fires at 10Hz)" );
ConVar ammo_turret_pz_damage( "ammo_turret_pz_damage", "8", FCVAR_REPLICATED, "Turret damage per shot against player zombies (turret fires at 10Hz)" );
ConVar ammo_turret_tank_damage( "ammo_turret_tank_damage", "40", FCVAR_REPLICATED, "Turret damage per shot against tanks (turret fires at 10Hz)" );
ConVar ammo_turret_witch_damage( "ammo_turret_witch_damage", "16", FCVAR_REPLICATED, "Turret damage per shot against witches (turret fires at 10Hz)" );
ConVar ammo_turret_infected_damage( "ammo_turret_infected_damage", "15", FCVAR_REPLICATED, "Turret damage per shot against the horde (turret fires at 10Hz)" );

//-----------------------------------------------------------------------------
// Purpose: Returns how much damage the given ammo type should do to the victim
//			when fired by the attacker.
// Input  : pAttacker - Dude what shot the gun.
//			pVictim - Dude what done got shot.
//			nAmmoType - What been shot out.
// Output : How much hurt to put on dude what done got shot (pVictim).
//-----------------------------------------------------------------------------
float CTerrorGameRules::GetAmmoDamage( CBaseEntity *pAttacker, CBaseEntity *pVictim, int nAmmoType )
{
	CAmmoDef *pAmmoDef = GetAmmoDef();
	if ( nAmmoType == pAmmoDef->Index( AMMO_TYPE_TURRET ) )
	{
		if ( IsASurvivorTeam( pVictim->GetTeamNumber() ) )
		{
			return ammo_turret_survivor_damage.GetFloat();
		}
		else if ( pVictim->IsPlayer() )
		{
			CTerrorPlayer *pVictimPlayer = ToTerrorPlayer( pVictim );
			if ( pVictimPlayer->IsA( ZOMBIE_TANK ) )
			{
				return ammo_turret_tank_damage.GetFloat();
			}
			return ammo_turret_pz_damage.GetFloat();
		}
		else
		{
#ifdef GAME_DLL
			Infected *infected = pVictim->MyInfectedPointer();
			if ( infected && infected->IsA( ZOMBIE_WITCH ) )
			{
				return ammo_turret_witch_damage.GetFloat();
			}
#endif
			return ammo_turret_infected_damage.GetFloat();
		}
	}

	return BaseClass::GetAmmoDamage( pAttacker, pVictim, nAmmoType );
}

#ifdef CLIENT_DLL
CON_COMMAND_F( cl_crash, "Causes a client crash for testing", FCVAR_CHEAT )
#else
CON_COMMAND_F( sv_crash, "Causes a server crash for testing", FCVAR_CHEAT )
#endif
{
	CTerrorPlayer *bad = NULL;
	bad->m_flStamina = 1.0f;
}


ConVar ZombieRoundStartAttackPrevention("z_round_start_attack_prevention", "1", FCVAR_REPLICATED, "How many seconds after round start until a player is allowed to use a weapon.");
bool CTerrorGameRules::PlayersAllowedToAttack( void ) const
{
	if ( IsFreezePeriod() )
		return false;

	// TERROR
	if ( (m_fLevelStartTime + ZombieRoundStartAttackPrevention.GetFloat()) > gpGlobals->curtime )
		return false;

	return true;
}

const CViewVectors* CTerrorGameRules::GetViewVectors( void ) const
{
	return &g_TerrorViewVectors;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsCoopMode()
{
	if ( !g_pMatchExtL4D )
		return false;

	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	return gameMode && Q_stricmp( gameMode->GetString( "base" ), "coop" ) == 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsRealismMode()
{
	if ( !g_pMatchExtL4D )
		return false;

#ifdef _DEMO
	return false;
#endif

	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	return gameMode && Q_stricmp( gameMode->GetString( "base" ), "realism" ) == 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsVersusMode()
{
	if ( !g_pMatchExtL4D )
		return false;

#ifdef _DEMO
	return false;
#endif

	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	return gameMode && Q_stricmp( gameMode->GetString( "base" ), "versus" ) == 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsSurvivalMode()
{
	if ( !g_pMatchExtL4D )
		return false;

#ifdef _DEMO
	return false;
#endif

	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	return gameMode && Q_stricmp( gameMode->GetString( "base" ), "survival" ) == 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsScavengeMode()
{
	if ( !g_pMatchExtL4D )
		return false;

#ifdef _DEMO
	return false;
#endif

	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	return gameMode && Q_stricmp( gameMode->GetString( "base" ), "scavenge" ) == 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsSoloMode( void )
{
	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	return gameMode && gameMode->GetInt( "maxplayers", 0 ) == 1;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::HasPlayerControlledZombies()
{
	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	return gameMode && gameMode->GetInt( "playercontrolledzombies", 0 ) > 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsTeamOnTeamMode()
{
	return Q_strncmp( mp_gamemode.GetString(), "team", 4 ) == 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsSingleChapterMode()
{
	if ( !g_pMatchExtL4D )
		return false;

	KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
	KeyValues *baseGameMode = g_pMatchExtL4D->GetGameModeInfo( gameMode->GetString( "base", mp_gamemode.GetString() ) );
	return gameMode && baseGameMode && gameMode->GetBool( "singlechapter", baseGameMode->GetBool( "singlechapter" ) );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::AllowSurvivorRescue()
{
	return IsCoopMode();
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsGenericCooperativeMode()
{
	return IsCoopMode() || IsRealismMode();
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::HasConfigurableDifficultySetting()
{
#ifdef GAME_DLL
	return Named::CTerrorGameRules_HasConfigurableDifficultySetting.Invoke( [&]() -> bool
	{
#endif
	if ( !g_pMatchExtL4D )
	{
		return IsCoopMode() || IsRealismMode();
	}
	else
	{
		KeyValues *gameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
		KeyValues *baseGameMode = g_pMatchExtL4D->GetGameModeInfo( gameMode->GetString( "base", mp_gamemode.GetString() ) );
		return gameMode && baseGameMode && gameMode->GetBool( "hasdifficulty", baseGameMode->GetBool( "hasdifficulty" ) );
	}
#ifdef GAME_DLL
	}, nullptr );
#endif
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsInIntro()
{
	return m_bInIntro;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetInIntro( bool bInIntro )
{
	m_bInIntro = bInIntro;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsWeaponPrecacheAllowed( const char *pWeaponName )
{
	// In m60's mode, block the grenade launcher to offset the memory cost
	// and precache the m60
	if ( FStrEq( mp_gamemode.GetString(), "mutation14" ) )
	{
		if ( FStrEq( pWeaponName, "weapon_grenade_launcher" ) )
			return false;
		if ( FStrEq( pWeaponName, "weapon_rifle_m60" ) )
			return true;
	}

	// Check if we should exclude any weapons for this campaign
	CUtlStringList vecExcludedWeapons;
	if ( KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo() )
	{
		if ( char const *pszExcludedWeapons = pMissionInfo->GetString( "excludeweapons", NULL ) )
		{
			V_SplitString( pszExcludedWeapons, ";", vecExcludedWeapons );

			FOR_EACH_VEC( vecExcludedWeapons, iter )
			{
				if ( FStrEq( vecExcludedWeapons[iter], pWeaponName ) )
					return false;
			}
		}
	}
	return true;
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetSurvivorSet( void )
{
#ifdef GAME_DLL
	return Named::CTerrorGameRules_GetSurvivorSet.Invoke( [&]() -> int
	{
#endif
	int iSurvivorSet = L4D2_SURVIVORS;
	KeyValues *pMissionInfo = GetMissionInfo();
	if ( pMissionInfo )
	{
		iSurvivorSet = pMissionInfo->GetInt( "survivor_set", iSurvivorSet );
	}
	return iSurvivorSet;
#ifdef GAME_DLL
	}, nullptr );
#endif
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::FastGetSurvivorSet( void )
{
#ifdef GAME_DLL
	return Named::CTerrorGameRules_FastGetSurvivorSet.Invoke( [&]() -> int
	{
#endif
	if ( s_iSurvivorSet == 0 )
	{
		s_iSurvivorSet = GetSurvivorSet();
	}
	return s_iSurvivorSet;
#ifdef GAME_DLL
	}, nullptr );
#endif
}

//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
// Match matchmaking's mission/mode lookup. Keep this entry callable even without a native game caller.
DLL_EXPORT int GetNumChaptersForMissionAndMode( CTerrorGameRules * )
{
	KeyValues *mission = CTerrorGameRules::GetMissionInfo();
	if ( !mission )
		return 1;
	const char *mode = mp_gamemode.GetString();
	if ( const char *stripped = StringAfterPrefix( mode, "team" ) )
		mode = stripped;
	KeyValues *info = g_pMatchExtL4D->GetGameModeInfo( mode );
	const char *base = info ? info->GetString( "base", mode ) : mode;
	return mission->GetInt( CFmtStr( "modes/%s/chapters", mode ),
		mission->GetInt( CFmtStr( "modes/%s/chapters", base ), 1 ) );
}
#endif

KeyValues * CTerrorGameRules::GetMissionInfo()
{
	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	if ( !pGameSettings )
		return NULL;

	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	KeyValues *pCurrentMission = NULL;
	KeyValues *pCurrentMap = g_pMatchExtL4D->GetMapInfo( pGameSettings, &pCurrentMission );

	pCurrentMap;
	return pCurrentMission;
}

//--------------------------------------------------------------------------------------------------------
KeyValues * CTerrorGameRules::GetMissionFirstMap( KeyValues **ppMissionInfo )
{
	if ( ppMissionInfo )
		*ppMissionInfo = NULL;

	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	if ( !pGameSettings )
		return NULL;

	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	KeyValues * pCurrentMap = g_pMatchExtL4D->GetMapInfo( pGameSettings, ppMissionInfo );

	pGameSettings->SetInt( "Game/chapter", 1 ); // look for the first chapter
	KeyValues * pFirstMap = g_pMatchExtL4D->GetMapInfo( pGameSettings );

	return pFirstMap ? pFirstMap : pCurrentMap;
}

//--------------------------------------------------------------------------------------------------------
KeyValues * CTerrorGameRules::GetMissionCurrentMap( KeyValues **ppMissionInfo )
{
	if ( ppMissionInfo )
		*ppMissionInfo = NULL;

	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	if ( !pGameSettings )
		return NULL;

	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	return g_pMatchExtL4D->GetMapInfo( pGameSettings, ppMissionInfo );
}

//--------------------------------------------------------------------------------------------------------
KeyValues * CTerrorGameRules::GetMissionNextMap( KeyValues **ppMissionInfo )
{
	if ( ppMissionInfo )
		*ppMissionInfo = NULL;

	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	if ( !pGameSettings )
		return NULL;

	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	KeyValues * pCurrentMap = g_pMatchExtL4D->GetMapInfo( pGameSettings, ppMissionInfo );
	pCurrentMap;

	pGameSettings->SetInt( "Game/chapter", 1 + pGameSettings->GetInt( "Game/chapter" ) ); // look for the next chapter
	return g_pMatchExtL4D->GetMapInfo( pGameSettings );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsMissionFinalMap()
{
	KeyValues *pGameSettings = g_pMatchFramework->GetMatchNetworkMsgController()->GetActiveServerGameDetails( NULL );
	if ( !pGameSettings )
		return true;

	KeyValues::AutoDelete autodelete_pGameSettings( pGameSettings );

	pGameSettings->SetInt( "Game/chapter",
		1 + pGameSettings->GetInt( "Game/chapter" ) );	// look for the next chapter

	return ( g_pMatchExtL4D->GetMapInfo( pGameSettings ) == NULL );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsOriginalCampaign()
{
	if ( KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo() )
	{
		const char *szName = pMissionInfo->GetString( "name" );
		if ( char const *szCampaignIdx = StringAfterPrefix( szName, "L4D2C" ) )
		{
			const int idx = atoi( szCampaignIdx );
			if ( idx >= 1 && idx <= 5 )
			{
				return true;
			}
		}
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsL4D1Campaign( int *pNum )
{
	if ( KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo() )
	{
		const char *szName = pMissionInfo->GetString( "name" );
		if ( char const *szCampaignIdx = StringAfterPrefix( szName, "L4D2C" ) )
		{
			const int idx = atoi( szCampaignIdx );
			if ( idx >= 8 && idx <= 12 )
			{
				if ( pNum )
					*pNum = idx;
				return true;
			}
		}
	}

	return false;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsRiverCampaign()
{
	if ( KeyValues *pMissionInfo = CTerrorGameRules::GetMissionInfo() )
	{
		if ( 0 == V_strcmp( "L4D2C7", pMissionInfo->GetString( "Name", "" ) ) )
		{
			return true;
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsCurrentRoundActive( void ) const
{
	// If we have a start time but no end time, the round is active
	return ( m_flRoundStartTime != 0.f && m_flRoundEndTime == 0.f );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetRoundStartTime( float flTime ) 
{ 
	m_flRoundStartTime = flTime;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetRoundEndTime( float flTime ) 
{ 
	m_flRoundEndTime = flTime;

	int idx = GetVersusTeamFor( TEAM_SURVIVOR ) - 1;
	m_flRoundDuration.Set( idx, (m_flRoundEndTime - m_flRoundStartTime) );

	// Update the high scores
	float flDuration = GetRoundDuration( TEAM_SURVIVOR );
	m_flTeamBestRoundTime = MAX( m_flTeamBestRoundTime, flDuration );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetScavengeItemsRemaining( int nCount )
{
	m_nScavengeItemsRemaining = nCount;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetScavengeItemsGoal( int nCount )
{
	m_nScavengeItemsGoal = nCount;
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::GetRoundStartTime( void ) const
{ 
	return m_flRoundStartTime;
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::GetRoundEndTime( void ) const
{ 
	return m_flRoundEndTime;
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::GetRoundDuration( int iTeam ) const
{ 
	Assert( iTeam != TEAM_L4D1_SURVIVOR );

	if ( iTeam == TEAM_SURVIVOR )
	{
		// Handle rounds in progress when requesting the survivor's round duration
		if ( IsCurrentRoundActive() )
		{
			return CalculateRoundDuration();
		}
	}

	// Round is not in progress, use the saved values
	int idx = GetVersusTeamFor( iTeam ) - 1;
	return m_flRoundDuration[idx];
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::CalculateRoundDuration( void ) const
{ 
	// Handle rounds in progress when requesting the survivor's round duration
	if ( IsCurrentRoundActive() )
	{
		// Deal with sync errors causing negative durations
		return MAX( gpGlobals->curtime - m_flRoundStartTime, 0 ); 
	}

	return MAX( m_flRoundEndTime - m_flRoundStartTime, 0 );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::OverrideRoundDuration( int iTeam, float flTime )
{
	// slam the round duration for this team
	int idx = GetVersusTeamFor( iTeam ) - 1;
	m_flRoundDuration.Set( idx, flTime );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::ClearRoundDurations( void )
{ 
	m_flRoundDuration.Set( 0, 0.f );
	m_flRoundDuration.Set( 1, 0.f );
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::GetAccumulatedTime( void ) const
{ 
	return m_flAccumulatedTime;
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::GetRemainingAccumulatedTime( void ) const
{ 
	float flRemainingTime = m_flAccumulatedTime - CalculateRoundDuration();
	return MAX( flRemainingTime, 0.f );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::ClearAccumulatedTime( void )
{ 
	m_flAccumulatedTime = 0.f;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::AccumulateTime( float flTime )
{ 
	m_flAccumulatedTime += flTime;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::IncrementRoundNumber( void )
{
	++m_nRoundNumber;
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetRoundNumber( void ) const
{
	return m_nRoundNumber;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::ResetRoundNumber( void )
{
	m_nRoundNumber = 0;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetRoundLimit( int nLimit )
{
	m_nRoundLimit = nLimit;
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetRoundLimit( void ) const
{
	return m_nRoundLimit;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetWinningTeamNumber( int iTeam, int iRound )
{
	if ( iRound <= 0 )
	{
		iRound = MAX( GetRoundNumber(), 1 );
	}

	m_iWinningTeamNumber.Set( iRound - 1, iTeam );
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetWinningTeamNumber( int iRound ) const
{
	if ( iRound <= 0 )
	{
		iRound = MAX( GetRoundNumber(), 1 );
	}

	return m_iWinningTeamNumber[iRound - 1];
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::GetTeamBestRoundTime( void ) const 
{ 
	return m_flTeamBestRoundTime; 
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetScavengeItemsRemaining( void ) const 
{ 
	return m_nScavengeItemsRemaining; 
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetScavengeItemsGoal( void ) const 
{ 
	return m_nScavengeItemsGoal; 
}

void CTerrorGameRules::SetHoldoutCooldownEndTime( float flTime )
{
	m_flHoldoutCooldownEndTime = flTime;
}

float CTerrorGameRules::GetHoldoutCooldownEndTime( void ) const
{
	return m_flHoldoutCooldownEndTime;
}

/////////////////
// HUD Timer support
float CTerrorGameRules::GetScriptedHUDTimer( int iTimerId )
{
	if (m_iScriptedHUDTimerMode[iTimerId] == SCRIPTED_TIMER_DISABLE )  // need to put these somewhere!
		return 0;
	else if (m_iScriptedHUDTimerMode[iTimerId] == SCRIPTED_TIMER_STOP )  // need to put these somewhere!
		return m_fScriptedHUDTimerAdd[iTimerId];

	float delta = gpGlobals->curtime - m_fScriptedHUDTimerBase[iTimerId];
	if (delta < 0 )
		delta = 0;   // this can happen due to time delta between client and server

	if (m_iScriptedHUDTimerMode[iTimerId] == SCRIPTED_TIMER_COUNTUP )   // count up
		return m_fScriptedHUDTimerAdd[iTimerId] + delta;
	else
		return m_fScriptedHUDTimerAdd[iTimerId] - delta;
	return 0;
}

void CTerrorGameRules::SetScriptedHUDTimerMode( int iTimerId, int iTimerMode )
{
	switch (iTimerMode)
	{
	case SCRIPTED_TIMER_DISABLE: 
		break;
	case SCRIPTED_TIMER_COUNTUP: 
	case SCRIPTED_TIMER_COUNTDOWN: 
		SetScriptedHUDTimerBase( iTimerId, gpGlobals->curtime ); 
		break;
	case SCRIPTED_TIMER_STOP:  
		float cur_val = GetScriptedHUDTimer( iTimerId );
		if (cur_val < 0)
			cur_val = 0;
		SetScriptedHUDTimerAdd( iTimerId, cur_val);   // which maybe works?
		break;
	}
	m_iScriptedHUDTimerMode.Set( iTimerId, iTimerMode ); 
}

void CTerrorGameRules::SetScriptedHUDTimerReset( int iTimerId )
{
	SetScriptedHUDTimerMode( iTimerId, SCRIPTED_TIMER_DISABLE ); 
	SetScriptedHUDTimerBase( iTimerId, 0 );
	SetScriptedHUDTimerAdd( iTimerId, 0 );
}

//--------------------------------------------------------------------------------------------------------
float CTerrorGameRules::GetSurvivalMedalTime( SurvivalMedal_t nMedal ) const
{
	float flMedalTime = 0.0f;

	switch( nMedal )
	{
	case SURVIVAL_MEDAL_BRONZE:
		flMedalTime = SURVIVAL_MEDAL_TIME_BRONZE;
		break;

	case SURVIVAL_MEDAL_SILVER:
		flMedalTime = SURVIVAL_MEDAL_TIME_SILVER;
		break;

	case SURVIVAL_MEDAL_GOLD:
		flMedalTime = SURVIVAL_MEDAL_TIME_GOLD;
		break;

	default:
		break;
	}

	return flMedalTime;
}

//--------------------------------------------------------------------------------------------------------
SurvivalMedal_t CTerrorGameRules::GetSurvivalMedalForTime( float flMedalTime ) const
{
	SurvivalMedal_t nBestMedal = SURVIVAL_MEDAL_NONE;

	if ( flMedalTime >= SURVIVAL_MEDAL_TIME_GOLD )
	{
		nBestMedal = SURVIVAL_MEDAL_GOLD;
	}
	else if ( flMedalTime >= SURVIVAL_MEDAL_TIME_SILVER )
	{
		nBestMedal = SURVIVAL_MEDAL_SILVER;
	}
	else if ( flMedalTime >= SURVIVAL_MEDAL_TIME_BRONZE )
	{
		nBestMedal = SURVIVAL_MEDAL_BRONZE;
	}

	return nBestMedal;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::ClearTeamScores( bool bFullCampaign )
{
#ifdef GAME_DLL
	return Named::CTerrorGameRules_ClearTeamScores.Invoke( [&]() -> void
	{
#endif
	for ( int i = 0; i < 2; i++ )
	{
		m_iSurvivorScore.Set( i, 0 );
		m_flTeamRoundTime.Set( i, 0.f );
		m_iChapterScore.Set( i, 0 );
		m_iChapterDamage.Set( i, 0 );
		m_iVersusSurvivalMultiplier.Set( i, 0 );
		m_iVersusDefibsUsed.Set( i, 0 );
	}
	if ( bFullCampaign )
	{
		for ( int i = 0; i < 2; i++ )
		{
			m_iCampaignScore.Set( i, 0 );
		}
	}

	m_iVersusDistance = 0;
	m_iVersusNumIncaps = 0;

	for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS * 2; i++ )
	{
		m_iVersusDistancePerSurvivor.Set( i, 0 );
		m_iVersusSurvivorDeathDistance.Set( i, -1 );
	}

	for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; i++ )
	{
		m_bEscapedOnRescueVehicle[i] = false;
	}
#ifdef GAME_DLL
	}, this, bFullCampaign );
#endif
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::ClearScavengeScores( bool bFullMatch )
{
	for ( int i = 0; i < 2 * MAX_SCAVENGE_ROUNDS; i++ )
	{
		m_iScavengeTeamScore.Set( i, 0 );
	}

	for ( int i = 0; i < MAX_SCAVENGE_ROUNDS; i++ )
	{
		m_iWinningTeamNumber.Set( i, 0 );
	}

	for ( int i = 0; i < 2; i++ )
	{
		m_flTeamRoundTime.Set( i, 0.f );
	}
	if ( bFullMatch )
	{
		for ( int i = 0; i < 2; i++ )
		{
			m_iScavengeMatchScore.Set( i, 0 );
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::IncrementTeamScore( int iTeam )
{
	if ( iTeam <= 0 )
		return;

	int idxTeam = iTeam - 1;
	int nSurvivorScore = m_iSurvivorScore[idxTeam];
	m_iSurvivorScore.Set( idxTeam, nSurvivorScore + 1 ); 
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetTeamScore( int iTeam, bool bFullCampaign ) 
{ 
	if ( iTeam <= 0 )
		return 0;

	if ( bFullCampaign )
		return m_iCampaignScore[iTeam-1]; 

	return m_iSurvivorScore[iTeam-1]; 
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::UpdateChapterScores( void )
{
	// At the end of the round when we add chapter scores to the campaign scores we cache off the chapter scores
	// as they were at the start of the second half of the round, to be shown in the end round panel at the end
	// of the second half.
	m_iChapterScore.Set( 0, m_iChapterScore[0] + m_iSurvivorScore[0] );
	m_iChapterScore.Set( 1, m_iChapterScore[1] + m_iSurvivorScore[1] );

}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetChapterScore( int iTeam )
{
	return m_iChapterScore[iTeam-1];
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::IncrementCampaignScore( int iTeam )
{
	if ( iTeam <= 0 )
		return;

	int idxTeam = iTeam - 1;
	int nCampaignScore = m_iCampaignScore[idxTeam];
	m_iCampaignScore.Set( idxTeam, nCampaignScore + 1 ); 
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::RecordInfectedDamageForVersus( int iDamage )
{
	int idxTeam = GetVersusTeamFor( TEAM_ZOMBIE ) - 1;

	int iChapterDamage = m_iChapterDamage[idxTeam];
	m_iChapterDamage.Set( idxTeam, iChapterDamage + iDamage );

	// DevMsg( "Versus Damage for team %d: +%d, total: %d\n", idxTeam, iDamage, iChapterDamage + iDamage );
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::IncrementScavengeTeamScore( int iTeam )
{
	if ( iTeam < TEAM_SURVIVOR )
		return;

	// Access as a 2-dimensional array
	int iRound = MAX( GetRoundNumber(), 1 );
	int idx = (iRound - 1) * 2 + (GetVersusTeamFor( iTeam ) - 1);

	int nTeamScore = m_iScavengeTeamScore[idx];
	m_iScavengeTeamScore.Set( idx, nTeamScore + 1 ); 
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::IncrementScavengeMatchScore( int iTeam )
{
	if ( iTeam <= 0 )
		return;

	int idxTeam = iTeam - 1;
	int nMatchScore = m_iScavengeMatchScore[idxTeam];
	m_iScavengeMatchScore.Set( idxTeam, nMatchScore + 1 ); 
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetScavengeScoreInternal( int iTeam, int iRound ) 
{ 
	if ( iRound <= 0 )
	{
		iRound = MAX( GetRoundNumber(), 1 );
	}

	// Access as a 2-dimensional array
	int idx = (iRound - 1) * 2 + (iTeam - 1);
	return m_iScavengeTeamScore[idx]; 
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetScavengeTeamScore( int iTeam, int iRound ) 
{ 
	if ( iTeam < TEAM_SURVIVOR )
		return 0;

	return GetScavengeScoreInternal( GetVersusTeamFor( iTeam ), iRound );
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetScavengeRoundHalfScore( bool bFirstHalf, int iRound ) 
{ 
	int iHalf = bFirstHalf ? 1 : 2;
	return GetScavengeScoreInternal( iHalf, iRound );
}

//--------------------------------------------------------------------------------------------------------
int	CTerrorGameRules::GetScavengeMatchScore( int iTeam ) 
{ 
	if ( iTeam < TEAM_SURVIVOR )
		return 0;

	return m_iScavengeMatchScore[GetVersusTeamFor( iTeam )-1]; 
}

//--------------------------------------------------------------------------------------------------------
float	CTerrorGameRules::GetTeamRoundTime( int iTeam ) 
{ 
	if ( iTeam <= 0 )
		return 0;

	return m_flTeamRoundTime[iTeam-1]; 
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetTeamRoundTime( int iTeam, float flTime )
{
	if ( iTeam <= 0 )
		return;

	m_flTeamRoundTime.Set( iTeam - 1, flTime );
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetVersusTeamFor( int iTeamNumber ) const
{
	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
		return 1; // Team survivor

	Assert( iTeamNumber == TEAM_SURVIVOR || iTeamNumber == TEAM_ZOMBIE );

	int iTeam = 0;

// Server uses the current director state, client uses the networked value
#ifdef GAME_DLL
	bool bAreTeamsFlipped = TheDirector->AreTeamsFlipped();
#else
	bool bAreTeamsFlipped = m_bAreTeamsFlipped;
#endif

	switch( iTeamNumber )
	{
	case TEAM_SURVIVOR:
		iTeam = ( bAreTeamsFlipped ) ? 2 : 1;
		break;
	case TEAM_ZOMBIE:
		iTeam = ( bAreTeamsFlipped ) ? 1 : 2;
		break;
	default:
		break;
	}

	return iTeam;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::SetCampaignScores( int iTeamA, int iTeamB )
{
#ifdef GAME_DLL
	return Named::CTerrorGameRules_SetCampaignScores.Invoke( [&]() -> void
	{
#endif
	m_iCampaignScore.Set( 0, iTeamA );
	m_iCampaignScore.Set( 1, iTeamB );
#ifdef GAME_DLL
	}, this, iTeamA, iTeamB );
#endif
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetVersusMaxCompletionScore( void )
{
	return m_iVersusMaxCompletionScore;
}

//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::InitVersusCompletionScore()
{
	if ( IsVersusMode() )
	{
		// Get the per-map score multiplier from the convar
		if ( KeyValues *pChapterInfo = GetMissionCurrentMap() )
		{
			m_iVersusMaxCompletionScore = pChapterInfo->GetInt( "VersusCompletionScore", 400 );

			// completion score should be a multiple of 4
			if ( m_iVersusMaxCompletionScore % 4 != 0 )
			{
				m_iVersusMaxCompletionScore = m_iVersusMaxCompletionScore >> 2;
				m_iVersusMaxCompletionScore = m_iVersusMaxCompletionScore << 2;
			}			
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CTerrorGameRules::Damage_GetTimeBased( void )
{
	int iDamage = CMultiplayRules::Damage_GetTimeBased();
	iDamage &= ~(DMG_MELEE);	// DMG_SLOWBURN
	return iDamage;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CTerrorGameRules::Damage_GetShowOnHud( void )
{
	int iDamage = CMultiplayRules::Damage_GetShowOnHud();
	iDamage &= ~(DMG_MELEE);	// DMG_SLOWBURN
	return iDamage;
}

int CTerrorGameRules::Damage_GetNoPhysicsForce( void )
{
	int iDamage = CMultiplayRules::Damage_GetNoPhysicsForce();
	// these are all overridden from base damage types
	iDamage &= ~(DMG_FORCE_INCAPACITATE|DMG_MELEE|DMG_EXPLODE_ON_IMPACT|DMG_FULLGIB|DMG_STUMBLE|DMG_CHAINSAW|DMG_DO_NOT_INTERRUPT);
	return iDamage;
}

void CTerrorGameRules::OnMatchEvent( KeyValues *pEvent )
{
#ifdef CLIENT_DLL
	char const *szEvent = pEvent->GetName();

	if ( !Q_stricmp( szEvent, "OnProfileLeaderboardData" ) )
	{
		if ( CTerrorGameRules::HasPlayerControlledZombies() )
			return;

#ifdef _X360
		int iController = pEvent->GetInt( "iController" );
		int iPlayerSlot = XBX_GetSlotByUserId( iController );
#else
		int iPlayerSlot = 0;
#endif

		if ( IsSurvivalMode() )
		{
			// Use leaderboard for game mode and map name
			char chLeaderboardName[128] = {0};
			if ( !GetSurvivalLeaderboardName( chLeaderboardName, ARRAYSIZE( chLeaderboardName ) ) )
				return;

			if ( KeyValues *pLeaderboardData = pEvent->FindKey( chLeaderboardName ) )
				OnSurvivalStatsDownloaded( iPlayerSlot, pLeaderboardData->GetUint64( "besttime" ) );
		}
	}
#endif
}

//--------------------------------------------------------------------------------------------------------
#ifdef GAME_DLL
void CTerrorGameRules::SetChallengeModeActive( bool bActive )
{
	m_bChallengeModeActive = bActive;
}
#endif


#ifdef GAME_DLL
void CTerrorGameRules::ResetScriptedHUD( void )
{
	// somehow sometime TerrorGameRules clears its state, but other times doesnt, so this is hear to force it
	// could do set calls everywhere, but just hand setting 0 for now at least
	m_flHoldoutCooldownEndTime = 0.0f;

	for (int i = 0; i < NUM_HUD_SLOTS; i++ )
	{
		SetScriptedHUDInt( i, 0 );
		SetScriptedHUDFloat( i, 0 );
		SetScriptedHUDFlags( i, 0 );

		SetScriptedHUDPosX( i, 0 );
		SetScriptedHUDPosY( i, 0 );
		SetScriptedHUDPosWidth( i, 0 );
		SetScriptedHUDPosHeight( i, 0 );

		SetScriptedHUDStringSet( i, "" );
	}

	for (int i = 0; i < MAX_SCRIPTED_TIMERS; i++ )
	{
		SetScriptedHUDTimerMode( i, 0 );
		SetScriptedHUDTimerBase( i, 0 );
		SetScriptedHUDTimerAdd( i, 0 );
		SetScriptedHUDTimerReset( i ); 
	}
}
#endif

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsChallengeModeActive( void ) const
{
	return m_bChallengeModeActive;
}

//--------------------------------------------------------------------------------------------------------
int CTerrorGameRules::GetChallengeModeAchievementSlot( void ) const
{
	KeyValues *pGameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );

	if ( !m_bChallengeModeActive || !pGameMode )
	{
		return -1;
	}

	return pGameMode->GetInt( "achievementindex", -1 );
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::CheckAchievementsEnabled( int iAchievementID )
{
	// Disallow all achievements in last man on earth except the challenge completion one
	if ( IsChallengeModeActive() &&
		 iAchievementID != ACHIEVEMENT_L4D_COMPLETE_CHALLENGE_MODES &&
		 iAchievementID != ACHIEVEMENT_L4D_CHALLENGE_MODE_GNOME &&
		 iAchievementID != ACHIEVEMENT_L4D_DLC1_FREE_HAT )
	{
		KeyValues *pGameMode = g_pMatchExtL4D->GetGameModeInfo( mp_gamemode.GetString() );
		if ( pGameMode && !Q_stricmp( pGameMode->GetName(), "ultrarealism" ) )
		{
			return false;
		}
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::HasSacrificeEscapees( void ) const
{
	return	m_iSacrificeEscapees > 0;
}

//--------------------------------------------------------------------------------------------------------
bool CTerrorGameRules::IsSacrificeEscapee(CTerrorPlayer *player) const
{
	const unsigned int idx = player->entindex();
	const unsigned int bit = ( 1 << idx );
	return (m_iSacrificeEscapees & bit) != 0;
}

#ifdef GAME_DLL
//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::StoreSacrificeEscapees( void )
{
	m_iSacrificeEscapees = 0;

	for ( int i = 0; i < NUM_SURVIVOR_CHARACTERS; i++ )
	{
		m_bEscapedOnRescueVehicle[i] = false;
	}

	for ( unsigned int idx = 1; idx <= (unsigned int)gpGlobals->maxClients; ++idx )
	{
		CTerrorPlayer *player = ToTerrorPlayer( UTIL_EntityByIndex( idx ) );

		if ( !player )
			continue;

		if ( !player->IsAlive() )
			continue;

		if ( player->GetTeamNumber() != TEAM_SURVIVOR )
			continue;

		if ( player->GetPlayerPositionEntity() == NULL || player->GetPlayerPositionEntity() == player )	// << didn't get forced to a position for outro movie
			continue;

		const unsigned int bit = ( 1 << idx );	
		m_iSacrificeEscapees |= bit;

		SurvivorCharacterType character = player->GetCharacter();
		if ( character >= 0 && character < NUM_SURVIVOR_CHARACTERS )
		{
			m_bEscapedOnRescueVehicle[character] = true;
		}


		DevMsg( "*!* [%u] Sacrifice Escapee %s [%d]<%u> \n", gpGlobals->framecount, player->GetDebugName(), idx, bit );
	}


}


//--------------------------------------------------------------------------------------------------------
void CTerrorGameRules::ClearSacrificeEscapees( void )
{
	m_iSacrificeEscapees = 0;
}
#endif

//--------------------------------------------------------------------------------------------------------
class CTerrorGameRules_MatchEventsSink : public IMatchEventsSink
{
public:
	virtual void OnEvent( KeyValues *pEvent )
	{
		if ( TerrorGameRules() )
			TerrorGameRules()->OnMatchEvent( pEvent );
	}
};

//--------------------------------------------------------------------------------------------------------
static CTerrorGameRules_MatchEventsSink g_TerrorGameRules_MatchEventsSink;


//--------------------------------------------------------------------------------------------------------
void TerrorGameRulesListener_Init()
{
	if ( !g_pMatchFramework )
		return;

	g_pMatchFramework->GetEventsSubscription()->Subscribe( &g_TerrorGameRules_MatchEventsSink );
}

//--------------------------------------------------------------------------------------------------------
void TerrorGameRulesListener_Shutdown()
{
	if ( !g_pMatchFramework )
		return;

	g_pMatchFramework->GetEventsSubscription()->Unsubscribe( &g_TerrorGameRules_MatchEventsSink );
}

//--------------------------------------------------------------------------------------------------------
#if !defined(_X360)
class CTerrorAddonsEclipseContent : public CAutoGameSystemPerFrame, public CGameEventListener
{
public:

	// Subscribe to the match making events so we can update the cvar before the map is loaded 
	virtual bool Init()
	{
		ListenForGameEvent( "server_spawn" );
		return true;
	}
	
	virtual void PostInit()
	{
		// We need to do a one time force load of the vpk content system. We need to do this
		// after the other systems have init'd because the client will reload the HUD scheme
		// and it will crash unless the proper systems are ready. 
		engine->ManageAddonsForActiveSession( false, NULL, NULL );
	}

	// Unsubscribe from match making events
	virtual void Shutdown()
	{
	}
	virtual void FireGameEvent( IGameEvent *event )
	{
		if ( !event )
		{
			return;
		}

		const char *pEventName = event->GetName();
		if ( FStrEq( "server_spawn", pEventName ) )
		{
			const char *pMissionName = event->GetString( "mission" );
			const char *pGameMode = event->GetString( "gamemode" );

			char szMissionConfig[MAX_PATH] = {};
			KeyValues *pAllMissions = g_pMatchExtL4D->GetAllMissions();
			if ( pAllMissions )
			{
				KeyValues *pCurrentMission = pAllMissions->FindKey( pMissionName );
				if ( pCurrentMission )
				{
					pMissionName = pCurrentMission->GetString( "CfgFile", pMissionName );
					V_FileBase( pMissionName, szMissionConfig, ARRAYSIZE(szMissionConfig) );

				}
			}

			char szModeConfig[MAX_PATH] = {};
			KeyValues *pAllModes = g_pMatchExtL4D->GetAllModes();
			if ( pAllModes )
			{
				KeyValues *pCurrentMode = pAllModes->FindKey( pGameMode );
				if ( pCurrentMode )
				{
					pGameMode = pCurrentMode->GetString( "CfgFile" , pGameMode );
					V_FileBase( pGameMode, szModeConfig, ARRAYSIZE( szModeConfig ) );
				}
			}

			engine->ManageAddonsForActiveSession( event->GetBool( "vanilla" ), szMissionConfig, szModeConfig );
		}
	}
};

static CTerrorAddonsEclipseContent g_TerrorAddonsEclipseContent;
#endif
