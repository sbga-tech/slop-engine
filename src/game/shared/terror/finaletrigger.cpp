//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"

#ifdef CLIENT_DLL
	#include <vgui/ilocalize.h>
	#include <vgui_controls/controls.h>
	#include "c_cs_player.h"
#else // !CLIENT_DLL
	#include "terror/terror.h"
	#include "terror/director.h"
	#include "ai_criteria.h"
	#include "terrorfunctorutils.h"
	#include "cs_player.h"
	#include "props.h"
	#include "weapons/terrorweapon.h"
	#include "terrorgamerules.h"
	#include "director_survival.h"
	#include "director_versus.h"
#endif // !CLIENT_DLL

#include "terrorshared.h"

#include "finaletrigger.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#ifdef CLIENT_DLL

//----------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_FinaleTrigger, DT_FinaleTrigger, CFinaleTrigger)
	RecvPropInt( RECVINFO( m_triggerState ) ),
	RecvPropBool( RECVINFO( m_bDisabled ) ),
END_RECV_TABLE()

#else // !CLIENT_DLL


LINK_ENTITY_TO_CLASS( finale_trigger, CFinaleTrigger );
LINK_ENTITY_TO_CLASS( trigger_finale, CFinaleTrigger );

BEGIN_DATADESC( CFinaleTrigger )
	DEFINE_INPUTFUNC( FIELD_VOID, "FinaleEscapeStarted", OnFinaleEscapeStarted ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FinaleEscapeVehicleReadyForSurvivors", OnFinaleEscapeVehicleReadyForSurvivors ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FinaleEscapeForceSurvivorPositions", OnFinaleEscapeForceSurvivorPositions ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FinaleEscapeFinished", OnFinaleEscapeFinished ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FinalePause", OnFinalePause ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FinaleWon", OnFinaleWon ),
	DEFINE_INPUTFUNC( FIELD_VOID, "FinaleLost", OnFinaleLost ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ForceFinaleStart", OnForceFinaleStart ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Enable", InputEnable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "Disable", InputDisable ),
	DEFINE_INPUTFUNC( FIELD_VOID, "ForceTankSpawn", InputGauntletForceTankSpawn ),
	DEFINE_INPUTFUNC( FIELD_VOID, "GauntletStopPanic", InputGauntletStopPanic ),
	DEFINE_INPUTFUNC( FIELD_VOID, "AdvanceFinaleState", InputAdvanceFinaleState ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SacrificeEscapeFailed", InputSacrificeEscapeFailed ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SacrificeEscapeSucceeded", InputSacrificeEscapeSucceeded ),
	DEFINE_INPUTFUNC( FIELD_VOID, "SacrificePlayerBeginsRun", InputSacrificePlayerBeginsRun ),
	DEFINE_OUTPUT( m_OnFinaleEscapeStarted,	"FinaleEscapeStarted" ),
	DEFINE_OUTPUT( m_OnFinaleWon,	"FinaleWon" ),
	DEFINE_OUTPUT( m_OnFinaleLost,	"FinaleLost" ),
	DEFINE_OUTPUT( m_OnFirstUseStart,	"FirstUseStart" ),
	DEFINE_OUTPUT( m_OnUseStart,	"UseStart" ),
	DEFINE_OUTPUT( m_OnFinaleStart,	"FinaleStart" ),
	DEFINE_OUTPUT( m_OnFinalePause, "FinalePause" ),
	DEFINE_OUTPUT( m_OnEscapeVehicleLeaving, "EscapeVehicleLeaving" ),
	DEFINE_KEYFIELD( m_firstUseDelay, FIELD_FLOAT, "FirstUseDelay" ),
	DEFINE_KEYFIELD( m_useDelay, FIELD_FLOAT, "UseDelay" ),
	DEFINE_KEYFIELD( m_bDisabled, FIELD_BOOLEAN, "startdisabled" ),
	DEFINE_KEYFIELD( m_type, FIELD_INTEGER, "type" ),
	DEFINE_KEYFIELD( m_scriptfile, FIELD_STRING, "scriptfile" ),
	DEFINE_KEYFIELD( m_flVersusTravelCompletion, FIELD_FLOAT, "VersusTravelCompletion" ),
	DEFINE_KEYFIELD( m_bIsSacrificeFinale, FIELD_BOOLEAN, "IsSacrificeFinale" ),
	DEFINE_THINKFUNC( FirstUseDelayThink ),
	DEFINE_THINKFUNC( DelayedFinaleStartThink ),
	DEFINE_THINKFUNC( DelayedSurvivalStartThink ),
END_DATADESC()

//----------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CFinaleTrigger, DT_FinaleTrigger)
	SendPropInt( SENDINFO( m_triggerState ) ),
	SendPropBool( SENDINFO( m_bDisabled ) ),
END_SEND_TABLE()

//----------------------------------------------------------------------------------------------------
CFinaleTrigger::CFinaleTrigger() : BaseClass()
{
	m_firstUseDelay = 0.0f;
	m_useDelay = 0.0f;
	m_triggerState = STATE_READY_FOR_FIRST_USE;
	m_type = FT_STANDARD;
	m_flVersusTravelCompletion = 0.2;
	m_bIsSacrificeFinale = false;
}

//----------------------------------------------------------------------------------------------------
int CFinaleTrigger::UpdateTransmitState( void )
{
	// ALWAYS transmit to all clients.
	return SetTransmitState( FL_EDICT_ALWAYS );
}

//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::Spawn( void )
{
	m_escapeStarted = false;
	m_usingPlayer = NULL;

	BaseClass::Spawn();

	SetMoveType( MOVETYPE_NONE );

	char *szModel = (char *)STRING( GetModelName() );
	if (!szModel || !*szModel)
	{
		Warning( "trigger_finale at %.0f %.0f %0.f missing modelname\n", GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z );
		UTIL_Remove( this );
		return;
	}

	PrecacheModel( szModel );
	Precache();
	SetModel( szModel );

	SetSolid( SOLID_VPHYSICS );	// need obb instead of bbox to handle rotated triggers... (I changed this to SOLID_VPHYSICS March 2009 (sjb))
	CollisionProp()->UseTriggerBounds( true, 16.0f );

	m_takedamage = DAMAGE_NO;

	SetMaxHealth( 0 );
	SetHealth( 0 );

	if ( m_firstUseDelay > 0.0f )
	{
		m_triggerState = STATE_READY_FOR_FIRST_USE;
	}
	else
	{
		m_triggerState = STATE_READY_FOR_FINALE_USE;
	}

	SetClassname( "trigger_finale" );

	// Sometimes these get spawned by templates. Let the gamerules know that we've arrived
	if ( CTerrorGameRules::IsVersusMode() )
	{
		TheDirector->GetVersusMode()->OnFinaleTriggerSpawned();
	}

	TheDirector->GetScriptedEventManager()->OnFinaleTriggerSpawned();
}


//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::InputEnable( inputdata_t &inputdata )
{
	m_bDisabled = false;
}


//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::InputDisable( inputdata_t &inputdata )
{
	m_bDisabled = true;
}


//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::InputAdvanceFinaleState( inputdata_t &inputdata )
{
	if ( m_bDisabled )
	{
		// ignore if disabled
		return;
	}

	if ( m_type != FT_CUSTOM )
	{
		// only custom finales can do this
		return;
	}

	if ( !CTerrorGameRules::IsSurvivalMode() && !TheDirector->AreAllSurvivorsInFinaleArea() )
	{
		return;	// can't trigger finale until all survivors are in the finale area
	}

	CTerrorPlayer *player = TheDirector->GetTacticalServices()->GetClosestSurvivor( GetAbsOrigin(), false );
	if ( !player )
	{
		return;
	}

	if ( TheDirector->GetScriptedEventManager()->IsFinale() )
	{
		TheDirector->GetScriptedEventManager()->IncrementCustomFinaleStage();
	}
	else
	{
		StartFinale( player );
	}

}

//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::InputSacrificeEscapeFailed( inputdata_t &inputdata )
{
	TheDirector->GetScriptedEventManager()->OnSacrificeFinaleFailed();
}

//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::InputSacrificeEscapeSucceeded( inputdata_t &inputdata )
{
	CTerrorPlayer *player = ToTerrorPlayer( inputdata.pActivator );
	if ( player )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "player_complete_sacrifice" );
		if ( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}

	TheDirector->GetScriptedEventManager()->OnSacrificeFinaleSucceeded();
}

