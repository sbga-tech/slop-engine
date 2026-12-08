//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Journaling class for scripted mutations
//
//=============================================================================//

#include "cbase.h"
#include "director_scriptedevents.h"
#include "director_tactical.h"
#include "playercollector.h"
#include "zombiebot/witch/witch.h"
#include "terrorgamerules.h"
#include "scriptjournal.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define RELEASE_IF_VALID( hScr, hType )   \
	do {                                  \
		if ( IsValid( hScr ) )            \
		{                                 \
			g_pScriptVM->Release##hType( hScr ); \
			hScr = INVALID_HSCRIPT;       \
		}                                 \
	} while (0)

//--------------------------------------------------------------------------------------------------------
CScriptJournal::CScriptJournal()
{
	m_bJournal = false;
	m_scriptLevel = CDirector::CHALLENGE_SCRIPT;
}

//--------------------------------------------------------------------------------------------------------
void CScriptJournal::SetScriptLevel( CDirector::ScriptLevels_t level )
{
	m_scriptLevel = level;
}

//--------------------------------------------------------------------------------------------------------
void CScriptJournal::Reset( void )
{
	if ( m_bJournal )
	{
		ToggleJournal();
	}

	m_flJournalTickRate = 0.5f;
}

//--------------------------------------------------------------------------------------------------------
void CScriptJournal::TermScripts( void )
{
	if (g_pScriptVM)
	{
		RELEASE_IF_VALID( m_hJournalFunc, Function );
	}
}

//--------------------------------------------------------------------------------------------------------
void CScriptJournal::ToggleJournal( void )
{ 
	m_bJournal = !m_bJournal; 
	m_journalTimer.Invalidate(); 

	if (!m_bJournal || m_journalFileHandle != FILESYSTEM_INVALID_HANDLE)
	{
		char tmp[1024];
		V_sprintf_safe( tmp, "]\n");
		g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle );

		g_pFullFileSystem->Close( m_journalFileHandle );
		m_journalFileHandle = FILESYSTEM_INVALID_HANDLE;

		DevMsg("Closing journal file\n");
	}   // this is super dubious - really maybe just an explicit flush call would be good?
}

//--------------------------------------------------------------------------------------------------------
void CScriptJournal::UpdateJournal( void )
{
	if ( m_bJournal )
	{
		if ( !m_journalTimer.HasStarted() || m_journalTimer.IsElapsed() )
		{
			Journal();
		}
	}
}

//--------------------------------------------------------------------------------------------------------
void CScriptJournal::DumpEntityInfoToSq( const char *pszHeader, CUtlVector<CTerrorPlayer*> &pPlayers, bool bAddClose )
{
	char tmp[1024];
	if (pszHeader)
		V_sprintf_safe( tmp, "\t\t%s = [ ", pszHeader );
	else
		V_sprintf_safe( tmp, "");
	for ( int i=0; i < pPlayers.Count(); ++i )
	{
		CTerrorPlayer *pEnt = pPlayers[i];
		const Vector vPos = pEnt->GetAbsOrigin();
		V_sprintfcat_safe( tmp, "%s[%d, %d, %.1f, %.1f, %.1f, %d] ", i == 0 ? "" : ", ", pEnt->entindex(), pEnt->GetClass(), vPos.x, vPos.y, vPos.z, pEnt->GetHealth() * ( pEnt->IsIncapacitated() ? -1 : 1 ) );
	}
	if (bAddClose)
		V_sprintfcat_safe( tmp, "]\n" );
	g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle);
}

