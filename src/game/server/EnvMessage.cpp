//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Implements visual effects entities: sprites, beams, bubbles, etc.
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "zoneswitches.h"
#include "envmessage.h"
#include "engine/ienginesound.h"
#include "keyvalues.h"
#include "filesystem.h"
#include "color.h"
#include "terrorplayer.h"
#include "terrorgamerules.h"
#include "playercollector.h"
#include "vote_controller.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

LINK_ENTITY_TO_CLASS( env_message, CMessage );

BEGIN_DATADESC( CMessage )

	DEFINE_KEYFIELD( m_iszMessage, FIELD_STRING, "message" ),
	DEFINE_KEYFIELD( m_sNoise, FIELD_SOUNDNAME, "messagesound" ),
	DEFINE_KEYFIELD( m_MessageAttenuation, FIELD_INTEGER, "messageattenuation" ),
	DEFINE_KEYFIELD( m_MessageVolume, FIELD_FLOAT, "messagevolume" ),

	DEFINE_FIELD( m_Radius, FIELD_FLOAT ),

	DEFINE_INPUTFUNC( FIELD_VOID, "ShowMessage", InputShowMessage ),

	DEFINE_OUTPUT(m_OnShowMessage, "OnShowMessage"),

END_DATADESC()



//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CMessage::Spawn( void )
{
	Precache();

	SetSolid( SOLID_NONE );
	SetMoveType( MOVETYPE_NONE );

	switch( m_MessageAttenuation )
	{
	case 1: // Medium radius
		m_Radius = ATTN_STATIC;
		break;
	
	case 2:	// Large radius
		m_Radius = ATTN_NORM;
		break;

	case 3:	//EVERYWHERE
		m_Radius = ATTN_NONE;
		break;
	
	default:
	case 0: // Small radius
		m_Radius = SNDLVL_IDLE;
		break;
	}
	m_MessageAttenuation = 0;

	// Remap volume from [0,10] to [0,1].
	m_MessageVolume *= 0.1;

	// No volume, use normal
	if ( m_MessageVolume <= 0 )
	{
		m_MessageVolume = 1.0;
	}
}


