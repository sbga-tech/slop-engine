// Changelevel.cpp
// Handles saving/restoring non-player data across changelevel transitions
// Author: Matthew D. Campbell, Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "namedpoints.h"
#include "cs_player.h"
#include "cs_gamerules.h"
#include "weapon_csbase.h"
#include "bot_util.h"
#include "zombiemanager.h"
#include "terrornav.h"
#include "checkpoint.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "doors.h"
#include "itemweaponspawn.h"
#include "changelevel.h"
#include "weapons/terrorgun.h"
#include "weapons/terrormeleeweapon.h"
#include "functorutils.h"
#include "terrorfunctorutils.h"
#include "weapons/firstaidkit.h"
#include "fmtstr.h"
#include "terrorpanels.h"
#include "terrorgamerules.h"
#include "props.h"
#include "rumble_shared.h"
#include "director_challenge.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar ChangeLevelPauseInterval("changelevel_pause_interval", "8", FCVAR_CHEAT);
ConVar ChangeLevelInhibit("changelevel_inhibit", "0", FCVAR_CHEAT);
extern ConVar AllowAllBotGame;

#define SF_CHANGELEVEL_NOTOUCH		0x0002
#define SF_CHANGELEVEL_CHAPTER		0x0004

#define DEBUG_ENTITY_TRANSITION 1

#ifdef DEBUG_ENTITY_TRANSITION
#define EntityTransitionColor Color( 0, 255, 192, 255 )
#endif


//--------------------------------------------------------------------------------------------------------
static char s_landmarkName[MAX_MAP_NAME] = "";
static Vector s_landmarkPosition( 0, 0, 0 );
static Vector s_transitionedLandmarkPosition( 0, 0, 0 );


//--------------------------------------------------------------------------------------------------------
const char *GetTransitionedLandmarkName( void )
{
	return s_landmarkName;
}


//--------------------------------------------------------------------------------------------------------
void SetTransitionedLandmark( const char *landmarkName, const Vector &landmarkPosition )
{
	V_strncpy( s_landmarkName, landmarkName, sizeof( s_landmarkName ) );
	s_landmarkPosition = landmarkPosition;
}



//--------------------------------------------------------------------------------------------------------
Vector GetTransitionedLandmarkOffset( void )
{
	Vector newPosition( vec3_origin );
	CBaseEntity *landmark = gEntList.FindEntityByName( NULL, s_landmarkName, NULL );
	if ( landmark )
	{
		newPosition = landmark->GetAbsOrigin();
		s_transitionedLandmarkPosition = newPosition;
	}

	return newPosition - s_landmarkPosition;
}

//--------------------------------------------------------------------------------------------------------
// HACKHACK: The fourth map of the coldstream campaign is rotated exactly 180 degrees from the previous map.
// This means that all transitioned entities (saferoom items and characters) end up outside the map because
// they are placed relative to the landmark's position, not orientation. Rotating the map would require 
// rebuilding the entire nav mesh, so this hack is much safer.
//--------------------------------------------------------------------------------------------------------
void HackRotateAroundLandmark( Vector &vec, QAngle &ang )
{
	if ( FStrEq( s_landmarkName, "coldstream3_coldstream4" ) )
	{
		Vector offset = vec - s_transitionedLandmarkPosition;
		offset.x *= -1;
		offset.y *= -1;
		vec = s_transitionedLandmarkPosition + offset;
		ang += QAngle( 0, 180, 0 );
	}
}


//--------------------------------------------------------------------------------------------------------
void ClearTransitionedLandmarkName( void )
{
	s_landmarkName[0] = '\0';
	s_landmarkPosition.Init();
}


//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( info_changelevel, InfoChangelevel );
LINK_ENTITY_TO_CLASS( trigger_changelevel, InfoChangelevel );


//--------------------------------------------------------------------------------------------------------
// Global Savedata for changelevel trigger
BEGIN_DATADESC( InfoChangelevel )

	DEFINE_AUTO_ARRAY( m_mapName, FIELD_CHARACTER ),
	DEFINE_AUTO_ARRAY( m_landmarkName, FIELD_CHARACTER ),
	//	DEFINE_FIELD( m_isActivated, FIELD_BOOLEAN ),

	// Function Pointers
	DEFINE_FUNCTION( TouchChangeLevel ),
	DEFINE_INPUTFUNC( FIELD_VOID, "CheckpointDoorOpened", OnCheckpointDoorOpened ),
	DEFINE_INPUTFUNC( FIELD_VOID, "CheckpointDoorClosed", OnCheckpointDoorClosed ),

	DEFINE_THINKFUNC( ChangelevelThink ),
	DEFINE_THINKFUNC( ChangeLevelSpeechDelay ),
	DEFINE_THINKFUNC( ChangeLevelNow ),

END_DATADESC()


//--------------------------------------------------------------------------------------------------------
/**
 * Read parameters from the map
 */
bool InfoChangelevel::KeyValue( const char *szKeyName, const char *szValue )
{
	if (FStrEq(szKeyName, "map"))
	{
		if (strlen(szValue) >= MAX_MAP_NAME)
		{
			Warning( "Map name '%s' too long (%d chars)\n", szValue, MAX_MAP_NAME );
			Assert(0);
		}
		Q_strncpy(m_mapName, szValue, sizeof(m_mapName));
	}
	else if (FStrEq(szKeyName, "landmark"))
	{
		if (strlen(szValue) >= MAX_MAP_NAME)
		{
			Warning( "Landmark name '%s' too long (%d chars)\n", szValue, MAX_MAP_NAME );
			Assert(0);
		}

		Q_strncpy(m_landmarkName, szValue, sizeof( m_landmarkName ));
	}
	else
	{
		return BaseClass::KeyValue( szKeyName, szValue );
	}

	return true;
}


