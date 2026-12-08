//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#ifndef FINALE_TRIGGER_H
#define FINALE_TRIGGER_H
#ifdef _WIN32
#pragma once
#endif

#ifdef CLIENT_DLL
	#include "c_breakableprop.h"
#else // !CLIENT_DLL
	#include "triggers.h"
	#include "director_scriptedevents.h"
	#include "director_challenge.h"
#endif

enum FinaleTriggerState
{
	STATE_READY_FOR_FIRST_USE,
	STATE_DELAY_BETWEEN_USES,
	STATE_READY_FOR_FINALE_USE,
	STATE_DELAY_BEFORE_FINALE,
	STATE_USED,
};

#ifdef CLIENT_DLL

//----------------------------------------------------------------------------------------------------
class C_FinaleTrigger : public C_BreakableProp
{
public:
	DECLARE_CLASS( C_FinaleTrigger, C_BreakableProp );
	DECLARE_CLIENTCLASS();

	virtual bool InSameTeam( C_BaseEntity *other ) { return true; }

	virtual wchar_t *GetUseString( CBaseEntity *pActivator )
	{
		C_BasePlayer *localPlayer = C_BasePlayer::GetLocalPlayer();
		if ( !localPlayer || localPlayer->GetTeamNumber() != TEAM_SURVIVOR || !localPlayer->IsAlive() )
			return L"";

		if ( m_triggerState == STATE_USED )
		{
			return L"";
		}

		// Finale hasn't started
		return UTIL_GetLocalizedKeyString( "+use", "L4D_Use_Radio" );
	}

	virtual bool IsPotentiallyUsable( void ) { return true; }

	virtual int ObjectCaps( void )
	{
		if ( m_bDisabled )
			return BaseClass::ObjectCaps();

		switch ( m_triggerState )
		{
		case STATE_READY_FOR_FIRST_USE:
		case STATE_READY_FOR_FINALE_USE:
			return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_HELPING_HAND;

		default:
			return BaseClass::ObjectCaps();
		}
	}

private:
	bool m_bDisabled;
	int m_triggerState;
};

#else // !CLIENT_DLL

//----------------------------------------------------------------------------------------------------
class VehicleReady
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		player->OnFinaleEscapeVehicleReady();
		return true;
	}
};

//----------------------------------------------------------------------------------------------------
class CFinaleTrigger : public CBreakableProp
{
public:
	DECLARE_CLASS( CFinaleTrigger, CBreakableProp );
	DECLARE_SERVERCLASS();

	CFinaleTrigger();

	virtual void Spawn( void );
	virtual int UpdateTransmitState( void );
	virtual bool OverridePropdata() { return true; }

	virtual int DrawDebugTextOverlays( void );

