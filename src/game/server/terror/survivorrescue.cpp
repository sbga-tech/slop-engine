// SurvivorRescue.cpp
// Copyright 2005 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "survivorrescue.h"
#include "terrorplayer.h"
#include "nav_mesh.h"
#include "soundemittersystem/isoundemittersystembase.h"
#include "terrorfunctorutils.h"
#include "fmtstr.h"
#include "nav_pathfind.h"
#include "basepropdoor.h"
#include "playercollector.h"
#include "terrorgamerules.h"
#include "director_challenge.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CSurvivorRescue, DT_SurvivorRescue)
	SendPropEHandle( SENDINFO(m_survivor) ),
END_SEND_TABLE()

BEGIN_DATADESC(CSurvivorRescue)
	DEFINE_KEYFIELD( m_rescueEyePos, FIELD_POSITION_VECTOR, "rescueEyePos" ),
	DEFINE_INPUTFUNC(FIELD_VOID, "Rescue", InputRescue),
	DEFINE_THINKFUNC( YellThink ),
	DEFINE_THINKFUNC( RescueThink ),
	DEFINE_THINKFUNC( AreaScanThink ),
END_DATADESC()

LINK_ENTITY_TO_CLASS( info_survivor_rescue, CSurvivorRescue );
PRECACHE_REGISTER( info_survivor_rescue );

CBaseEntity *g_ActiveRescue = NULL;
extern ConVar ZombieSurvivorRespawnHealth;
ConVar RescueRange( "rescue_range", "1000", FCVAR_CHEAT, "if a survivor gets this close to an active info_survivor_rescue, it will be triggered" );
ConVar RescueYellDelay( "rescue_yell_delay", "1", FCVAR_CHEAT, "Delay before yelling when activating" );
ConVar RescueYellInterval( "rescue_yell_interval", "6", FCVAR_CHEAT, "Interval at which an info_survivor_rescue yells for help" );

//--------------------------------------------------------------------------------------------------------
// Return true if a rescue door blocks view
bool CSurvivorRescue::IsBehindClosedDoor( void )
{
	for ( int i=0; i<m_doors.Count(); ++i )
	{
		CBasePropDoor *door = static_cast< CBasePropDoor * >(m_doors[i].Get());
		if ( door && door->IsDoorClosed() )
			return true;
	}
	return false;
}


//--------------------------------------------------------------------------------------------------------
// Closes any open doors in preparation for a pre-finale rescue.  Returns true if any doors are open.
bool CSurvivorRescue::CloseDoors( void )
{
	bool isAnyDoorOpen = false;
	for ( int i=0; i<m_doors.Count(); ++i )
	{
		CBasePropDoor *door = static_cast< CBasePropDoor * >(m_doors[i].Get());
		if ( door && !door->IsDoorClosed() )
		{
			isAnyDoorOpen = true;

			variant_t emptyVariant;
			door->AcceptInput( "Close", NULL, NULL, emptyVariant, 0 );
		}
	}
	return isAnyDoorOpen;
}


