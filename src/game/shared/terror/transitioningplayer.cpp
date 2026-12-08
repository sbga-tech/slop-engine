// TransitioningPlayer.cpp
// A placeholder entity representing a player who is still transitioning across a changelevel
// Copyright 2006 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "transitioningplayer.h"
#ifdef CLIENT_DLL
	#include "clientterrorplayer.h"
	#include "c_breakableprop.h"
#else
	#include "terrorplayer.h"
	#include "weapons/weaponactivities.h"
	#include "datacache/imdlcache.h"
#endif
#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

void RemoveTransitioningPlayerRecord( int userID );
extern ConVar DirectorTransitionTimeout;

CUtlVector< CTransitioningPlayer * > g_TransitioningPlayers;

int FindTransitioningPlayerIndex( CTransitioningPlayer *player )
{
	return g_TransitioningPlayers.Find( player );
}

#ifdef CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_TransitioningPlayer, DT_TransitioningPlayer, CTransitioningPlayer)
	RecvPropInt( RECVINFO( m_loadingProgress ) ),
	RecvPropInt( RECVINFO( m_userID ) ),
	RecvPropInt( RECVINFO( m_score ) ),
	RecvPropInt( RECVINFO( m_deaths ) ),
	RecvPropInt( RECVINFO( m_iHealth ) ),
	RecvPropInt( RECVINFO( m_healthBuffer ) ),
	RecvPropBool( RECVINFO( m_isAlive ) ),
	RecvPropBool( RECVINFO( m_isDying ) ),
	RecvPropBool( RECVINFO( m_isIncapacitated ) ),
	RecvPropBool( RECVINFO( m_isIT ) ),
	RecvPropString( RECVINFO( m_playerName ) ),
	RecvPropInt( RECVINFO( m_character ) ),
	RecvPropBool( RECVINFO( m_hasMolotov ) ),
	RecvPropBool( RECVINFO( m_hasGrenade ) ),
	RecvPropBool( RECVINFO( m_hasFirstAidKit ) ),
	RecvPropBool( RECVINFO( m_hasPainPills ) ),
	RecvPropInt( RECVINFO( m_primaryWeaponID ) ),
	RecvPropInt( RECVINFO( m_secondaryWeaponID ) ),
END_RECV_TABLE()


//--------------------------------------------------------------------------------------------------------
C_TransitioningPlayer::C_TransitioningPlayer( void )
{
	g_TransitioningPlayers.AddToTail( this );
	m_blinkFlexController = (LocalFlexController_t)-1;
	SetViewOffset( VEC_VIEW );
}


//--------------------------------------------------------------------------------------------------------
C_TransitioningPlayer::~C_TransitioningPlayer()
{
	int index = FindTransitioningPlayerIndex( this );
	if ( index != g_TransitioningPlayers.InvalidIndex() )
	{
		g_TransitioningPlayers.Remove( index );
	}

	RemoveAddonModels();
}


//--------------------------------------------------------------------------------------------------------
C_TransitioningPlayer *C_TransitioningPlayer::GetPlayerByCharacter( SurvivorCharacterType character )
{
	for ( int i=0; i<g_TransitioningPlayers.Count(); ++i )
	{
		C_TransitioningPlayer *player = g_TransitioningPlayers[i];

		if ( player == NULL )
			continue;

		if ( player->IsDormant() )
			continue;

		if ( !IsASurvivorTeam( player->GetTeamNumber() ) )
			continue;

		if ( player->GetCharacter() != character )
			continue;

		return player;
	}

	return NULL;
}

#else // !CLIENT_DLL

const float TransitionThinkInterval = 1.0f;
ConVar RemoveTransitioningPlayers( "z_transitioning_players_remove", "1", FCVAR_CHEAT );

//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( info_transitioning_player, CTransitioningPlayer );


//--------------------------------------------------------------------------------------------------------
CTransitioningPlayer::CTransitioningPlayer( void )
{
	g_TransitioningPlayers.AddToTail( this );
	ListenForGameEvent( "player_transitioned" );
	ListenForGameEvent( "player_disconnect" );
}


//--------------------------------------------------------------------------------------------------------
CTransitioningPlayer::~CTransitioningPlayer()
{
	int index = FindTransitioningPlayerIndex( this );
	if ( index != g_TransitioningPlayers.InvalidIndex() )
	{
		g_TransitioningPlayers.Remove( index );
	}
	RemoveTransitioningPlayerRecord( m_userID );
}


//--------------------------------------------------------------------------------------------------------
void CTransitioningPlayer::Init(
	const char *playerName,
	int score,
	int deaths,
	int userID,
	int teamNumber,
	int health,
	int healthBuffer,
	bool isAlive,
	bool isDying,
	bool isIncapacitated,
	bool isIT,
	SurvivorCharacterType character )
{
	Q_strncpy( m_playerName.GetForModify(), playerName, MAX_PLAYER_NAME_LENGTH );
	m_userID = userID;
	m_score = score;
	m_deaths = deaths;
	ChangeTeam( teamNumber );
	SetHealth( health );
	m_healthBuffer = healthBuffer;
	m_isAlive = isAlive;
	m_isDying = isDying;
	m_isIncapacitated = isIncapacitated;
	m_isIT = isIT;
	m_character = character;
	m_loadingProgress = 0;

	SetThink( &CTransitioningPlayer::TransitionThink );
	SetNextThink( gpGlobals->curtime + TransitionThinkInterval );
	SetSolid( SOLID_NONE );

	SetViewOffset( VEC_VIEW );

	Assert( teamNumber != TEAM_L4D1_SURVIVOR );
	
	if ( teamNumber == TEAM_SURVIVOR && m_character != INVALID_SURVIVOR_CHARACTER )
	{
		extern CUtlVectorInitialized< const char * > SurvivorModels;
		SetModel( SurvivorModels[m_character] );

		MDLCACHE_CRITICAL_SECTION();
		SetSequence( SelectWeightedSequence( ACT_IDLE_CALM_PISTOL ) );

		SetCollisionBounds( VEC_HULL_MIN, VEC_HULL_MAX );
	}
	else
	{
		SetRenderMode( kRenderNone );
	}
}