//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::InputSacrificePlayerBeginsRun( inputdata_t &inputdata )
{
	CTerrorPlayer *player = ToTerrorPlayer( inputdata.pActivator );
	if ( player )
	{
		IGameEvent *event = gameeventmanager->CreateEvent( "player_begin_sacrifice_run" );
		if ( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			gameeventmanager->FireEvent( event );
		}
	}
}

//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	if ( m_bDisabled )
		return;

	CTerrorPlayer *player = ToTerrorPlayer( pActivator );

	if ( !player )
		return;

	if ( player->GetTeamNumber() != TEAM_SURVIVOR )
		return;

	if ( TheDirector->GetScriptedEventManager()->IsFinale() || TheDirector->GetSurvivalMode()->IsSurvivalRoundActive() )
	{
		return; // can't trigger twice in a round
	}

	if ( CTerrorGameRules::IsSurvivalMode() )
	{
		// In survival mode, triggering a finale starts the round
		m_triggerState = STATE_USED;
		m_usingPlayer = player;
		SetThink( &CFinaleTrigger::DelayedSurvivalStartThink );
		SetNextThink( gpGlobals->curtime + m_useDelay );
		m_OnUseStart.FireOutput( pActivator, this );
		return;
	}

	// Passing false to ignore incapped players, so the team can still start the finale if someone is incapped outside the finale area
	SurvivorsInFinaleScan finaleScan( false );
	bool bAllInSafeArea = ForEachSurvivor( finaleScan );

	if ( !bAllInSafeArea )
	{
		// can't trigger finale until all survivors are in the finale area
		IGameEvent * event = gameeventmanager->CreateEvent( "waiting_checkpoint_button_used" );
		if( event )
		{
			event->SetInt( "userid", player->GetUserID() );
			gameeventmanager->FireEvent( event );
		}

		return;
	}

	switch ( m_triggerState )
	{
	case STATE_READY_FOR_FIRST_USE:
		m_triggerState = STATE_DELAY_BETWEEN_USES;
		SetThink( &CFinaleTrigger::FirstUseDelayThink );
		SetNextThink( gpGlobals->curtime + m_firstUseDelay );
		m_OnFirstUseStart.FireOutput( this, this );
		break;

	case STATE_READY_FOR_FINALE_USE:
		m_triggerState = STATE_USED;
		m_usingPlayer = player;
		SetThink( &CFinaleTrigger::DelayedFinaleStartThink );
		SetNextThink( gpGlobals->curtime + m_useDelay );
		m_OnUseStart.FireOutput( pActivator, this );
		break;

	default:
		break;
	}
}