//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::Spawn( void )
{
	if ( FStrEq( m_mapName, "" ) )
	{
		Msg( "an info_changelevel doesn't have a map\n" );
		UTIL_Remove( this );
		return;
	}

	if ( FStrEq( m_mapName, STRING( gpGlobals->mapname ) ) )
	{
		Msg( "an info_changelevel points to the current map\n" );
		UTIL_Remove( this );
		return;
	}

	if ( FStrEq( m_landmarkName, "" ) )
	{
		Msg( "info_changelevel to %s doesn't have a landmark\n", m_mapName );
		UTIL_Remove( this );
		return;
	}

	SetClassname( "info_changelevel" );

	InitTrigger();

#ifdef _DEMO
	m_demoEndTimer.Invalidate();
#endif

	if ( !HasSpawnFlags(SF_CHANGELEVEL_NOTOUCH) )
	{
		SetTouch( &InfoChangelevel::TouchChangeLevel );
		AddSpawnFlags( SF_TRIGGER_ALLOW_CLIENTS );
		AddSpawnFlags( SF_TRIGGER_ALLOW_ALL );

		SetThink( &InfoChangelevel::ChangelevelThink );
		SetNextThink( gpGlobals->curtime + 10.0f + (entindex() % 10) * 0.1f);	// delay thinking for a bit, and randomize when triggers will think
	}
	else
	{
		UTIL_Remove( this );
	}
}


//--------------------------------------------------------------------------------------------------------
bool InfoChangelevel::IsValidChangelevel( void ) const
{
	if ( FStrEq( m_mapName, "" ) )
		return false;

	if ( FStrEq( m_mapName, STRING( gpGlobals->mapname ) ) )
		return false;

	if ( FStrEq( m_landmarkName, "" ) )
		return false;

	return true;
}


//--------------------------------------------------------------------------------------------------------
// Purpose: Draw any debug text overlays
// Output : Current text offset from the top
//-----------------------------------------------------------------------------
int InfoChangelevel::DrawDebugTextOverlays(void) 
{
	int line = BaseClass::DrawDebugTextOverlays();

	if (m_debugOverlays & OVERLAY_TEXT_BIT) 
	{
		const CUtlVector< EHANDLE > *touchingEntities = GetTouchingEntities();
		if ( touchingEntities )
		{
			CFmtStrN<128> str;

			for ( int i=0; i<touchingEntities->Count(); ++i )
			{
				CBaseEntity *touchingEntity = (*touchingEntities)[i].Get();
				if ( touchingEntity )
				{
					EntityText( line++, str.sprintf( "Touching: %d(%s)\n", touchingEntity->entindex(), touchingEntity->GetDebugName() ), 0, 0, 255, 64 );
				}
			}
		}
	}

	return line;
}


//--------------------------------------------------------------------------------------------------------
class InfoChangelevelPlayerCollector
{
public:
	InfoChangelevelPlayerCollector( InfoChangelevel *trigger )
	{
		m_trigger = trigger;
		m_isZombieInside = false;
		m_isSurvivorOutside = false;
		m_isSurvivorInside = false;
	}

	bool operator()( CBaseCombatCharacter *actor )
	{
		if ( !actor->IsAlive() )
		{
			return true;
		}

		CTerrorPlayer *player = ToTerrorPlayer( actor );

		if ( player && player->IsGhost() )
		{
			return true;
		}

		switch ( actor->GetTeamNumber() )
		{
		case TEAM_SURVIVOR:
			if ( !player )
			{
				return true;
			}

			if ( m_trigger->IsTouching( actor ) && actor->GetMoveType() != MOVETYPE_NOCLIP &&
				actor->GetLastKnownArea() &&
				static_cast< TerrorNavArea * >(actor->GetLastKnownArea())->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				// Add to the list of people inside
				m_insideSurvivors.AddToTail( player );

				// never allow a successful transition unless at least one human is inside (or all bot team)
				if ( TheDirector->IsAllBotSurvivorTeam() || !player->IsBot() )
				{
					m_isSurvivorInside = true;
					return true;
				}
			}
			else
			{
				m_outsideSurvivors.AddToTail( player );
				m_isSurvivorOutside = true;
				return true;
			}
			break;

		case TEAM_ZOMBIE:
			if ( m_trigger->IsTouching( actor ) &&
				actor->GetLastKnownArea() &&
				static_cast< TerrorNavArea * >(actor->GetLastKnownArea())->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				m_isZombieInside = true;
				return true;
			}
			break;
		}

		return true;
	}

	CUtlVector< CTerrorPlayer * > m_insideSurvivors;
	CUtlVector< CTerrorPlayer * > m_outsideSurvivors;

	bool m_isZombieInside;
	bool m_isSurvivorOutside;
	bool m_isSurvivorInside;
	InfoChangelevel *m_trigger;
};


//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::ChangelevelThink( void )
{
	SetNextThink( gpGlobals->curtime + 1.0f );

	InfoChangelevelPlayerCollector touchingActors( this );
	ForEachActor( touchingActors );

	UpdateChangelevel( &touchingActors );
}