void CMessage::Precache( void )
{
	if ( m_sNoise != NULL_STRING )
	{
		PrecacheScriptSound( STRING(m_sNoise) );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Input handler for showing the message and/or playing the sound.
//-----------------------------------------------------------------------------
void CMessage::InputShowMessage( inputdata_t &inputdata )
{
	CBaseEntity *pPlayer = NULL;

	if ( m_spawnflags & SF_MESSAGE_ALL )
	{
		UTIL_ShowMessageAll( STRING( m_iszMessage ) );
	}
	else
	{
		if ( inputdata.pActivator && inputdata.pActivator->IsPlayer() )
		{
			pPlayer = inputdata.pActivator;
		}
		else
		{
			pPlayer = (gpGlobals->maxClients > 1) ? NULL : UTIL_GetLocalPlayer();
		}

		if ( pPlayer && pPlayer->IsPlayer() )
		{
			UTIL_ShowMessage( STRING( m_iszMessage ), ToBasePlayer( pPlayer ) );
		}
	}

	if ( m_sNoise != NULL_STRING )
	{
		CPASAttenuationFilter filter( this );
		
		EmitSound_t ep;
		ep.m_nChannel = CHAN_BODY;
		ep.m_pSoundName = (char*)STRING(m_sNoise);
		ep.m_flVolume = m_MessageVolume;
		ep.m_SoundLevel = ATTN_TO_SNDLVL( m_Radius );

		EmitSound( filter, entindex(), ep );
	}

	if ( m_spawnflags & SF_MESSAGE_ONCE )
	{
		UTIL_Remove( this );
	}

	m_OnShowMessage.FireOutput( inputdata.pActivator, this );
}


void CMessage::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	inputdata_t inputdata;

	inputdata.pActivator	= NULL;
	inputdata.pCaller		= NULL;

	InputShowMessage( inputdata );
}


#ifndef TERROR
class CCredits : public CPointEntity
{
public:
	DECLARE_CLASS( CMessage, CPointEntity );
	DECLARE_DATADESC();

	void	Spawn( void );
	void	InputRollCredits( inputdata_t &inputdata );
	void	InputRollOutroCredits( inputdata_t &inputdata );
	void	InputShowLogo( inputdata_t &inputdata );
	void	InputSetLogoLength( inputdata_t &inputdata );

	COutputEvent m_OnCreditsDone;

	virtual void OnRestore();
private:

	void		RollOutroCredits();

	bool		m_bRolledOutroCredits;
	float		m_flLogoLength;
};

LINK_ENTITY_TO_CLASS( env_credits, CCredits );

BEGIN_DATADESC( CCredits )
	DEFINE_INPUTFUNC( FIELD_VOID, "RollCredits", InputRollCredits ),
	DEFINE_INPUTFUNC( FIELD_VOID, "RollOutroCredits", InputRollOutroCredits ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ShowLogo", InputShowLogo ),
	DEFINE_INPUTFUNC( FIELD_FLOAT, "SetLogoLength", InputSetLogoLength ),
	DEFINE_OUTPUT( m_OnCreditsDone, "OnCreditsDone"),

	DEFINE_FIELD( m_bRolledOutroCredits, FIELD_BOOLEAN ),
	DEFINE_FIELD( m_flLogoLength, FIELD_FLOAT )
END_DATADESC()

void CCredits::Spawn( void )
{
	SetSolid( SOLID_NONE );
	SetMoveType( MOVETYPE_NONE );
}

static void CreditsDone_f( void )
{
	CCredits *pCredits = (CCredits*)gEntList.FindEntityByClassname( NULL, "env_credits" );

	if ( pCredits )
	{
		pCredits->m_OnCreditsDone.FireOutput( pCredits, pCredits );
	}
}

static ConCommand creditsdone("creditsdone", CreditsDone_f );

extern ConVar sv_unlockedchapters;

void CCredits::OnRestore()
{
	BaseClass::OnRestore();

	if ( m_bRolledOutroCredits )
	{
		// Roll them again so that the client .dll will send the "creditsdone" message and we'll
		//  actually get back to the main menu
		RollOutroCredits();
	}
}

void CCredits::RollOutroCredits()
{
	sv_unlockedchapters.SetValue( "15" );
	
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();

	CSingleUserRecipientFilter user( pPlayer );
	user.MakeReliable();

	UserMessageBegin( user, "CreditsMsg" );
		WRITE_BYTE( 3 );
	MessageEnd();
}

void CCredits::InputRollOutroCredits( inputdata_t &inputdata )
{
	RollOutroCredits();

	// In case we save restore
	m_bRolledOutroCredits = true;

	gamestats->Event_Credits();
}

void CCredits::InputShowLogo( inputdata_t &inputdata )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();

	CSingleUserRecipientFilter user( pPlayer );
	user.MakeReliable();

	if ( m_flLogoLength )
	{
		UserMessageBegin( user, "LogoTimeMsg" );
			WRITE_FLOAT( m_flLogoLength );
		MessageEnd();
	}
	else
	{
		UserMessageBegin( user, "CreditsMsg" );
			WRITE_BYTE( 1 );
		MessageEnd();
	}
}

void CCredits::InputSetLogoLength( inputdata_t &inputdata )
{
	m_flLogoLength = inputdata.value.Float();
}

void CCredits::InputRollCredits( inputdata_t &inputdata )
{
	CBasePlayer *pPlayer = UTIL_GetLocalPlayer();

	CSingleUserRecipientFilter user( pPlayer );
	user.MakeReliable();

	UserMessageBegin( user, "CreditsMsg" );
		WRITE_BYTE( 2 );
	MessageEnd();
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Play the outtro stats at the end of the campaign
//-----------------------------------------------------------------------------
class COuttroStats : public CPointEntity
{
public:
	DECLARE_CLASS( COuttroStats, CPointEntity );
	DECLARE_DATADESC();

	void Spawn( void );
	void InputPZEndGame( inputdata_t &inputdata );
	void InputRollCredits( inputdata_t &inputdata );
	void InputRollStatsCrawl( inputdata_t &inputdata );
	void InputSkipStateChanged( inputdata_t &inputdata );

	void SkipThink( void );
	void PZEndThink( void );
	void CalcPZStats( SEndGameVoteStats &stats );
	void CalcSkipState( int &skippingPlayers, int &totalPlayers );

private:
	void SendPZEndGameMessage( SEndGameVoteStats const &stats );

	COutputEvent m_OnOuttroStatsDone;
	CountdownTimer m_voteTimer;
	CountdownTimer m_postVoteTimer;

	struct sRematchVote
	{
		byte team;
		byte vote;
	};
	sRematchVote m_votes[MAX_PLAYERS+1];

	EPZEndGamePanelVote m_voteResult;
};

//-----------------------------------------------------------------------------
extern ConVar sv_alltalk;

//-----------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( env_outtro_stats, COuttroStats );

BEGIN_DATADESC( COuttroStats )
	DEFINE_INPUTFUNC( FIELD_VOID, "PZEndGame", InputPZEndGame ),
	DEFINE_INPUTFUNC( FIELD_VOID, "RollStatsCrawl", InputRollStatsCrawl ),
	DEFINE_INPUTFUNC( FIELD_VOID, "RollCredits", InputRollCredits ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SkipStateChanged", InputSkipStateChanged ),
	DEFINE_OUTPUT( m_OnOuttroStatsDone, "OnOuttroStatsDone"),
END_DATADESC()

//-----------------------------------------------------------------------------
ConVar sv_pz_endgame_vote_period( "sv_pz_endgame_vote_period", "12", 0, "How long players get to vote to play again in a game with player controlled zombies." );
ConVar sv_pz_endgame_vote_post_period( "sv_pz_endgame_vote_post_period", "5", 0, "Post period after end game vote." );

//-----------------------------------------------------------------------------
void COuttroStats::Spawn( void )
{
	SetSolid( SOLID_NONE );
	SetMoveType( MOVETYPE_NONE );
}

//-----------------------------------------------------------------------------
void COuttroStats::InputPZEndGame( inputdata_t &inputdata )
{
	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		return;
	}

	if ( g_voteController )
	{
		g_voteController->CancelCurrentVote();
		g_voteController->IncrementVoteBlock();
	}

	m_voteTimer.Start( sv_pz_endgame_vote_period.GetFloat() );
	memset( &m_votes, 0, sizeof( m_votes ) );

	m_voteResult = kPZEndGamePanelVote_None;

	CReliableBroadcastRecipientFilter players;
	UserMessageBegin( players, "PZEndGamePanelMsg" );
		WRITE_BYTE( 1 ); // show
	MessageEnd();

	SetThink( &COuttroStats::PZEndThink );
	SetNextThink( gpGlobals->curtime + 1.0 );

	TheDirector->SetPlayingOuttroStatsCrawl( true );

	SEndGameVoteStats stats;
	CalcPZStats( stats );
	SendPZEndGameMessage( stats );
}

//-----------------------------------------------------------------------------
void COuttroStats::InputRollStatsCrawl( inputdata_t &inputdata )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		return;
	}

	CReliableBroadcastRecipientFilter players;
	UserMessageBegin( players, "StatsCrawlMsg" );
	MessageEnd();

	SetThink( &COuttroStats::SkipThink );
	SetNextThink( gpGlobals->curtime + 1.0 );

	TheDirector->SetPlayingOuttroStatsCrawl( true );
}