	virtual int ObjectCaps( void )
	{
		if ( m_bDisabled )
			return BaseClass::ObjectCaps();

		switch ( m_triggerState )
		{
		case STATE_READY_FOR_FIRST_USE:
		case STATE_READY_FOR_FINALE_USE:
			return BaseClass::ObjectCaps() | FCAP_IMPULSE_USE | FCAP_USE_HELPING_HAND;

		default:
			return BaseClass::ObjectCaps();
		}
	}
	virtual void Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value );

	virtual int OnTakeDamage( const CTakeDamageInfo &info );
	virtual void Event_Killed( const CTakeDamageInfo &info );

	void OnFinaleEscapeStarted( inputdata_t &inputdata )
	{
		TheDirector->OnFinaleEscapeStarted();

		// The boss monsters are dead, so bring in the escape vehicle
		m_escapeStarted = true;
		m_OnFinaleEscapeStarted.FireOutput(this, this);	// relay this input to our outputs
	}

	void OnFinaleEscapeVehicleReadyForSurvivors( inputdata_t &inputdata )
	{
		TheDirector->OnFinaleEscapeVehicleReady();

		char modifiers[256] = "";
		const char *originalMapName = TheDirector->GetOriginalMapName();
		V_strncat( modifiers, "ScenarioName:", sizeof( modifiers ) );
		V_strncat( modifiers, originalMapName, sizeof( modifiers ) );
		DispatchResponseToSurvivors dispatcher( "FinalVehicleArrived", modifiers );
		ForEachSurvivor( dispatcher );

		VehicleReady ready;
		ForEachSurvivor( ready );
	}

	// Everyone made it on to the escape vehicle, so lock them in place
	void OnFinaleEscapeForceSurvivorPositions( inputdata_t &inputdata )
	{
		if ( !TheDirector->GetScriptedEventManager()->IsFinale() && !TheDirector->GetChallengeMode()->IsChallengeModeActive() )
			return;

		// inputdata.pCaller holds the CTriggerMultiple in our standard setup,
		// so we can see which survivors boarded the vehicle in which order.
		CUtlVector< CTerrorPlayer * > survivors;

		CBaseTrigger *trigger = dynamic_cast< CBaseTrigger * >( inputdata.pCaller );
		if ( trigger )
		{
			const CUtlVector< EHANDLE > *touching = trigger->GetTouchingEntities();
			for ( int i=0; i<touching->Count(); ++i )
			{
				CTerrorPlayer *player = ToTerrorPlayer( (*touching)[i].Get() );
				if ( player && player->GetTeamNumber() == TEAM_SURVIVOR && player->IsAlive() )
				{
					survivors.AddToTail( player );
				}
			}
		}
		else
		{
			SurvivorCollector team;
			ForEachSurvivor( team );

			survivors = team.m_survivor;
		}

		TheDirector->OnFinaleEscapeForceSurvivorPositions( survivors );

		if ( m_bIsSacrificeFinale )
		{
			TerrorGameRules()->StoreSacrificeEscapees();
		}

		m_OnEscapeVehicleLeaving.FireOutput( this, this );
	}

	void OnFinalePause( inputdata_t &inputdata )
	{
		m_OnFinalePause.FireOutput( this, this );
	}

	void OnFinaleEscapeFinished( inputdata_t &inputdata )
	{
		// The escape vehicle made it away.
		TheDirector->OnFinaleEscapeFinished();
	}

	void OnFinaleWon( inputdata_t &inputdata )
	{
		m_OnFinaleWon.FireOutput(this, this);	// relay this input to our outputs
	}

	void OnFinaleLost( inputdata_t &inputdata )
	{
		m_OnFinaleLost.FireOutput(this, this);	// relay this input to our outputs
	}

	void OnForceFinaleStart( inputdata_t &inputdata )
	{
		if ( TheDirector->GetScriptedEventManager()->IsFinale() )
		{
			return; // can't trigger the finale twice in a round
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

		StartFinale( player );
	}

	void InputGauntletForceTankSpawn( inputdata_t &inputdata )
	{
		if ( !TheDirector->GetScriptedEventManager()->IsGauntletFinale() )
		{
			return;
		}

		TheDirector->SetForceTankSpawn( true );
	}

	void InputGauntletStopPanic( inputdata_t &inputdata )
	{
		if ( !TheDirector->GetScriptedEventManager()->IsGauntletFinale() )
		{
			return;
		}

		TheDirector->GetScriptedEventManager()->OnFinaleGauntletStopPanic();
	}

	void InputAdvanceFinaleState( inputdata_t &inputdata );

	FinaleType_t GetFinaleType( void ) const 
	{
		return (FinaleType_t)m_type;
	}

	float GetVersusTravelCompletion( void ) const
	{
		return m_flVersusTravelCompletion;
	}

	bool IsSacrificeFinale( void ) const
	{
		return m_bIsSacrificeFinale;
	}

	void InputEnable( inputdata_t &inputdata );
	void InputDisable( inputdata_t &inputdata );
	void InputSacrificeEscapeFailed( inputdata_t &inputdata );
	void InputSacrificeEscapeSucceeded( inputdata_t &inputdata );
	void InputSacrificePlayerBeginsRun( inputdata_t &inputdata );

	DECLARE_DATADESC();

private:
	COutputEvent m_OnFinaleEscapeStarted;	// Fired when the survivors have defeated the last finale wave and the rescue vehicle starts it's journey to them
	COutputEvent m_OnFinaleWon;
	COutputEvent m_OnFinaleLost;
	COutputEvent m_OnFirstUseStart;
	COutputEvent m_OnUseStart;
	COutputEvent m_OnFinaleStart;
	COutputEvent m_OnFinalePause;
	COutputEvent m_OnEscapeVehicleLeaving;

	bool m_escapeStarted;

	string_t m_scriptfile;

	float m_firstUseDelay;
	float m_useDelay;
	CNetworkVar( bool, m_bDisabled );

	CNetworkVar( FinaleTriggerState, m_triggerState );

	int m_type;

	float m_flVersusTravelCompletion;
	bool m_bIsSacrificeFinale;

	void StartFinale( CTerrorPlayer *player );

	void FirstUseDelayThink( void );
	void DelayedFinaleStartThink( void );
	CHandle< CTerrorPlayer > m_usingPlayer;

	// In survival mode, triggering a finale starts the round
	void StartSurvival( CTerrorPlayer *player );
	void DelayedSurvivalStartThink( void );
};

#endif // GAME_DLL

#endif // FINALE_TRIGGER_H