//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::UpdateChangelevel( InfoChangelevelPlayerCollector *touchingActors )
{
	// make sure survivors are inside, and zombies are outside
	if ( touchingActors->m_isSurvivorInside && !touchingActors->m_isZombieInside )
	{
		// make sure doors touching the checkpoint are closed
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( WorldSpaceCenter() );
		if ( checkpoint )
		{
			m_isDoorOpen = !checkpoint->AreAllDoorsClosed();

			if ( !m_vocalizeTimer.HasStarted() )
			{
				m_vocalizeTimer.Start( 3.0f );
			}
			else
			{
				if ( m_vocalizeTimer.IsElapsed() )
				{
					if ( touchingActors->m_insideSurvivors.Count() )
					{
						int index = RandomInt( 0, touchingActors->m_insideSurvivors.Count() - 1 );
						CTerrorPlayer *survivor = touchingActors->m_insideSurvivors[index];
						if ( !survivor->IsSpeaking() )
						{
							if ( touchingActors->m_isSurvivorOutside )
							{
								// Get the closest survivor to the checkpoint
								int targetIndex = 0;
								double subjectDistance = DBL_MAX;
								for ( int i = 0; i < touchingActors->m_outsideSurvivors.Count(); ++i )
								{
									CTerrorPlayer *outside = touchingActors->m_outsideSurvivors[i];
									double distSquared = (outside->GetAbsOrigin() - survivor->GetAbsOrigin()).LengthSqr();
									if ( distSquared < subjectDistance )
									{
										subjectDistance = distSquared;
										targetIndex = i;
									}
								}

								CTerrorPlayer *pSubject = touchingActors->m_outsideSurvivors[targetIndex];
								const char *pModifiers = UTIL_VarArgs( "Subject:%s,Distance:%g", SurvivorCharacterName( pSubject->GetCharacter() ), sqrt( subjectDistance ) );
								survivor->SpeakIfAllowed( "PlayerGetInsideCheckPoint", SPEECH_PRIORITY_NORMAL, pModifiers );
							}
							else if ( m_isDoorOpen )
							{
								survivor->SpeakIfAllowed( "PlayerLockTheDoorCheckPoint", SPEECH_PRIORITY_NORMAL );
							}
						}
					}

					m_vocalizeTimer.Start( RandomInt( 5, 8 ) );
				}
			}

			if ( m_isDoorOpen )
			{
				return;
			}

			if ( !touchingActors->m_isSurvivorOutside )
			{
#ifdef _DEMO
				if ( !CTerrorGameRules::GetMissionNextMap() )
				{
					if ( m_demoEndTimer.HasStarted() == false )
					{
						m_demoEndTimer.Start( 20.0f );

						MissionWon won;
						ForEachTerrorPlayer( won );

						CReliableBroadcastRecipientFilter players;
						UserMessageBegin( players, "StatsCrawlMsg" );
						MessageEnd();
					}
					else if ( m_demoEndTimer.IsElapsed() )
					{
						StartChangeLevel( checkpoint );
					}
					return;
				}
#endif
				if ( !TheDirector->GetChallengeMode()->IsTransitionAllowed() )
					return;

				StartChangeLevel( checkpoint );
				return;
			}
		}
	}

	if ( touchingActors->m_insideSurvivors.Count() )
	{
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( WorldSpaceCenter() );
		if ( checkpoint )
		{
			m_isDoorOpen = !checkpoint->AreAllDoorsClosed();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::OnCheckpointDoorOpened( inputdata_t &inputdata )
{
	m_isDoorOpen = true;

	InfoChangelevelPlayerCollector touchingActors( this );
	ForEachSurvivor( touchingActors );	// only care about survivors here
}


//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::OnCheckpointDoorClosed( inputdata_t &inputdata )
{
	InfoChangelevelPlayerCollector touchingActors( this );
	ForEachActor( touchingActors );

	UpdateChangelevel( &touchingActors );

	if ( !m_isActivated )
	{
		if ( touchingActors.m_isSurvivorInside && touchingActors.m_isSurvivorOutside )
		{
			// someone closed the door on a friend.  someone should say something.
			int speakingIndex = RandomInt( 0, touchingActors.m_insideSurvivors.Count() - 1 );
			int targetIndex = RandomInt( 0, touchingActors.m_outsideSurvivors.Count() - 1 );

			CTerrorPlayer *inside = touchingActors.m_insideSurvivors[speakingIndex];
			CTerrorPlayer *outside = touchingActors.m_outsideSurvivors[targetIndex];

			CFmtStr modifiers( "Subject:%s", SurvivorCharacterName( outside->GetCharacter() ) );
			inside->SpeakIfAllowed( "PlayerOutsideCheckpoint", SPEECH_PRIORITY_UNINTERRUPTABLE, modifiers.Access() );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::Activate( void )
{
	BaseClass::Activate();

	// Level transitions will bust if they are in solid
	CBaseEntity *landmark = gEntList.FindEntityByName( NULL, m_landmarkName, NULL );
	if ( landmark )
	{
		int clusterIndex = engine->GetClusterForOrigin( landmark->GetAbsOrigin() );
		if ( clusterIndex < 0 )
		{
			Warning( "info_changelevel to map %s has a landmark embedded in solid!\n"
				"This will break level transitions!\n", m_mapName ); 
		}
	}

	m_isActivated = false;
}


//--------------------------------------------------------------------------------------------------------
class TransitionResponse
{
public:
	TransitionResponse()
	{
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			player->SpeakIfAllowed( "PlayerTransition", SPEECH_PRIORITY_UNINTERRUPTABLE );
		}

		return true;
	}
};


//--------------------------------------------------------------------------------------------------------
class SpeechDelay
{
	float m_speechDelay;
public:
	SpeechDelay()
	{
		m_speechDelay = 0.0f;
	}

	bool operator()( CTerrorPlayer *player )
	{
		if ( player->IsAlive() && player->GetTeamNumber() == TEAM_SURVIVOR )
		{
			m_speechDelay = MAX( m_speechDelay, player->GetVocalizeDuration() );
		}

		return true;
	}

	float GetSpeechDelay( void ) const
	{
		return m_speechDelay;
	}
};


//--------------------------------------------------------------------------------------------------------
class KillBurningPZs
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		if ( player->GetTeamNumber() == TEAM_ZOMBIE && player->IsAlive() && player->IsOnFire() )
		{
			player->TakeDamage( CTakeDamageInfo( player, player, player->GetMaxHealth(), DMG_BURN ) );
		}

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class PlayTransitionMusic
{
public:
	bool operator()( CTerrorPlayer *player )
	{
		if ( player->GetTeamNumber() == TEAM_SURVIVOR && player->IsAlive())
		{
			player->GetMusic()->OnEnterCheckpoint();
		}

		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
class ChangelevelFreeze
{
public:
	bool operator()( CBasePlayer *player )
	{
		player->AddFlag( FL_FROZEN | FL_GODMODE );
		player->RumbleEffect( RUMBLE_STOP_ALL, 0, RUMBLE_FLAGS_NONE ); // We don't want looping things to keep going through this
		return true;
	}

	bool operator()( CBaseCombatCharacter *character )
	{
		character->AddFlag( FL_FROZEN );
		return true;
	}
};

//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::StartChangeLevel( const Checkpoint *checkpoint )
{
	Assert(!FStrEq(m_mapName, ""));

	if ( ChangeLevelInhibit.GetBool() )
	{
		Msg( "Would change level, but not going to!\n" );
		return;
	}

	if ( nav_edit.GetBool() )
		return;

	if ( m_isActivated )
		return;

	// prevent race conditions...
	m_isActivated = true;

	Q_strncpy( s_landmarkName, m_landmarkName, sizeof( s_landmarkName ) );
	CBaseEntity *landmark = gEntList.FindEntityByName( NULL, s_landmarkName, NULL );
	if ( landmark )
	{
		s_landmarkPosition = landmark->GetAbsOrigin();
	}
	else
	{
		s_landmarkPosition.Init();
	}

	if ( FStrEq( m_landmarkName, "." ) )
	{
		const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( WorldSpaceCenter() );
		if ( checkpoint )
		{
			checkpoint->RespawnSurvivors();
		}
		return;
	}

	// Prevent new spawns
	TheZombieManager->OnChangelevelStart();

	// Lock the doors (and hope they don't have blasters?)
	if ( checkpoint )
	{
		checkpoint->LockAllDoors();
	}

	// Kill any burning PZs
	KillBurningPZs killBurningPZs;
	ForEachTerrorPlayer( killBurningPZs );

	if ( !CTerrorGameRules::HasPlayerControlledZombies() )
	{
		SaveEntities();
	}

	// emit event
	IGameEvent *event = gameeventmanager->CreateEvent( "map_transition" );
	if ( event )
	{
		gameeventmanager->FireEvent( event );
	}

	if ( TheDirector->SurvivorsCanLevelChange() )
	{
		TheDirector->OnBeginTransition( true );
		g_pGameRules->OnBeginChangeLevel( m_mapName );
	}

	TransitionResponse transitionSpeech;
	ForEachSurvivor( transitionSpeech );

	PlayTransitionMusic transitionMusic;
	ForEachSurvivor( transitionMusic );

	ChangelevelFreeze freeze;
	ForEachActor( freeze );

#ifdef TERROR
	// This wasn't being fired! (sjb)
	m_OnChangeLevel.FireOutput(this, this);
#endif

	SetThink( &InfoChangelevel::ChangeLevelSpeechDelay );
	SetNextThink( gpGlobals->curtime + 0.5f );
}


//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::ChangeLevelSpeechDelay( void )
{
	SpeechDelay transitionSpeech;
	ForEachSurvivor( transitionSpeech );

	SetThink( &InfoChangelevel::ChangeLevelNow );

	//float delay = 1.0f + transitionSpeech.GetSpeechDelay();
	//delay = min( delay, 10.0f );
	// Morasky TEST
	// Should actually be getting duration from the audio file?
	float delay = ChangeLevelPauseInterval.GetFloat();
	SetNextThink( gpGlobals->curtime + delay );
}

//--------------------------------------------------------------------------------------------------------
void InfoChangelevel::ChangeLevelNow( void )
{
	// If we're in Versus mode, we may need to swap teams now instead of moving to the next map.
	if ( TheDirector->SurvivorsCanLevelChange() )
	{
		TheDirector->DirectorChangelevel( m_mapName, NULL );
	}
}


//--------------------------------------------------------------------------------------------------------
/**
 * Empty touch callback, so CBaseTrigger can track our touchers
 */
void InfoChangelevel::TouchChangeLevel( CBaseEntity *pOther )
{
}


//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
bool InfoChangelevel::IsEntitySaveable( CBaseEntity *pEntity )
{
	int caps = pEntity->ObjectCaps();
	if ( caps & FCAP_DONT_SAVE )
	{
		return false;
	}

	if ( pEntity->IsPlayer() || pEntity->GetRootMoveParent()->IsPlayer() )
	{
		return false;	// ignore players and their weapons - they need to be fixed up another way.
	}

	if ( caps & FCAP_ACROSS_TRANSITION )
	{
		return true;
	}
	if ( pEntity->m_iGlobalname != NULL_STRING && !pEntity->IsDormant() )
	{
		return true;
	}

	CBaseBackpackItem *pBackpackItem = dynamic_cast< CBaseBackpackItem * >(pEntity);
	if ( pBackpackItem )
	{
		if ( pBackpackItem->IsPerformingAction() )
		{
			return false;	// don't bring across first aid kits that are healing players - they'll be "finished" by the player before the transition...
		}
	}

	return false;
}


//--------------------------------------------------------------------------------------------------------
class SavedEntity
{
public:
	SavedEntity( KeyValues *data )
	{
		MEM_ALLOC_CREDIT();
		m_data = data->MakeCopy();
	}

	SavedEntity( CBaseEntity *entity )
	{
		MEM_ALLOC_CREDIT();
		m_data = new KeyValues( "item" );

		SetString( "classname", entity->GetClassname() );
		SetVector( "pos", entity->GetAbsOrigin() );
		SetQAngle( "angles", entity->GetAbsAngles() );
		SetVector( "vel", entity->GetAbsVelocity() );
	}

	virtual ~SavedEntity()
	{
		m_data->deleteThis();
	}

	SavedEntity( const SavedEntity &other )
	{
		MEM_ALLOC_CREDIT();
		m_data = other.m_data->MakeCopy();
	}

	virtual void PreSpawn( CBaseEntity *entity )
	{
		MEM_ALLOC_CREDIT();
		entity->SetAbsOrigin( GetVector( "pos" ) );
		entity->SetAbsAngles( GetQAngle( "angles" ) );
		entity->SetAbsVelocity( GetVector( "vel" ) );
	}

	virtual void PostSpawn( CBaseEntity *entity )
	{
	}

	void Recreate( void )
	{
		MEM_ALLOC_CREDIT();
		Vector mapDelta = GetTransitionedLandmarkOffset();
		Vector pos = GetVector( "pos" );
		QAngle ang = GetQAngle( "angles" );
		pos += mapDelta;

		if ( !GetBool( "positionFixedUp" ) )
		{
			HackRotateAroundLandmark( pos, ang );
			SetQAngle( "angles", ang );
			SetBool( "positionFixedUp", true );
		}
		SetVector( "pos", pos );

#ifdef DEBUG_ENTITY_TRANSITION
		ConColorMsg( EntityTransitionColor, "Recreating %s at %.0f, %.0f, %.0f\n", GetString( "classname" ), pos.x, pos.y, pos.z );
#endif // DEBUG_ENTITY_TRANSITION
		CBaseEntity *entity = CreateEntityByName( GetString( "classname" ) );

		PreSpawn( entity );
		DispatchSpawn( entity );
		PostSpawn( entity );
	}

	KeyValues *GetData( void ) const
	{
		return m_data;
	}

protected:
	KeyValues *m_data;

	//--------------------------------------------------------------------------------------------------------
	void SetBool( const char *keyName, bool value )
	{
		MEM_ALLOC_CREDIT();
		m_data->SetInt( keyName, value );
	}

	//--------------------------------------------------------------------------------------------------------
	bool GetBool( const char *keyName, bool defaultValue = false ) const
	{
		MEM_ALLOC_CREDIT();
		return m_data->GetInt( keyName, defaultValue ) != 0;
	}

	//--------------------------------------------------------------------------------------------------------
	void SetInt( const char *keyName, int value )
	{
		MEM_ALLOC_CREDIT();
		m_data->SetInt( keyName, value );
	}

	//--------------------------------------------------------------------------------------------------------
	int GetInt( const char *keyName, int defaultValue = 0 ) const
	{
		MEM_ALLOC_CREDIT();
		return m_data->GetInt( keyName, defaultValue );
	}

	//--------------------------------------------------------------------------------------------------------
	void SetVector( const char *keyName, const Vector &value )
	{
		MEM_ALLOC_CREDIT();
		m_data->SetString( keyName, UTIL_VarArgs( "%f %f %f", value.x, value.y, value.z ) );
	}

	//--------------------------------------------------------------------------------------------------------
	Vector GetVector( const char *keyName, const Vector &defaultValue = vec3_origin ) const
	{
		MEM_ALLOC_CREDIT();
		const char *str = GetString( keyName );
		Vector value( defaultValue );

		sscanf( str, "%f %f %f", &value.x, &value.y, &value.z );
		return value;
	}

	//--------------------------------------------------------------------------------------------------------
	void SetQAngle( const char *keyName, const QAngle &value )
	{
		MEM_ALLOC_CREDIT();
		m_data->SetString( keyName, UTIL_VarArgs( "%f %f %f", value.x, value.y, value.z ) );
	}

	//--------------------------------------------------------------------------------------------------------
	QAngle GetQAngle( const char *keyName, const QAngle &defaultValue = vec3_angle ) const
	{
		MEM_ALLOC_CREDIT();
		const char *str = GetString( keyName );
		QAngle value( defaultValue );

		sscanf( str, "%f %f %f", &value.x, &value.y, &value.z );
		return value;
	}

	//--------------------------------------------------------------------------------------------------------
	void SetString( const char *keyName, const char *value )
	{
		MEM_ALLOC_CREDIT();
		m_data->SetString( keyName, value );
	}

	//--------------------------------------------------------------------------------------------------------
	const char *GetString( const char *keyName, const char *defaultValue = "" ) const
	{
		MEM_ALLOC_CREDIT();
		return m_data->GetString( keyName, defaultValue );
	}
};


//--------------------------------------------------------------------------------------------------------
class SavedWeaponSpawn : public SavedEntity
{
public:
	SavedWeaponSpawn( KeyValues *data ) : SavedEntity( data )
	{
	}

	SavedWeaponSpawn( CWeaponSpawn *weaponSpawn ) : SavedEntity( weaponSpawn )
	{
		MEM_ALLOC_CREDIT();
#ifdef DEBUG_ENTITY_TRANSITION
		ConColorMsg( EntityTransitionColor, "Saving %s at %.0f, %.0f, %.0f (model %s)\n",
			weaponSpawn->GetClassname(),
			weaponSpawn->GetAbsOrigin().x,
			weaponSpawn->GetAbsOrigin().y,
			weaponSpawn->GetAbsOrigin().z,
			STRING( weaponSpawn->GetModelName() ) );
#endif // DEBUG_ENTITY_TRANSITION
		SetInt( "itemCount", weaponSpawn->m_itemCount );
		SetBool( "shadow", !weaponSpawn->IsEffectActive( EF_NOSHADOW ) );
		SetString( "model", STRING( weaponSpawn->GetModelName() ) );
		SetInt( "weaponID", weaponSpawn->GetWeaponID() );
	}

	virtual void PreSpawn( CBaseEntity *entity )
	{
		SavedEntity::PreSpawn( entity );

		MEM_ALLOC_CREDIT();
		CWeaponSpawn *weaponSpawn = dynamic_cast< CWeaponSpawn * >(entity);
		if ( !weaponSpawn )
		{
#ifdef DEBUG_ENTITY_TRANSITION
			Vector pos( GetVector( "pos" ) );
			ConColorMsg( EntityTransitionColor, "Removing bad weapon spawn %s at %.0f, %.0f, %.0f\n", GetString( "classname" ), pos.x, pos.y, pos.z );
#endif // DEBUG_ENTITY_TRANSITION
			UTIL_Remove( entity );
			return;
		}

		weaponSpawn->m_itemCount = GetInt( "itemCount" );
		weaponSpawn->SetModelName( AllocPooledString( GetString( "model" ) ) );
		weaponSpawn->SetWeaponID( (CSWeaponID)GetInt( "weaponID" ) );
	}

	virtual void PostSpawn( CBaseEntity *entity )
	{
		SavedEntity::PostSpawn( entity );

		if ( !GetBool( "shadow" ) )
		{
			entity->AddEffects( EF_NOSHADOW );
		}
	}

	void PrecacheModel( void )
	{
		CBaseEntity::PrecacheModel( GetString( "model" ) );
	}
};

class SavedMeleeWeaponSpawn : public SavedWeaponSpawn
{
public:
	SavedMeleeWeaponSpawn( CWeaponMeleeSpawn *weaponSpawn ) : SavedWeaponSpawn( weaponSpawn )
	{
		MEM_ALLOC_CREDIT();
		SetInt( "melee_weapon", weaponSpawn->GetMeleeWeaponInfoHandle() );
	}

	virtual void PreSpawn( CBaseEntity *entity )
	{
		SavedEntity::PreSpawn( entity );

		MELEE_WEAPON_INFO_HANDLE hInfo = (MELEE_WEAPON_INFO_HANDLE)GetInt( "melee_weapon" );

		CWeaponMeleeSpawn *pMelee = dynamic_cast< CWeaponMeleeSpawn * >( entity );
		if ( pMelee && hInfo != g_MeleeWeaponInfoStore.GetInvalidHandle() )
		{
			pMelee->SetMeleeWeaponInfoHandle( hInfo );
		}
	}
};

static CUtlVector< SavedWeaponSpawn * > g_SavedWeaponSpawns;


//--------------------------------------------------------------------------------------------------------
class SavedWeapon : public SavedEntity
{
public:
	SavedWeapon( KeyValues *data ) : SavedEntity( data )
	{
	}

	SavedWeapon( CWeaponCSBase *weapon ) : SavedEntity( weapon )
	{
		MEM_ALLOC_CREDIT();
#ifdef DEBUG_ENTITY_TRANSITION
		ConColorMsg( EntityTransitionColor, "Saving %s at %.0f, %.0f, %.0f\n",
			weapon->GetClassname(),
			weapon->GetAbsOrigin().x,
			weapon->GetAbsOrigin().y,
			weapon->GetAbsOrigin().z );
#endif // DEBUG_ENTITY_TRANSITION

		SetInt( "currentMagazine", weapon->Clip1() );
		SetInt( "extraAmmo", weapon->GetExtraAmmoCount() );
	}

	virtual void PostSpawn( CBaseEntity *entity )
	{
		SavedEntity::PostSpawn( entity );

		CWeaponCSBase *weapon = dynamic_cast< CWeaponCSBase * >(entity);
		if ( !weapon )
		{
#ifdef DEBUG_ENTITY_TRANSITION
			Vector pos( GetVector( "pos" ) );
			ConColorMsg( EntityTransitionColor, "Removing bad weapon %s at %.0f, %.0f, %.0f\n", GetString( "classname" ), pos.x, pos.y, pos.z );
#endif // DEBUG_ENTITY_TRANSITION
			UTIL_Remove( entity );
			return;
		}

		weapon->m_iClip1 = GetInt( "currentMagazine" );
		weapon->SetExtraAmmoCount( GetInt( "extraAmmo" ) );
	}
};

static CUtlVector< SavedWeapon * > g_SavedWeapons;

class SavedPropPhysics : public SavedEntity
{
public:
	SavedPropPhysics( CPhysicsProp *pProp ) : SavedEntity( pProp )
	{
		MEM_ALLOC_CREDIT();
		SetString( "model", STRING( pProp->GetModelName() ) );
	}

	virtual void PreSpawn( CBaseEntity *entity )
	{
		SavedEntity::PreSpawn( entity );

#ifdef DEBUG_ENTITY_TRANSITION
		ConColorMsg( EntityTransitionColor, "Restoring prop_physics with model %s\n", GetString( "model" ) );
#endif // DEBUG_ENTITY_TRANSITION

		entity->SetModelName( AllocPooledString( GetString( "model" ) ) );
	}

	void PrecacheModel( void )
	{
		CBaseEntity::PrecacheModel( GetString( "model" ) );
	}
};

static CUtlVector< SavedPropPhysics > g_SavedPropPhysics;


//--------------------------------------------------------------------------------------------------------
class SavedTerrorGun : public SavedWeapon
{
public:
	SavedTerrorGun( KeyValues *data ) : SavedWeapon( data )
	{
	}

	SavedTerrorGun( CTerrorGun *weapon ) : SavedWeapon( weapon )
	{
		SetBool( "dual", weapon->IsDualWielding() );
		SetBool( "reloaded", weapon->HasBeenReloaded() );

		weapon->GetUpgradeBitVec( &m_upgrades );

		iUpgradedAmmoCount = weapon->GetUpgradedPrimaryAmmoCount();
	}

	virtual void PreSpawn( CBaseEntity *entity )
	{
		SavedEntity::PreSpawn( entity );

		CTerrorGun *weapon = dynamic_cast< CTerrorGun * >(entity);
		if ( weapon && !GetBool( "reloaded" ) )
		{
			weapon->SetHasBeenReloaded( false );
		}
	}

	virtual void PostSpawn( CBaseEntity *entity )
	{
		CTerrorGun *weapon = dynamic_cast< CTerrorGun * >(entity);
		if ( weapon )
		{
			if ( GetBool( "dual" ) )
			{
				weapon->EquipSecondWeapon();
			}

			weapon->SetUpgradeBitVec( &m_upgrades );
			weapon->SetUpgradedPrimaryAmmoCount( iUpgradedAmmoCount );
		}

		SavedWeapon::PostSpawn( entity );
	}

private:
	int iUpgradedAmmoCount;
	CBitVec< NUM_SURVIVOR_UPGRADES > m_upgrades;
};

//--------------------------------------------------------------------------------------------------------
class SavedTerrorMeleeWeapon : public SavedWeapon
{
public:
	SavedTerrorMeleeWeapon( KeyValues *data ) : SavedWeapon( data )
	{
	}

	SavedTerrorMeleeWeapon( CTerrorMeleeWeapon *pMelee ) : SavedWeapon( pMelee )
	{
		MEM_ALLOC_CREDIT();
		SetInt( "melee_weapon", (int)pMelee->GetMeleeWeaponInfoHandle() );
	}

	virtual void PreSpawn( CBaseEntity *entity )
	{
		MELEE_WEAPON_INFO_HANDLE hInfo = (MELEE_WEAPON_INFO_HANDLE)GetInt( "melee_weapon" );

		CTerrorMeleeWeapon *pMelee = dynamic_cast< CTerrorMeleeWeapon * >(entity);
		if ( pMelee && hInfo != g_MeleeWeaponInfoStore.GetInvalidHandle() )
		{
			pMelee->SetMeleeWeaponInfoHandle( hInfo );
		}

		SavedWeapon::PreSpawn( entity );
	}
};

// do we need to restore from saved weapons and saved weaponspawns? 
bool g_bNeedRestore = false;

//--------------------------------------------------------------------------------------------------------
__declspec( noinline )
void InfoChangelevel::SaveEntities()
{
	return Named::InfoChangelevel_SaveEntities.Invoke( [&]() -> void
	{
	MEM_ALLOC_CREDIT();
	g_SavedWeapons.PurgeAndDeleteElements();
	g_SavedWeaponSpawns.PurgeAndDeleteElements();
	g_SavedPropPhysics.Purge();

	g_bNeedRestore = true;

	// Follow the linked list of entities in the PVS of the transition landmark
	CBaseEntity *landmark = gEntList.FindEntityByName( NULL, m_landmarkName, NULL );
	CBaseEntity *entity = NULL;
	while ( (entity = UTIL_EntitiesInPVS( landmark, entity)) != NULL )
	{
		if ( entity->IsMarkedForDeletion() )
		{
			continue;
		}

		if ( !IsEntitySaveable( entity ) )
		{
			continue;
		}

		CWeaponCSBase *weapon = dynamic_cast< CWeaponCSBase * >(entity);
		if ( weapon )
		{
			CTerrorGun *terrorGun = ToTerrorGun( weapon );
			if ( terrorGun )
			{
				SavedTerrorGun *save = new SavedTerrorGun( terrorGun );
				g_SavedWeapons.AddToTail( save );
				continue;
			}
			else if ( weapon->GetWeaponID() == WEAPON_MELEE )
			{
				CTerrorMeleeWeapon *pMelee = dynamic_cast< CTerrorMeleeWeapon * >( weapon );
				Assert( pMelee );
				if ( pMelee )
				{
					SavedTerrorMeleeWeapon *save = new SavedTerrorMeleeWeapon( pMelee );
					g_SavedWeapons.AddToTail( save );
					continue;
				}
			}
			else
			{
				SavedWeapon *save = new SavedWeapon( weapon );
				g_SavedWeapons.AddToTail( save );
				continue;
			}
		}

		CWeaponMeleeSpawn *meleeWeaponSpawn = dynamic_cast< CWeaponMeleeSpawn * >( entity );
		if ( meleeWeaponSpawn )
		{
			SavedMeleeWeaponSpawn *save = new SavedMeleeWeaponSpawn( meleeWeaponSpawn );
			g_SavedWeaponSpawns.AddToTail( save );
			continue;
		}

		CWeaponSpawn *weaponSpawn = dynamic_cast< CWeaponSpawn * >(entity);
		if ( weaponSpawn )
		{
			SavedWeaponSpawn *save = new SavedWeaponSpawn( weaponSpawn );
			g_SavedWeaponSpawns.AddToTail( save );
			continue;
		}

		// more strict checks for entities below, they must be touching the info_changelevel
		if ( IsTouching( entity ) )
		{
			CPhysicsProp *pProp = dynamic_cast< CPhysicsProp * >( entity );
			if ( pProp && TheDirector->GetItemManager()->ShouldTransitionPhysicsProp( pProp ) )
			{
				SavedPropPhysics save( pProp );
				g_SavedPropPhysics.AddToTail( save );
				continue;
			}
		}
	}
	}, this );
}


//--------------------------------------------------------------------------------------------------------
void PrecacheTransitionedWeaponSpawnModels( void )
{
	for ( int i=0; i<g_SavedWeaponSpawns.Count(); ++i )
	{
		if ( g_SavedWeaponSpawns[i] )
		{
			g_SavedWeaponSpawns[i]->PrecacheModel();
		}
	}
}


//--------------------------------------------------------------------------------------------------------
class CWeaponSpawnEnum : public CFlaggedEntitiesEnum
{
public:
	CWeaponSpawnEnum( CBaseEntity **pList, int listMax, int flagMask ) : CFlaggedEntitiesEnum( pList, listMax, flagMask )
	{
	}

	virtual IterationRetval_t EnumElement( IHandleEntity *pHandleEntity )
	{
		CBaseEntity *pEntity = gEntList.GetBaseEntity( pHandleEntity->GetRefEHandle() );
		if ( !pEntity )
			return ITERATION_CONTINUE;

		CWeaponSpawn *weaponSpawn = dynamic_cast< CWeaponSpawn * >( pEntity );
		if ( !weaponSpawn )
			return ITERATION_CONTINUE;

		return CFlaggedEntitiesEnum::EnumElement( pHandleEntity );
	}
};


//--------------------------------------------------------------------------------------------------------
void RestoreTransitionedEntities( void )
{
	int i;

	if ( !g_bNeedRestore )
		return;

	if ( !g_SavedWeaponSpawns.Count() && !g_SavedWeapons.Count() && !g_SavedPropPhysics.Count() )
		return;

	g_bNeedRestore = false;

	const Checkpoint *checkpoint = TheTerrorNavMesh()->GetInitialCheckpoint();
	if ( checkpoint )
	{
		Extent e = checkpoint->GetExtent();
		const Vector bloat( 150, 150, 150 );
		e.lo -= bloat;
		e.hi += bloat;
		const int MaxWeaponSpawns = 128;
		CBaseEntity *weaponSpawnList[ MaxWeaponSpawns ];
		CWeaponSpawnEnum enumerator( weaponSpawnList, MaxWeaponSpawns, 0 );
		UTIL_EntitiesInBox( e.lo, e.hi, &enumerator );
#ifdef DEBUG_ENTITY_TRANSITION
		ConColorMsg( EntityTransitionColor, "Checkpoint bounds: %f %f %f --> %f %f %f and has %d weapon spawns\n",
			e.lo.x, e.lo.y, e.lo.z, e.hi.x, e.hi.y, e.hi.z, enumerator.GetCount() );
#endif // DEBUG_ENTITY_TRANSITION

		for ( int i=0; i<enumerator.GetCount(); ++i )
		{
			CBaseEntity *entity = weaponSpawnList[i];
#ifdef DEBUG_ENTITY_TRANSITION
			ConColorMsg( EntityTransitionColor, "Removing %s\n", entity->GetClassname() );
#endif // DEBUG_ENTITY_TRANSITION
			UTIL_Remove( entity );
		}
	}
	else
	{
#ifdef DEBUG_ENTITY_TRANSITION
		ConColorMsg( EntityTransitionColor, "Failed to find checkpoint\n" );
#endif // DEBUG_ENTITY_TRANSITION
	}

#ifdef DEBUG_ENTITY_TRANSITION
	ConColorMsg( EntityTransitionColor, "Restoring %d transitioned weapon spawns\n", g_SavedWeaponSpawns.Count() );
#endif // DEBUG_ENTITY_TRANSITION
	for ( i=0; i<g_SavedWeaponSpawns.Count(); ++i )
	{
		g_SavedWeaponSpawns[i]->Recreate();
	}

#ifdef DEBUG_ENTITY_TRANSITION
	ConColorMsg( EntityTransitionColor, "Restoring %d transitioned weapons\n", g_SavedWeapons.Count() );
#endif // DEBUG_ENTITY_TRANSITION
	for ( i=0; i<g_SavedWeapons.Count(); ++i )
	{
		g_SavedWeapons[i]->Recreate();
	}

#ifdef DEBUG_ENTITY_TRANSITION
	ConColorMsg( EntityTransitionColor, "Restoring %d transitioned prop_physics\n", g_SavedPropPhysics.Count() );
#endif // DEBUG_ENTITY_TRANSITION
	for ( i=0; i<g_SavedPropPhysics.Count(); ++i )
	{
		g_SavedPropPhysics[i].Recreate();
	}

}


//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
void ResetTransitionedEntities()
{
	g_SavedWeapons.PurgeAndDeleteElements();
	g_SavedWeaponSpawns.PurgeAndDeleteElements();
	g_SavedPropPhysics.Purge();
	g_bNeedRestore = false;
	ClearTransitionedLandmarkName();
}

//--------------------------------------------------------------------------------------------------------
void SetNeedToRestoreTransitionedEntities( bool bNeedRestore )
{
	g_bNeedRestore = bNeedRestore;
}