//-----------------------------------------------------------------------------
void COuttroStats::InputRollCredits( inputdata_t &inputdata )
{
	if ( CTerrorGameRules::IsVersusMode() )
	{
		return;
	}

	CReliableBroadcastRecipientFilter players;
	UserMessageBegin( players, "creditsMsg" );
	MessageEnd();
}

//-----------------------------------------------------------------------------
void COuttroStats::SkipThink( void )
{
	// if all valid players are skipping, then end
	int iNumSkips = 0;
	int iNumPlayers = 0;
	CalcSkipState( iNumSkips, iNumPlayers );

	if ( iNumSkips >= iNumPlayers )
	{
		TheDirector->StartScenarioExit();
	}
	else
		SetNextThink( gpGlobals->curtime + 1.0 );
}

//-----------------------------------------------------------------------------
void COuttroStats::PZEndThink( void )
{
	SEndGameVoteStats stats;
	CalcPZStats( stats );

	// Check to see if we should finish the vote
	if ( m_voteTimer.IsElapsed() ||	( stats.m_voteFinished[0] && stats.m_voteFinished[1] ) )
	{
		if ( m_voteResult == kPZEndGamePanelVote_None )
		{
			// Figure out who won!
			if ( ( !stats.m_numPlayers[0] || stats.m_votesYes[0] > stats.m_votesNo[0] ) &&
				 ( !stats.m_numPlayers[1] || stats.m_votesYes[1] > stats.m_votesNo[1] ) )
			{
				m_voteResult = kPZEndGamePanelVote_Yes;
			}
			else
			{
				m_voteResult = kPZEndGamePanelVote_No;
			}

			m_postVoteTimer.Start( sv_pz_endgame_vote_post_period.GetFloat() );
			SendPZEndGameMessage( stats );
		}

		if ( m_postVoteTimer.IsElapsed() )
		{
			if ( g_voteController )
			{
				g_voteController->DecrementVoteBlock();
			}

			TheDirector->HideScoreboard();

			CReliableBroadcastRecipientFilter players;
			UserMessageBegin( players, "PZEndGamePanelMsg" );
				WRITE_BYTE( 0 ); // hide
			MessageEnd();

			// time's up see who won, tie breaker goes to lobby
			if ( m_voteResult == kPZEndGamePanelVote_Yes )
			{
				TheDirector->Rematch();
			}
			else
			{
				// return to lobby
				TheDirector->FinishScenarioExit();
			}

			// bypass next think below
			return;
		}
	}

	SetNextThink( gpGlobals->curtime + 1.0 );
}