//--------------------------------------------------------------------------------------------------------
// Return true if a survivor is inside the closet already
bool CSurvivorRescue::IsLiveSurvivorInside( void )
{
	const float InsideDistance = 350.0f; // if a survivor is inside a rescue closet area within this many units, he's probably inside this closet
	PlayerCollector survivors( TEAM_SURVIVOR );
	ForEachSurvivor( survivors );
	for ( int i=0; i<survivors.m_playerVector.Count(); ++i )
	{
		CTerrorPlayer *player = survivors.m_playerVector[i];
		TerrorNavArea *area = static_cast<TerrorNavArea *>( player->GetLastKnownArea() );
		if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET ) )
		{
			if ( player->GetAbsOrigin().DistToSqr( GetAbsOrigin() ) < Sqr(InsideDistance) )
			{
				return true;
			}
		}
	}
	return false;
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::AreaScanThink( void )
{
	TerrorNavArea *area = GetRescueNavArea();
	if ( area && area->GetFlowDistance() >= 0.0f )
	{
		m_doors.RemoveAll();

		m_flowDistance = area->GetFlowDistance();

		RescueAreaCollector collector;
		SearchSurroundingAreas( area, area->GetCenter(), collector, 350.0f );

		// In case this info_survivor_rescue is new/moved and the nav is out-of-date, throw SPAWN_RESCUE_CLOSET in
		for ( int i=0; i<collector.m_rescueAreas.Count(); ++i )
		{
			TerrorNavArea *area = collector.m_rescueAreas[i];
			area->SetSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
		}

		for ( int i=0; i<collector.m_rescueDoors.Count(); ++i )
		{
			CBasePropDoor *door = collector.m_rescueDoors[i];
			if ( door->IsDoorClosed() )
			{
				door->RescueDisable( true );
				m_doors.AddToTail( door );
			}
		}
	}
	else
	{
		DevWarning( "info_survivor_rescue at %s %s!\n", VecToString(GetAbsOrigin()), ( !area ) ? "failed to find a nav area" : "is in a nav area with a negative flow" );
	}
}