//--------------------------------------------------------------------------------------------------------
// print a simple comma delimited mob population info string for analysis in squirrel
// add keyframes here too for kills, spawns, etc?
//--------------------------------------------------------------------------------------------------------
void CScriptJournal::Journal( void )
{
	char tmp[2048];

	if (m_journalFileHandle == FILESYSTEM_INVALID_HANDLE)
	{
		char szJournal[]="c:/l4journal000.nut";
		int i = 0;
		while ( i < 999 && g_pFullFileSystem->FileExists(szJournal) )
		{
			i++;
			szJournal[strlen(szJournal)-7] = '0' + i/100;
			szJournal[strlen(szJournal)-6] = '0' + (i%100)/10;
			szJournal[strlen(szJournal)-5] = '0' + i%10;
		}
		if (i > 999)
		{
			Warning("Out of Journal Filenames! Go Clean Up!\n");
			return;
		}
		DevMsg("Journaling to %s\n", szJournal );
		m_journalFileHandle = g_pFullFileSystem->Open( szJournal, "w");
		Assert(m_journalFileHandle != FILESYSTEM_INVALID_HANDLE);
		V_sprintf_safe( tmp, "JournalModeName <- \"%s\"\nJournalMapName <- \"%s\"\n", TheDirector->GetGameMode(), STRING( gpGlobals->mapname ) );
		// want to store time but cant figure out how to get it!
		PlayerCollector players_active( TEAM_SURVIVOR, PlayerCollector::ALIVE );
		ForEachTerrorPlayer( players_active );
		V_sprintfcat_safe( tmp, "JournalPlayers <- [");
		for ( int j = 0; j < players_active.m_playerVector.Count(); ++j )
		{
			CTerrorPlayer *pPlayer = players_active.m_playerVector[j];
			V_sprintfcat_safe( tmp, "%s {idx=%d,name=\"%s\"}",j==0?"":",", pPlayer->entindex(), pPlayer->GetPlayerName());
		}
		V_sprintfcat_safe( tmp, " ]\n\n");
		V_sprintfcat_safe( tmp, "JournalDataStream <-\n[\n");
		g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle );
		m_hJournalFunc = TheDirector->GetScriptScope( m_scriptLevel )->LookupFunction("JournalFunc", true);
	}

	PlayerCollector players( TEAM_ZOMBIE, PlayerCollector::ALIVE );  // this doesnt get witches
	ForEachTerrorPlayer( players );

	float flCooldown = TerrorGameRules()->GetHoldoutCooldownEndTime() - gpGlobals->curtime;

	V_sprintf_safe( tmp, "\t{ Time = %.2f\n", gpGlobals->curtime );
	V_sprintfcat_safe( tmp, "\t\tCooldown = %.2f\n", flCooldown > 0 ? flCooldown : -1 );
	V_sprintfcat_safe( tmp, "\t\tCommons = %d\n", TheDirector->GetTacticalServices()->GetCommonInfectedCount() );
	V_sprintfcat_safe( tmp, "\t\tSpecials = %d\n", players.m_playerVector.Count() );
	V_sprintfcat_safe( tmp, "\t\tLimits = [ %d, %d ]\n", TheDirector->GetCommonInfectedLimit(), TheDirector->GetMaxPlayerZombies() );
	V_sprintfcat_safe( tmp, "\t\tWave = %d\n", 0);
	V_sprintfcat_safe( tmp, "\t\tStageType = %d\n", TheDirector->GetScriptedEventManager()->GetScriptedEventStage() );
	V_sprintfcat_safe( tmp, "\t\tStageTimer = %.2f\n", TheDirector->GetScriptedEventManager()->GetScriptedEventStageRemainingTime() );
	g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle);

	// all the coordinates/layout for the mobs/specials/players/etc
	PlayerCollector humans( TEAM_SURVIVOR, PlayerCollector::ALIVE );
	ForEachTerrorPlayer( humans);
	DumpEntityInfoToSq( "players", humans.m_playerVector );
	DumpEntityInfoToSq( "mobs", players.m_playerVector, false );

	V_sprintf_safe( tmp, "%s", players.m_playerVector.Count()>0 ? ",":"" );
	for ( int i = 0, logged = 0 ; i < TheWitches.Count() ; i++ )
		if ( TheWitches[i]->IsAlive() )
		{
			Witch *pEnt = TheWitches[i];
			const Vector vPos = pEnt->GetAbsOrigin();
			V_sprintfcat_safe( tmp, "%s[%d, %d, %.1f, %.1f, %.1f, %d] ", logged++ == 0 ? "" : ", ", pEnt->entindex(), pEnt->GetClass(), vPos.x, vPos.y, vPos.z, pEnt->GetHealth() );
		}
	V_sprintfcat_safe( tmp, "]\n" );
	g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle);


	CommonInfectedCollector collector( CICT_ALL_COMMON_INFECTED );
	TheNextBots().ForEachBot( collector );
	V_sprintf_safe( tmp, "\t\t%s = [ ", "commons" );
	for ( int i=0; i < collector.m_commonInfectedVector.Count(); ++i )
	{
		Infected *pCommon = collector.m_commonInfectedVector[i];
		const Vector vPos = pCommon->GetAbsOrigin();
		V_sprintfcat_safe( tmp, "%s[%d,%d,%d] ", i == 0 ? "" : ", ", (int)vPos.x, (int)vPos.y, (int)vPos.z );
	}
	V_sprintfcat_safe( tmp, "]\n" );
	g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle);

	V_sprintf_safe( tmp, "\t\tTimers = [ ");
	for ( int i = 0; i < NUM_SPECIAL_ZOMBIES; i++ )
	{
		V_sprintfcat_safe(tmp, "%s%.2f", i == 0 ? "" : ", ", MAX( 0.0f, ceilf( TheDirector->GetSpecialInhibitSpawnTimeRemaining( i ) ) ) );
	}
	for ( int i = 0; i < 20; i++ )
	{
		V_sprintfcat_safe(tmp, ",%.2f", i < TheDirector->GetNumSpecialSlots() ? TheDirector->GetSpecialSlotTimeRemaining( i ) : -1 );
	}
	V_sprintfcat_safe( tmp, "]\n" );
	g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle);

	if ( m_hJournalFunc )
	{
		if ( TheDirector->GetScriptScope( m_scriptLevel )->Call( m_hJournalFunc ) == SCRIPT_DONE )
		{
			ScriptVariant_t vValue;
			if (g_pScriptVM->GetValue( TheDirector->GetScriptOptionsTable(), "JournalString", &vValue ))
			{
				if (vValue.GetType() == FIELD_CSTRING)
				{
					const char *pStr = vValue;
					V_sprintf_safe( tmp, "\t\tcustom = %s\n", pStr);
					g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle);
				}
			}
		}
	}

	V_sprintf_safe( tmp, "\t\t}\n" );
	g_pFullFileSystem->Write( tmp, V_strlen(tmp), m_journalFileHandle);

	m_journalTimer.Start( 0.5f );
}
