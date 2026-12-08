//--------------------------------------------------------------------------------------------------------
// PropHealthCabinet.cpp
// Copyright 2007 Turtle Rock Studios, Inc.

#include "cbase.h"
#include "prophealthcabinet.h"
#ifdef CLIENT_DLL
#include "c_props.h"
#include "clientterrorplayer.h"
#else // !CLIENT_DLL
#include "terrorplayer.h"
#include "props.h"
#include "itemweaponspawn.h"
#include "physobj.h"
#include "checkpoint.h"
#include "terrornav.h"
#include "datacache/imdlcache.h"
#include "director_itemmanager.h"
#include "director_challenge.h"
#endif // !CLIENT_DLL
#include "terrorgamerules.h"

#include "terrorshared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------------------------------------------------------------------------------------------
UsePriorityType CPropHealthCabinet::GetUsePriority( CBaseEntity *pActivator )
{
	if ( m_isUsed )
		return USE_PRIORITY_LOW;

	return USE_PRIORITY_HIGH;
}


#ifdef CLIENT_DLL

#undef CPropHealthCabinet

//----------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_PropHealthCabinet, DT_PropHealthCabinet, CPropHealthCabinet)
	RecvPropBool( RECVINFO( m_isUsed ) ),
END_RECV_TABLE()

#else // !CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
LINK_ENTITY_TO_CLASS( prop_health_cabinet, CPropHealthCabinet );


//--------------------------------------------------------------------------------------------------------
BEGIN_DATADESC( CPropHealthCabinet )
	DEFINE_KEYFIELD( m_pillCount, FIELD_INTEGER, "HealthCount" ),
END_DATADESC()


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_SERVERCLASS_ST(CPropHealthCabinet, DT_PropHealthCabinet)
	SendPropBool( SENDINFO( m_isUsed ) ),
END_SEND_TABLE()


//--------------------------------------------------------------------------------------------------------
CPropHealthCabinet::CPropHealthCabinet() : BaseClass()
{
	ListenForGameEvent( "round_start_post_nav" );
	m_hasCreatedContents = false;
}


//--------------------------------------------------------------------------------------------------------
void CPropHealthCabinet::Precache( void )
{
	BaseClass::Precache();

	PrecacheScriptSound( "Doors.Medkit_Cabinet" );
}


//--------------------------------------------------------------------------------------------------------
void CPropHealthCabinet::FireGameEvent( IGameEvent *gameEvent )
{
	if ( m_hasCreatedContents )
		return;

	if ( !FStrEq( gameEvent->GetName(), "round_start_post_nav" ) )
	{
		Assert( false );
		return;
	}

	SpawnItems();
}