//--------------------------------------------------------------------------------------------------------
void CFinaleTrigger::StartFinale( CTerrorPlayer *player )
{
	if ( !player )
	{
		// Player hit the button then quit.  Don't give the griefer the satisfaction.
		m_triggerState = STATE_READY_FOR_FINALE_USE;
		return;
	}

	m_triggerState = STATE_USED;

	// let the players comment
	char modifiers[256] = "";
	V_strncat( modifiers, "TriggeredBy:", sizeof( modifiers ) );
	V_strncat( modifiers, SurvivorCharacterName( player->GetCharacter() ), sizeof( modifiers ) );
	DispatchResponseToSurvivors dispatcher( "FinaleTriggered", modifiers );
	ForEachTerrorPlayer( dispatcher );

	IGameEvent * event = gameeventmanager->CreateEvent( "finale_radio_start" );
	if( event )
	{
		event->SetInt( "health", m_iHealth );
		gameeventmanager->FireEvent( event );
	}

	TheDirector->OnFinaleStarted( (FinaleType_t)m_type );

	if ( Q_strlen( m_scriptfile.ToCStr() ) > 0 )
	{
		TheDirector->BeginLocalScript( m_scriptfile.ToCStr() );
	}

	m_OnFinaleStart.FireOutput( this, this );
}

//--------------------------------------------------------------------------------------------------------
void CFinaleTrigger::StartSurvival( CTerrorPlayer *player )
{
	m_triggerState = STATE_USED;

	// let the players comment
	char modifiers[256] = "";
	V_strncat( modifiers, "TriggeredBy:", sizeof( modifiers ) );
	V_strncat( modifiers, SurvivorCharacterName( player->GetCharacter() ), sizeof( modifiers ) );
	DispatchResponseToSurvivors dispatcher( "FinaleTriggered", modifiers );
	ForEachTerrorPlayer( dispatcher );

	TheDirector->GetSurvivalMode()->OnSurvivalRoundStarted( CDirectorSurvivalMode::SURVIVAL_TRIGGER_FINALE );

	m_OnFinaleStart.FireOutput( this, this );
}

//--------------------------------------------------------------------------------------------------------
void CFinaleTrigger::FirstUseDelayThink( void )
{
	m_triggerState = STATE_READY_FOR_FINALE_USE;
}


//--------------------------------------------------------------------------------------------------------
void CFinaleTrigger::DelayedFinaleStartThink( void )
{
	StartFinale( m_usingPlayer.Get() );
}

//--------------------------------------------------------------------------------------------------------
void CFinaleTrigger::DelayedSurvivalStartThink( void )
{
	StartSurvival( m_usingPlayer.Get() );
}

//----------------------------------------------------------------------------------------------------
int CFinaleTrigger::OnTakeDamage( const CTakeDamageInfo &info )
{
	return 0;
}

//----------------------------------------------------------------------------------------------------
void CFinaleTrigger::Event_Killed( const CTakeDamageInfo &info )
{
	m_OnFinaleLost.FireOutput(this, this);	// relay this input to our outputs

	BaseClass::Event_Killed( info );
}

//----------------------------------------------------------------------------------------------------
int CFinaleTrigger::DrawDebugTextOverlays( void )
{
	int offset = BaseClass::DrawDebugTextOverlays();

	if (m_debugOverlays & OVERLAY_TEXT_BIT) 
	{
		switch ( m_triggerState )
		{
		case STATE_READY_FOR_FIRST_USE:
			EntityText( offset++, "State: STATE_READY_FOR_FIRST_USE", 0 );
			break;
		case STATE_DELAY_BETWEEN_USES:
			EntityText( offset++, "State: STATE_DELAY_BETWEEN_USES", 0 );
			break;
		case STATE_READY_FOR_FINALE_USE:
			EntityText( offset++, "State: STATE_READY_FOR_FINALE_USE", 0 );
			break;
		case STATE_DELAY_BEFORE_FINALE:
			EntityText( offset++, "State: STATE_DELAY_BEFORE_FINALE", 0 );
			break;
		case STATE_USED:
			EntityText( offset++, "State: STATE_USED", 0 );
			break;
		}
	}

	return offset;
}

#endif // !CLIENT_DLL

//----------------------------------------------------------------------------------------------------