//--------------------------------------------------------------------------------------------------------
void CTransitioningPlayer::InitItems( CSWeaponID primaryWeaponID, CSWeaponID secondaryWeaponID, bool hasMolotv, bool hasGrenade, bool hasKit, bool hasPills )
{
	m_primaryWeaponID = primaryWeaponID;
	m_secondaryWeaponID = secondaryWeaponID;
	m_hasMolotov = hasMolotv;
	m_hasGrenade = hasGrenade;
	m_hasFirstAidKit = hasKit;
	m_hasPainPills = hasPills;
}


//--------------------------------------------------------------------------------------------------------
int CTransitioningPlayer::ShouldTransmit( const CCheckTransmitInfo *pInfo )
{
	return FL_EDICT_ALWAYS;
}


//--------------------------------------------------------------------------------------------------------
void CTransitioningPlayer::FireGameEvent( IGameEvent *event )
{
	if ( FStrEq( event->GetName(), "player_transitioned" ) )
	{
		int userID = event->GetInt( "userid", 0 );
		if ( userID == m_userID )
		{
			// Our real player transitioned - remove the placeholder
			if ( RemoveTransitioningPlayers.GetBool() )
			{
				UTIL_Remove( this );
			}
		}
	}
	else if ( FStrEq( event->GetName(), "player_disconnect" ) )
	{
		int userID = event->GetInt( "userid", 0 );
		if ( userID == m_userID )
		{
			// Our real player disconnected - remove the placeholder
			if ( RemoveTransitioningPlayers.GetBool() )
			{
				UTIL_Remove( this );
			}

			// remove the restore data also
			engine->ServerCommand( CFmtStr( "kick_transitioning %d;", userID ) );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CTransitioningPlayer::TransitionThink( void )
{
	if ( gpGlobals->curtime >= DirectorTransitionTimeout.GetFloat() )
	{
		if ( !engine->IsUserIDInUse( m_userID ) )
		{
			UTIL_LogPrintf( "UserID %d (%s) has gone away - removing transition record\n", m_userID.Get(), m_playerName.Get() );
			RemoveTransitioningPlayerRecord( m_userID );
			if ( RemoveTransitioningPlayers.GetBool() )
			{
				UTIL_Remove( this );
			}
			return;
		}
	}

	CBasePlayer *player = UTIL_PlayerByUserId( m_userID );
	if ( player )
	{
		if ( RemoveTransitioningPlayers.GetBool() )
		{
			UTIL_Remove( this );
		}
		return;
	}

	SetNextThink( gpGlobals->curtime + TransitionThinkInterval );

	m_loadingProgress = engine->GetLoadingProgressForUserID( m_userID );
}


//--------------------------------------------------------------------------------------------------------
// limit health values sent over the wire
extern void SendProxy_Health( const SendProp *pProp, const void *pStruct, const void *pData, DVariant *pOut, int iElement, int objectID);


//----------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CTransitioningPlayer, DT_TransitioningPlayer)
	SendPropInt( SENDINFO( m_loadingProgress ) ),
	SendPropInt( SENDINFO( m_userID ) ),
	SendPropInt( SENDINFO( m_deaths ) ),
	SendPropInt( SENDINFO( m_score ) ),
	SendPropInt( SENDINFO( m_iHealth ), 10, 0, SendProxy_Health ),
	SendPropInt( SENDINFO( m_healthBuffer ) ),
	SendPropBool( SENDINFO( m_isAlive ) ),
	SendPropBool( SENDINFO( m_isDying ) ),
	SendPropBool( SENDINFO( m_isIncapacitated ) ),
	SendPropBool( SENDINFO( m_isIT ) ),
	SendPropString( SENDINFO( m_playerName ) ),
	SendPropInt( SENDINFO( m_character ) ),
	SendPropBool( SENDINFO( m_hasMolotov ) ),
	SendPropBool( SENDINFO( m_hasGrenade ) ),
	SendPropBool( SENDINFO( m_hasFirstAidKit ) ),
	SendPropBool( SENDINFO( m_hasPainPills ) ),
	SendPropInt( SENDINFO( m_primaryWeaponID ) ),
	SendPropInt( SENDINFO( m_secondaryWeaponID ) ),
END_SEND_TABLE()

BEGIN_DATADESC(CTransitioningPlayer)
	DEFINE_THINKFUNC( TransitionThink ),
END_DATADESC()


#endif // !CLIENT_DLL

//----------------------------------------------------------------------------------------------------