//-----------------------------------------------------------------------------
void COuttroStats::CalcPZStats( SEndGameVoteStats &stats )
{
	memset( &stats, 0 , sizeof( stats ) );

	for ( int i=1;i<=gpGlobals->maxClients;i++ )
	{
		CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

		if ( !pTerrorPlayer )
			continue;

		if( !pTerrorPlayer->IsConnected() )
			continue;

		if ( pTerrorPlayer->IsBot() )
			continue;

		if ( pTerrorPlayer->GetTeamNumber() != TEAM_SURVIVOR && pTerrorPlayer->GetTeamNumber() != TEAM_ZOMBIE )
			continue;

		int team = ( pTerrorPlayer->GetTeamNumber() == TEAM_SURVIVOR ) ? 0 : 1;
		++stats.m_numPlayers[ team ];

		// i == pTerrorPlayer->entindex()
		// If we have no vote registered yet for this player and they have voted OR if the team they are on is not the same as the vote we have, record the new state
		if ( ( m_votes[i].vote == kPZEndGamePanelVote_None && pTerrorPlayer->GetPZEndGameVote() != kPZEndGamePanelVote_None ) || 
			 ( m_votes[i].vote != kPZEndGamePanelVote_None && team != m_votes[i].team ) )
		{
			// It's a vote we don't know about yet
			m_votes[i].vote = pTerrorPlayer->GetPZEndGameVote();
			m_votes[i].team = team;
		}

		if ( m_votes[i].vote == kPZEndGamePanelVote_Yes )
			++stats.m_votesYes[ m_votes[i].team ];
		if ( m_votes[i].vote == kPZEndGamePanelVote_No )
			++stats.m_votesNo[ m_votes[i].team ];
	}

	bool teamVotedNo = false;

	for ( int i=0; i < 2; ++i )
	{
#ifdef _DEBUG
		if ( stats.m_numPlayers[i] == 0 )
			continue;
#endif

		// if the timer is up we are finished
		if ( m_voteTimer.IsElapsed() || stats.m_votesYes[ i ] + stats.m_votesNo[ i ] == stats.m_numPlayers[ i ] )
		{
			stats.m_voteFinished[ i ] = true;
			if ( !m_voteTimer.IsElapsed()  && stats.m_votesNo[ i ] >= stats.m_votesYes[ i ] )
			{
				teamVotedNo = true;
			}
		}
	}

	// If one team votes no, we're done (both teams have to vote yes)
	if ( teamVotedNo )
	{
		stats.m_voteFinished[ 0 ] = true;
		stats.m_voteFinished[ 1 ] = true;
	}

	if ( g_ZoneServer.ShowMessage( 14 ) )
		Msg(">>>REMATCH Stats START\n");
	for ( int i=0;i < 2; ++i )
	{
		if ( g_ZoneServer.ShowMessage( 19 ) )
			Msg("Team %d: %s\n", i,	stats.m_voteFinished[ i ] ? "Finished" : "Still voting" );
		if ( g_ZoneServer.ShowMessage( 16 ) )
			Msg("    %d players\n", stats.m_numPlayers[i] );
		if ( g_ZoneServer.ShowMessage( 17 ) )
			Msg("    %d yes\n", stats.m_votesYes[i] );
		if ( g_ZoneServer.ShowMessage( 18 ) )
			Msg("    %d no\n", stats.m_votesNo[i] );
	}
	if ( g_ZoneServer.ShowMessage( 15 ) )
		Msg(">>>>REMATCH Stats END\n");
}