//--------------------------------------------------------------------------------------------------------
void CPropHealthCabinet::SpawnItems( void )
{
	if ( m_hasCreatedContents )
		return;
		
	// We can get multiple TerrorGameRules()->RestartRound()s while loading, and they don't all
	// delete and recreate ents.  Only create our pills/kits once.
	m_hasCreatedContents = true;

	if ( CTerrorGameRules::IsVersusMode() && TheDirector->InSecondHalfOfRound() )
	{
		// Our contents will be restored by the revisit item code	
		return;
	}

	MDLCACHE_CRITICAL_SECTION();
	const Checkpoint *checkpoint = TheTerrorNavMesh()->GetCheckpoint( GetAbsOrigin() );

	if ( TheDirector->IsTransitioned() && !TheDirector->IsTransitionScenarioRestart() && !TheDirector->IsMapRestart() )
	{
		if ( checkpoint && !checkpoint->IsOutwardFacing() )
		{
			TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( WorldSpaceCenter() );
			if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
			{
				m_isUsed = true;
				PropSetSequence( SelectWeightedSequence( ACT_DOOR_OPEN ) );
				SetCollisionGroup( COLLISION_GROUP_INTERACTIVE );
				return;
			}
		}
	}

	bool isPills = true;
	if ( checkpoint )
	{
		Extent e;
		CollisionProp()->WorldSpaceAABB( &e.lo, &e.hi );

		const Vector bloat( 150.0f, 150.0f, 150.0f );
		e.lo -= bloat;
		e.hi += bloat;

		if ( checkpoint->GetExtent().IsOverlapping( e ) )
		{
			isPills = false;
		}
	}

	if ( isPills )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheTerrorNavMesh()->GetNearestNavArea( WorldSpaceCenter() );
		if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_FINALE ) )
		{
			isPills = false;
		}
	}

	if ( CTerrorGameRules::IsVersusMode() )
	{
		TerrorNavArea *area = (TerrorNavArea *)TheNavMesh->GetNearestNavArea( WorldSpaceCenter() );
		if ( area && area->HasSpawnAttributes( TerrorNavArea::SPAWN_CHECKPOINT ) )
		{
			isPills = false;
		}
	}

	const char *classname = (isPills) ? "weapon_pain_pills_spawn" : "weapon_first_aid_kit_spawn";
	CSWeaponID iWeaponID = (isPills) ? WEAPON_PAIN_PILLS : WEAPON_FIRST_AID_KIT;

	// Give the challenge modes a chance to override
	if ( !TheDirector->GetChallengeMode()->AllowWeaponSpawn( iWeaponID ) )
		return;

	char szBuffer[MAX_CLASS_NAME_LEN];
	if ( TheDirector->GetChallengeMode()->ConvertWeaponSpawn( iWeaponID, szBuffer, sizeof( szBuffer ) ) )
	{
		classname = szBuffer;
	}
	
	CUtlVector< int > positions;
	positions.AddToTail( 1 );
	positions.AddToTail( 2 );
	positions.AddToTail( 3 );
	positions.AddToTail( 4 );

	// simple sort
	for ( int i=0; i<4; ++i )
	{
		int newPos = RandomInt( 0, 100 ) % 4;

		int temp = positions[newPos];
		positions[newPos] = positions[i];
		positions[i] = temp;
	}

	m_pillCount = clamp( m_pillCount, 1, 4 );
	for ( int i=0; i<m_pillCount; ++i )
	{
		Vector origin;
		QAngle angles;
		if ( GetAttachment( UTIL_VarArgs( "item%d", positions[i] ), origin, angles ) )
		{
			CWeaponSpawn *item = dynamic_cast< CWeaponSpawn * >( CreateEntityByName( classname ) );
			if ( item )
			{
				item->SetAbsOrigin( origin );
				item->SetAbsAngles( angles );
				item->AddSpawnFlags( SF_PHYSBOX_MOTIONDISABLED );
				item->AddSpawnFlags( SF_ITEM_MUST_EXIST );
				item->SetItemCount( 1 );
				DispatchSpawn( item );
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
void CPropHealthCabinet::Spawn( void )
{
	BaseClass::Spawn();

	SetMoveType( MOVETYPE_NONE );
	SetSolid( SOLID_VPHYSICS );
	AddSolidFlags( FSOLID_TRIGGER );
	AddEffects( EF_NOSHADOW );
	CollisionProp()->UseTriggerBounds( true, 24.0f );	// bloat out to prevent grabbing items from inside before the door opens
	SetGlobalFadeScale( 0.0f );
	m_isUsed = false;
	SetCollisionGroup( COLLISION_GROUP_NONE );
}


//--------------------------------------------------------------------------------------------------------
void CPropHealthCabinet::Use( CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value )
{
	CTerrorPlayer *player = ToTerrorPlayer( pActivator );

	if ( !player )
		return;

	if ( !player->IsOnASurvivorTeam() )
		return;

	if ( m_isUsed.Get() == true )
		return;

	m_isUsed = true;
	PropSetSequence( SelectWeightedSequence( ACT_DOOR_OPEN ) );

	SetCollisionGroup( COLLISION_GROUP_INTERACTIVE );

	EmitSound( "Doors.Medkit_Cabinet" );

	TheDirector->GetItemManager()->OnHealthCabinetOpened( this );
}


#endif // !CLIENT_DLL

//--------------------------------------------------------------------------------------------------------