//--------------------------------------------------------------------------------------------------------
CSurvivorRescue::CSurvivorRescue() : BaseClass()
{
	m_rescueEyePos.Init();
	ListenForGameEvent( "rescue_door_open" );
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::Spawn( void )
{
	AddSpawnFlags( FCYCLER_NOTSOLID );

	BaseClass::Spawn();
	m_survivor = NULL;
	m_rescueCount = 0;
	SetRenderMode( kRenderNone );

	m_flowDistance = 0.0f;

	SetContextThink( &CSurvivorRescue::AreaScanThink, gpGlobals->curtime + 1.0f, "AreaScan" );

	if ( !TheDirector->AllowSurvivorRescue() )
	{
		UTIL_Remove( this );
	}
}


//--------------------------------------------------------------------------------------------------------
Vector CSurvivorRescue::EyePosition( void )
{
	if ( m_rescueEyePos.IsZero() || m_rescueEyePos.DistToSqr( GetAbsOrigin() ) < 1.0f )
	{
		QAngle angles = GetAbsAngles();
		Vector forward;
		AngleVectors( angles, &forward );

		const float ForwardDistance = 64.0f;
		return GetAbsOrigin() + forward * ForwardDistance + Vector( 0, 0, HumanEyeHeight );
	}

	return m_rescueEyePos;
}


//--------------------------------------------------------------------------------------------------------
CTerrorPlayer *CSurvivorRescue::GetSurvivor( void ) const
{
	return m_survivor.Get();
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::Precache( void )
{
	BaseClass::Precache();

}


//--------------------------------------------------------------------------------------------------------
/**
 * We always need to know where active survivor rescues are, because they'll need wallhack drawing...
 */
int CSurvivorRescue::UpdateTransmitState( void )
{
	if ( m_survivor != NULL )
	{
		return SetTransmitState( FL_EDICT_ALWAYS );
	}
	
	return SetTransmitState( FL_EDICT_DONTSEND );
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::ValidateSurvivor( void )
{
	if ( m_survivor != NULL )
	{
		if ( m_survivor->GetTeamNumber() != TEAM_SURVIVOR || m_survivor->IsAlive() )
		{
			m_survivor = NULL;
			DispatchUpdateTransmitState();
			return;
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::ModifyOrAppendCriteria( AI_CriteriaSet& set ) RESTRICT
{
	VPROF("CSurvivorRescue::ModifyOrAppendCriteria"); // not complete coverage

	CTerrorPlayer *survivor = m_survivor.Get();
	if ( !survivor )
		return;

	set.AppendCriteria( "Team", "Survivor" );
	set.AppendCriteria( "Who", SurvivorCharacterName( survivor->GetCharacter() ) );
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::YellThink( void )
{
	ValidateSurvivor();

	if ( m_survivor == NULL )
		return;

	SetContextThink( &CSurvivorRescue::YellThink, gpGlobals->curtime + RescueYellInterval.GetFloat(), "Yell" );

	Speak( "CallForRescue" );

	// Generate a game event that the instructor can use to tell this player to prepare for rescue (sjb) 3/18/08
	IGameEvent *event = gameeventmanager->CreateEvent( "survivor_call_for_help" );
	if( event )
	{
		event->SetInt( "userid", m_survivor->GetUserID() );
		event->SetInt( "subject", entindex() );
		gameeventmanager->FireEvent( event );
	}

	m_survivor->CreateNoise( 1.0f );
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::RescueThink( void )
{
	ValidateSurvivor();

	if ( m_survivor == NULL )
		return;

	SetContextThink( &CSurvivorRescue::RescueThink, gpGlobals->curtime + 0.5f, "Rescue" );

	Vector rescueEyePos = GetAbsOrigin();
	rescueEyePos.z += HalfHumanHeight;
	ClosestVisibleSurvivorScan scan( rescueEyePos );
	ForEachTerrorPlayer( scan );
	if ( scan.GetPlayer() )
	{
		if ( scan.IsCloserThan( RescueRange.GetFloat() ) )
		{
			inputdata_t inputdata;
			inputdata.pActivator = scan.GetPlayer();
			InputRescue( inputdata );
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::FireGameEvent( IGameEvent *gameEvent )
{
	if ( !FStrEq( gameEvent->GetName(), "rescue_door_open" ) )
		return;

	CBaseEntity *door = UTIL_EntityByIndex( gameEvent->GetInt( "entindex" ) );
	if ( !door )
		return;

	if ( !m_doors.HasElement( door ) )
		return;

	ValidateSurvivor();
	if ( m_survivor == NULL )
	{
		// Once a door is opened, this rescue spot is "used" even if a survivor wasn't calling for rescue
		if ( !m_rescueCount )
		{
			++m_rescueCount;
		}
		return;
	}

	CBasePlayer *player = UTIL_PlayerByUserId( gameEvent->GetInt( "userid" ) );

	inputdata_t inputdata;
	inputdata.pActivator = player;
	InputRescue( inputdata );
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::InputRescue( inputdata_t &inputdata )
{
	ValidateSurvivor();

	if ( m_survivor != NULL )
	{
		EmitSound( "Player.StopVoice" );

		// this should either copy from previously
		// spectated player or check for witch
		// existence and trigger those musics if needed
		m_survivor->GetMusic()->Reset();

		g_ActiveRescue = this;

		bool wasIdleWhenKilled = m_survivor->WasIdleWhenTakingOverBot();
		m_survivor->State_Transition( STATE_ACTIVE );
		m_survivor->Spawn();

		// Remove any death models that reference us
		for ( int i = 0; i < g_DeadSurvivors.Count(); i++ )
		{
			CSurvivorDeathModel *pDeadSurvivor = g_DeadSurvivors.Element(i);
			if ( !pDeadSurvivor )
				continue;

			if ( pDeadSurvivor->GetPlayer() == m_survivor )
			{
				UTIL_Remove( pDeadSurvivor );
				break;
			}
		}

		// remove the secondary weapon we dropped, on the chance that we would be defib'd back to life
		m_survivor->RemoveSecondaryWeaponRestore();

		TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( GetAbsOrigin() );
		UTIL_LogPrintf("(RESCUE) Rescue spot at %.0f, %.0f, %.0f (area %d) now spawning.\n", GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z, area ? area->GetID() : -1 );

		// Spawn sets us to 100 in CBasePlayer::SharedSpawn, and m_iMaxHealth is set to m_iHealth in CBasePlayer::Spawn.  
		// Now we get what we are supposed to get.
		m_survivor->m_iHealth = ZombieSurvivorRespawnHealth.GetInt();
		m_survivor->ApplyHealthModifications();

		switch ( GetDifficulty() )
		{
		case DIFFICULTY_EASY:
		case DIFFICULTY_NORMAL:
			// don't immediately attack the freshly rescued Survivor - max out their intensity so the Director goes into RELAX
			m_survivor->GetIntensity()->Increase( Intensity::MAXIMUM );
			break;

		default:
			break;
		}

		m_survivor->SpeakIfAllowed( "PlayerThanks", SPEECH_PRIORITY_NORMAL );

		g_ActiveRescue = NULL;

		IGameEvent *event = gameeventmanager->CreateEvent( "survivor_rescued" );
		if ( event )
		{
			if ( ToTerrorPlayer(inputdata.pActivator) )
			{
				event->SetInt( "rescuer", ToTerrorPlayer(inputdata.pActivator)->GetUserID() );
			}
			else
			{
				event->SetInt( "rescuer", 0 );
			}
			event->SetInt( "victim", m_survivor->GetUserID() );

			gameeventmanager->FireEvent( event );
		}

		if ( wasIdleWhenKilled )
		{
			// If a human was idle when his bot died, he'll be swapped in.  When he's rescued, throw him
			// back into idle mode.  If he's returned in the meantime, it'll be a little jarring, but Spawn
			// resets the idle duration, so the alternative would be to make him wait 60 seconds to go
			// idle again.
			m_survivor->GoAFKAfterDuration( 1.0 );
		}

		CallForHelp( NULL );

		++m_rescueCount;
	}
}


//--------------------------------------------------------------------------------------------------------
void CSurvivorRescue::CallForHelp( CTerrorPlayer *survivor )
{
	if ( survivor == m_survivor )
	{
		return;
	}

	if ( m_survivor.Get() != NULL && survivor == NULL )
	{
		if ( m_survivor->GetTeamNumber() == TEAM_SURVIVOR && !m_survivor->IsAlive() )
		{
			m_survivor->State_Transition( STATE_OBSERVER_MODE );
		}
	}

	m_survivor = survivor;
	DispatchUpdateTransmitState();
	TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( GetAbsOrigin() );

	if ( survivor )
	{
		// STATE_WAITING_FOR_RESCUE is what locks us in-eye outside the rescue closet
		//m_survivor->State_Transition( STATE_WAITING_FOR_RESCUE );

		m_flowDistance = 0.0f;
		if ( area && area->GetFlowDistance() >= 0.0f )
		{
			m_flowDistance = area->GetFlowDistance();
		}

		float nextYellInterval = RescueYellDelay.GetFloat();
		SetContextThink( &CSurvivorRescue::YellThink, gpGlobals->curtime + nextYellInterval, "Yell" );
		SetContextThink( &CSurvivorRescue::RescueThink, gpGlobals->curtime + nextYellInterval + 0.5f, "Rescue" );

		UTIL_LogPrintf("(RESCUE) Rescue spot at %.0f, %.0f, %.0f (area %d) activated for %s(%d).\n", GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z, area ? area->GetID() : -1,
						survivor->GetPlayerName(), survivor->GetUserID() );
	}
	else
	{
		SetContextThink( NULL, 0.0f, "Yell" );
		SetContextThink( NULL, 0.0f, "Rescue" );

		UTIL_LogPrintf("(RESCUE) Rescue spot at %.0f, %.0f, %.0f (area %d) deactivated.\n", GetAbsOrigin().x, GetAbsOrigin().y, GetAbsOrigin().z, area ? area->GetID() : -1 );
	}
}


//--------------------------------------------------------------------------------------------------------
bool CSurvivorRescue::IsCallingForHelp( void )
{
	ValidateSurvivor();

	return m_survivor != NULL;
}


//--------------------------------------------------------------------------------------------------------
int CSurvivorRescue::DrawDebugTextOverlays( void )
{
	int offset = BaseClass::DrawDebugTextOverlays();

	if (m_debugOverlays & OVERLAY_TEXT_BIT) 
	{
		CFmtStr str;

		EntityText( offset++, str.sprintf( "%d survivors rescued here", m_rescueCount ), 0 );
		if ( IsCallingForHelp() )
		{
			EntityText( offset++, str.sprintf( "Calling for rescue for %s", m_survivor->GetPlayerName() ), 0, 0, 255, 0, 255 );
		}
		else
		{
			EntityText( offset++, str.sprintf( "Not calling for rescue" ), 0, 255, 0, 0, 255 );
		}

		EntityText( offset++, str.sprintf( "flow distance: %.0f", m_flowDistance ), 0, 255, 255, 0, 255 );
		TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( GetAbsOrigin() );
		if ( area )
		{
			EntityText( offset++, str.sprintf( "area: %d", area->GetID() ), 0 );
		}

		for ( int i=0; i<m_doors.Count(); ++i )
		{
			CBasePropDoor *door = static_cast< CBasePropDoor * >(m_doors[i].Get());
			if ( door )
			{
				debugoverlay->AddLineOverlay( GetAbsOrigin(), door->WorldSpaceCenter(), 255, 0, 0, true, 0.1f );
			}
		}
	}

	return offset;
}


//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( rescue_show, "Shows debugging info for info_survivor_rescue ents", FCVAR_CHEAT )
{
	CSurvivorRescue *rescue = NULL;
	while ( (rescue = (CSurvivorRescue *)gEntList.FindEntityByClassname( rescue, "info_survivor_rescue" )) != NULL )
	{
		rescue->m_debugOverlays |= OVERLAY_ABSBOX_BIT | OVERLAY_TEXT_BIT;
		NDebugOverlay::Axis( rescue->GetAbsOrigin(), rescue->GetAbsAngles(), 10.0f, true, 100000.0f );
	}
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( rescue_show_blocked, "Shows bboxes for blocked info_survivor_rescue ents", FCVAR_CHEAT )
{
	int nBlocked = 0;
	CSurvivorRescue *rescue = NULL;
	while ( (rescue = (CSurvivorRescue *)gEntList.FindEntityByClassname( rescue, "info_survivor_rescue" )) != NULL )
	{
		Vector testPos = rescue->GetAbsOrigin() + Vector(0, 0, 1);

		Vector mins, maxs;
		rescue->CollisionProp()->WorldSpaceSurroundingBounds( &mins, &maxs );
		mins -= rescue->GetAbsOrigin();
		maxs -= rescue->GetAbsOrigin();
		
		trace_t tr;
		UTIL_TraceHull( testPos, testPos, mins, maxs, MASK_SURVIVORSOLID, NULL, COLLISION_GROUP_PLAYER_MOVEMENT, &tr );
		if ( tr.startsolid )
		{
			Msg( "%d: Found a blocked info_survivor_rescue at setpos %f %f %f\n", ++nBlocked, rescue->GetAbsOrigin().x, rescue->GetAbsOrigin().y, rescue->GetAbsOrigin().z );
			
			const int bits = OVERLAY_ABSBOX_BIT | OVERLAY_PIVOT_BIT | OVERLAY_TEXT_BIT;
			if ( rescue->m_debugOverlays & bits )
			{
				rescue->m_debugOverlays &= ~bits;
			}
			else
			{
				rescue->m_debugOverlays |= bits;
			}
		}
	}
}

//--------------------------------------------------------------------------------------------------------
CON_COMMAND_F( rescue_update_nav, "Updates RESCUE_CLOSET nav flags", FCVAR_CHEAT )
{
	// Update SPAWN_RESCUE_CLOSET from entities (we need it at round start for population calcs, but the info_survivor_rescue ents
	// aren't ready by then, so we save the flag instead).
	FOR_EACH_VEC( TheNavAreas, it )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavAreas[ it ];
		area->RemoveSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
	}

	TheNavMesh->ClearSelectedSet();

	if ( args.ArgC() > 1 )
	{
		int rescueEntindex = atoi( args[1] );
		if ( rescueEntindex )
		{
			CBaseEntity *rescueEntity = UTIL_EntityByIndex( rescueEntindex );
			if ( rescueEntity && rescueEntity->ClassMatches( "info_survivor_rescue" ) )
			{
				RescueAreaCollector collector;
				TerrorNavArea *area = static_cast< CSurvivorRescue * >(rescueEntity)->GetRescueNavArea();
				SearchSurroundingAreas( area, area->GetCenter(), collector, 350.0f );

				for ( int i=0; i<collector.m_rescueAreas.Count(); ++i )
				{
					TerrorNavArea *area = collector.m_rescueAreas[i];
					area->SetSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
					TheNavMesh->AddToSelectedSet( area );
				}
			}
		}
		return;
	}

	CBaseEntity *rescueEntity = NULL;
	while ( ( rescueEntity = gEntList.FindEntityByClassname( rescueEntity, "info_survivor_rescue" ) ) != NULL )
	{
		RescueAreaCollector collector;
		TerrorNavArea *area = static_cast< CSurvivorRescue * >(rescueEntity)->GetRescueNavArea();
		if ( area )
		{
			SearchSurroundingAreas( area, area->GetCenter(), collector, 350.0f );

			for ( int i=0; i<collector.m_rescueAreas.Count(); ++i )
			{
				TerrorNavArea *area = collector.m_rescueAreas[i];
				area->SetSpawnAttributes( TerrorNavArea::SPAWN_RESCUE_CLOSET );
				TheNavMesh->AddToSelectedSet( area );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
TerrorNavArea *CSurvivorRescue::GetRescueNavArea( void )
{
	const float MaxNavAreaDistance = 350.0f;
	TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( GetAbsOrigin(), false, MaxNavAreaDistance, true, true, true );
	return area;
}


//--------------------------------------------------------------------------------------------------------
float CSurvivorRescue::GetDistanceToNearestSurvivor( float maxPathLength )
{
	TerrorNavArea *goalArea = GetRescueNavArea();
	if ( !goalArea )
		return -1;

	Vector goalPos( GetAbsOrigin() );
	goalPos.z += StepHeight; // just in case we're in the ground slightly

	SurvivorCollector collector;
	ForEachSurvivor( collector );

	float bestDistance = -1;

	for ( int i=0; i<collector.m_survivor.Count(); ++i )
	{
		CTerrorPlayer *survivor = collector.m_survivor[i];
		if ( !survivor )
		{
			continue;
		}
		Vector startPos( survivor->GetAbsOrigin() );
		SurvivorPathCost cost( SurvivorPathCost::IGNORE_DARKNESS | SurvivorPathCost::IGNORE_DAMAGING );
		bool pathResult = NavAreaBuildPath( survivor->GetLastKnownArea(), goalArea, &startPos, &goalPos, cost, NULL, maxPathLength, TEAM_SURVIVOR );
		if ( !pathResult )
		{
			continue;
		}

		// compute distance along path
		float distance = -1.0f;
		if (goalArea->GetParent() == NULL)
		{
			// both points are in the same area - return euclidean distance
			distance = (goalPos - startPos).Length();
		}
		else
		{
			CNavArea *area;

			// goalPos is assumed to be inside goalArea (or very close to it) - skip to next area
			area = goalArea->GetParent();
			distance = (goalPos - area->GetCenter()).Length();

			for( ; area->GetParent(); area = area->GetParent() )
			{
				distance += (area->GetCenter() - area->GetParent()->GetCenter()).Length();
			}

			// add in distance to startPos
			distance += (startPos - area->GetCenter()).Length();
		}

		if ( bestDistance < 0 || bestDistance > distance )
		{
			bestDistance = distance;
		}
	}

	return bestDistance;
}


//--------------------------------------------------------------------------------------------------------