void COuttroStats::CalcSkipState( int &skippingPlayers, int &totalPlayers )
{
	// calc skip state
	skippingPlayers = 0;
	totalPlayers = 0;

#ifdef TERROR
	for ( int i=1;i<=gpGlobals->maxClients;i++ )
	{
		CTerrorPlayer *pTerrorPlayer = ToTerrorPlayer( UTIL_PlayerByIndex( i ) );

		if ( !pTerrorPlayer )
			continue;

		if( !pTerrorPlayer->IsConnected() )
			continue;

		if ( pTerrorPlayer->IsBot() )
			continue;

		if ( pTerrorPlayer->GetTeamNumber() != TEAM_SURVIVOR && 
				pTerrorPlayer->GetTeamNumber() != TEAM_ZOMBIE && 
				pTerrorPlayer->GetTeamNumber() != TEAM_SPECTATOR )	// idle players
			continue;

		totalPlayers++;

		if ( pTerrorPlayer->IsSkippingOuttro() )
		{
			skippingPlayers++;
		}
	}

#endif // TERROR
}

void COuttroStats::SendPZEndGameMessage( SEndGameVoteStats const &stats )
{
	CReliableBroadcastRecipientFilter players;
	UserMessageBegin( players, "PZEndGameVoteStatsMsg" );
		for ( int i = 0; i < 2; ++i )
		{
			WRITE_BYTE( stats.m_numPlayers[i] );
			WRITE_BYTE( stats.m_votesYes[i] );
			WRITE_BYTE( stats.m_votesNo[i] );
			WRITE_BYTE( stats.m_voteFinished[i] );
		}
	MessageEnd();
}

void COuttroStats::InputSkipStateChanged( inputdata_t &inputdata )
{
	if ( CTerrorGameRules::HasPlayerControlledZombies() )
	{
		SEndGameVoteStats stats;
		CalcPZStats( stats );
		SendPZEndGameMessage(stats);
	}
	else
	{
		int iNumSkips = 0;
		int iNumPlayers = 0;
		CalcSkipState( iNumSkips, iNumPlayers );
	
		DevMsg( "COuttroStats: Skip state changed. %d players, %d skips\n", iNumPlayers, iNumSkips );
		// Don't send to players in singleplayer
		if ( iNumPlayers > 1 )
		{
			CReliableBroadcastRecipientFilter players;
			UserMessageBegin( players, "StatsSkipState" );
				WRITE_BYTE( iNumSkips );
				WRITE_BYTE( iNumPlayers );
			MessageEnd();
		}
	}
}

void CC_Test_Outtro_Stats( const CCommand& args )
{
	CBaseEntity *pOuttro = gEntList.FindEntityByClassname( NULL, "env_outtro_stats" );
	if ( pOuttro )
	{
		variant_t emptyVariant;
		pOuttro->AcceptInput( "RollStatsCrawl", NULL, NULL, emptyVariant, 0 );
	}
}
static ConCommand test_outtro_stats("test_outtro_stats", CC_Test_Outtro_Stats, 0, FCVAR_CHEAT);

void CC_Test_Outtro_PZEndGame( const CCommand& args )
{
	CBaseEntity *pOuttro = gEntList.FindEntityByClassname( NULL, "env_outtro_stats" );
	if ( !pOuttro )
	{
		pOuttro = CBaseEntity::Create( "env_outtro_stats", vec3_origin, vec3_angle );
	}

	if ( pOuttro )
	{
		variant_t emptyVariant;
		pOuttro->AcceptInput( "PZEndGame", NULL, NULL, emptyVariant, 0 );
	}
}
static ConCommand test_outtro_pzendgame("test_outtro_pzendgame", CC_Test_Outtro_PZEndGame, 0, FCVAR_CHEAT);
