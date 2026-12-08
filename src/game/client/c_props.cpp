//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//


#include "cbase.h"
#include "c_physicsprop.h"
#include "c_physbox.h"
#include "c_props.h"
#include "datacache/imdlcache.h"
#include "activitylist.h"
#include "terroractivities.h"
#include "terrorshared.h"
#include "clientterrorplayer.h"
#include "debugoverlay_shared.h"
#include "vphysics2/actor_array_drivers.h"
#include "vphysics2_interface_flags.h"

#define CPhysBox C_PhysBox
#define CPhysicsProp C_PhysicsProp

extern bool IsPlayerAbleToLockOrUnlockDoor( CBaseAnimating *door, CBasePlayer *player );

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( DynamicProp, DT_DynamicProp )

BEGIN_NETWORK_TABLE( CDynamicProp, DT_DynamicProp )
	RecvPropBool(RECVINFO(m_bUseHitboxesForRenderBox)),
END_NETWORK_TABLE()

C_DynamicProp::C_DynamicProp( void )
{
	m_iCachedFrameCount = -1;
}

C_DynamicProp::~C_DynamicProp( void )
{
}

void C_DynamicProp::OnDataChanged( DataUpdateType_t nUpdateType )
{
	BaseClass::OnDataChanged( nUpdateType );
	
	// This will force all entities (like the L4D APC) to start animating at the same time.
	if ( nUpdateType == DATA_UPDATE_CREATED )
	{
		if ( GetCreateTime() != 0.0f )
		{
			SetAnimTime( GetCreateTime() );
		}
	}

	DisableCachedRenderBounds( m_bUseHitboxesForRenderBox );
}

bool C_DynamicProp::TestBoneFollowers( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr )
{
	// UNDONE: There is no list of the bone followers that is networked to the client
	// so instead we do a search for solid stuff here.  This is not really great - a list would be
	// preferable.
	CBaseEntity	*pList[128];
	Vector mins, maxs;
	CollisionProp()->WorldSpaceAABB( &mins, &maxs );
	int count = UTIL_EntitiesInBox( pList, ARRAYSIZE(pList), mins, maxs, 0, PARTITION_CLIENT_SOLID_EDICTS );
	for ( int i = 0; i < count; i++ )
	{
		if ( pList[i]->GetOwnerEntity() == this )
		{
			if ( pList[i]->TestCollision(ray, fContentsMask, tr) )
			{
				return true;
			}
		}
	}
	return false;
}

bool C_DynamicProp::TestCollision( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr )
{
	if ( IsSolidFlagSet(FSOLID_NOT_SOLID) )
	{
		// if this entity is marked non-solid and custom test it must have bone followers
		if ( IsSolidFlagSet( FSOLID_CUSTOMBOXTEST ) && IsSolidFlagSet( FSOLID_CUSTOMRAYTEST ))
		{
			return TestBoneFollowers( ray, fContentsMask, tr );
		}
	}
	return BaseClass::TestCollision( ray, fContentsMask, tr );
}

//-----------------------------------------------------------------------------
// implements these so ragdolls can handle frustum culling & leaf visibility
//-----------------------------------------------------------------------------
void C_DynamicProp::GetRenderBounds( Vector& theMins, Vector& theMaxs )
{
	if ( m_bUseHitboxesForRenderBox )
	{
		if ( GetModel() )
		{
			studiohdr_t *pStudioHdr = modelinfo->GetStudiomodel( GetModel() );
			if ( !pStudioHdr || GetSequence() == -1 )
			{
				theMins = vec3_origin;
				theMaxs = vec3_origin;
				return;
			}

			// Only recompute if it's a new frame
			if ( gpGlobals->framecount != m_iCachedFrameCount )
			{
				ComputeEntitySpaceHitboxSurroundingBox( &m_vecCachedRenderMins, &m_vecCachedRenderMaxs );
				m_iCachedFrameCount = gpGlobals->framecount;
			}

			theMins = m_vecCachedRenderMins;
			theMaxs = m_vecCachedRenderMaxs;
			return;
		}
	}

	BaseClass::GetRenderBounds( theMins, theMaxs );
}

unsigned int C_DynamicProp::ComputeClientSideAnimationFlags()
{
	if ( GetSequence() != -1 )
	{
		CStudioHdr *pStudioHdr = GetModelPtr();
		if ( GetSequenceCycleRate(pStudioHdr, GetSequence()) != 0.0f )
		{
			return BaseClass::ComputeClientSideAnimationFlags();
		}
	}

	// no sequence or no cycle rate, don't do any per-frame calcs
	return 0;
}

// ------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------ //


//--------------------------------------------------------------------------------------------------------
int	C_BasePropDoor::ObjectCaps( void )
{
	#define SF_DOOR_IGNORE_USE			32768	// Completely ignores player +use commands.
	return BaseClass::ObjectCaps() | ( ( m_spawnflags & SF_DOOR_IGNORE_USE ) ? 0 : (FCAP_IMPULSE_USE|FCAP_USE_IN_RADIUS) );
}


//--------------------------------------------------------------------------------------------------------
char *C_BasePropDoor::GetIDString( void )
{
	return "";
}


//--------------------------------------------------------------------------------------------------------
bool C_BasePropDoor::InSameTeam( C_BaseEntity *other )
{
	return IsASurvivorTeam( other->GetTeamNumber() );
}


//--------------------------------------------------------------------------------------------------------
int C_BasePropDoor::GetAvailableInteractions( C_TerrorPlayer *player )
{
	int interactions = 0;

	if ( !player )
		return interactions;

	C_BasePropDoor *master = m_hMaster.Get();
	if ( master )
	{
		return master->GetAvailableInteractions( player );
	}

	MDLCACHE_CRITICAL_SECTION();

	Activity mainActivity = GetSequenceActivity( GetSequence() );
	bool isLocked = ( mainActivity == ACT_DOOR_ANIMTOLOCK || mainActivity == ACT_DOOR_OPENFAIL );

	if ( m_eDoorState == DOOR_STATE_CLOSED )
	{
		if ( IsPlayerAbleToLockOrUnlockDoor( this, player ) )
		{
			if ( isLocked )
			{
				interactions |= UNLOCK_DOOR;
			}
			else
			{
				interactions |= LOCK_DOOR;
			}
		}
	}

	// If the door is locked, all we can do is unlock it
	if ( interactions & UNLOCK_DOOR )
	{
		return UNLOCK_DOOR;
	}

	if ( m_eDoorState == DOOR_STATE_CLOSED || m_eDoorState == DOOR_STATE_CLOSING )
	{
		interactions |= OPEN_DOOR;
	}

	interactions |= CLOSE_DOOR;

	return interactions;
}

//--------------------------------------------------------------------------------------------------------
wchar_t *C_BasePropDoor::GetUseString( CBaseEntity *pActivator )
{
	return L"";
}

//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_BasePropDoor, DT_BasePropDoor, CBasePropDoor)
	RecvPropInt( RECVINFO( m_spawnflags ) ),
	RecvPropInt( RECVINFO( m_eDoorState ) ),
	RecvPropBool( RECVINFO( m_bLocked ) ),
	RecvPropBool( RECVINFO( m_isRescueDoor ) ),
	RecvPropEHandle( RECVINFO( m_hMaster ) ),
END_RECV_TABLE()

C_BasePropDoor::C_BasePropDoor( void )
{
	m_modelChanged = false;
}

C_BasePropDoor::~C_BasePropDoor( void )
{
}

void C_BasePropDoor::PostDataUpdate( DataUpdateType_t updateType )
{
	if ( updateType == DATA_UPDATE_CREATED )
	{
		BaseClass::PostDataUpdate( updateType );
	}
	else
	{
		const model_t *oldModel = GetModel();
		BaseClass::PostDataUpdate( updateType );
		const model_t *newModel = GetModel();

		if ( oldModel != newModel )
		{
			m_modelChanged = true;
		}
	}
}

void C_BasePropDoor::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	bool bCreate = (type == DATA_UPDATE_CREATED) ? true : false;
	
	// if we change the model, we destroy and re-create the collision here
	if ( VPhysicsGetObject() && m_modelChanged )
	{
		VPhysicsDestroyObject();
		m_modelChanged = false;
		bCreate = true;
	}
	VPhysicsShadowDataChanged(bCreate, this);
	
	// upon physics object creation, we mark it to have ragdolls ignore it
	if( bCreate && m_pPhysicsObject )
	{
		if( IPhysics2Actor *pActor = m_pPhysicsObject->GetPhysics2Actor() )
		{
			pActor->SetCollisionGroup( PHYSICS2_COLLISION_GROUP_DOOR );
			// turn off automatic collision group assignment
			CCollisionProperty().SetAutoCollisionGroup( false );
		}
	}
}



bool C_BasePropDoor::TestCollision( const Ray_t &ray, unsigned int mask, trace_t& trace )
{
	if ( !VPhysicsGetObject() )
		return false;

	MDLCACHE_CRITICAL_SECTION();
	CStudioHdr *pStudioHdr = GetModelPtr( );
	if (!pStudioHdr)
		return false;

	CPhysics2ActorArraySingleActor phys2driver( VPhysicsGetObject()->GetPhysics2Actor() );
	if( phys2driver.m_pActor )
	{
		physcollision->TraceBox( ray, &phys2driver, GetAbsOrigin(), GetAbsAngles(), &trace );
	}
	else
	{
		physcollision->TraceBox( ray, VPhysicsGetObject()->GetCollide(), GetAbsOrigin(), GetAbsAngles(), &trace );
	}

	if ( trace.DidHit() )
	{
		trace.contents = pStudioHdr->contents();
		// use the default surface properties
		trace.surface.name = "**studio**";
		trace.surface.flags = 0;
		trace.surface.surfaceProps = pStudioHdr->GetSurfaceProp();

		return true;
	}

	return false;
}

// ------------------------------------------------------------------------------------------ //
// ------------------------------------------------------------------------------------------ //


//--------------------------------------------------------------------------------------------------------
int C_PropDoorRotatingCheckpoint::GetAvailableInteractions( C_TerrorPlayer *player )
{
	int interactions = 0;

	if ( !player )
		return interactions;

	C_BasePropDoor *master = m_hMaster.Get();
	if ( master )
	{
		return master->GetAvailableInteractions( player );
	}

	if ( m_bLocked && player->IsOnASurvivorTeam() )
	{
		return UNLOCK_DOOR;
	}

	if ( m_eDoorState == DOOR_STATE_CLOSED || m_eDoorState == DOOR_STATE_CLOSING )
	{
		interactions |= OPEN_DOOR;
	}

	interactions |= CLOSE_DOOR;

	return interactions;
}


//--------------------------------------------------------------------------------------------------------
wchar_t *C_PropDoorRotatingCheckpoint::GetUseString( CBaseEntity *pActivator )
{
	return L"";
}


//--------------------------------------------------------------------------------------------------------
void C_PropDoorRotatingCheckpoint::PostDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PostDataUpdate( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		m_firstTimeInitDone = false;
	}
}


//--------------------------------------------------------------------------------------------------------
CStudioHdr *C_PropDoorRotatingCheckpoint::OnNewModel( void )
{
	CStudioHdr *hdr = BaseClass::OnNewModel();

	m_crossbarModelName[0] = '\0';
	m_crossbarBoneIndex = -1;
	if ( !hdr )
	{
		m_hasUnlockSequence = 0;
		return NULL;
	}

	MEM_ALLOC_CREDIT();

	m_firstTimeInitDone = false;
	int unlockSequence = SelectWeightedSequence( ACT_DOOR_ANIMTOUNLOCK );
	m_hasUnlockSequence = unlockSequence >= 0;

	m_crossbarBoneIndex = LookupBone( "doorhandlebone" );
	if ( m_crossbarBoneIndex >= 0 )
	{
		KeyValues *modelKeyValues = new KeyValues("");
		if ( modelKeyValues->LoadFromBuffer( modelinfo->GetModelName( GetModel() ), modelinfo->GetModelKeyValueText( GetModel() ) ) )
		{
			KeyValues *pkvDoorOptions = modelKeyValues->FindKey("door_options");
			if ( pkvDoorOptions )
			{
				KeyValues *pkvDefaults = pkvDoorOptions->FindKey("defaults");
				if ( pkvDefaults )
				{
					V_strncpy( m_crossbarModelName, pkvDefaults->GetString( "crossbar" ), sizeof( m_crossbarModelName ) );
				}
			}
		}
		modelKeyValues->deleteThis();
	}

	return hdr;
}


//--------------------------------------------------------------------------------------------------------
void C_PropDoorRotatingCheckpoint::UpdateClientSideAnimation( void )
{
	BaseClass::UpdateClientSideAnimation();

	if ( !m_firstTimeInitDone )
	{
		m_firstTimeInitDone = true;
		m_crossbarBonePosition = m_startingBonePos = GetAbsOrigin();
		m_startingBoneAngles = GetAbsAngles();
		m_crossbarBoneVelocity.Init();
		m_crossbarBoneTime = gpGlobals->curtime;
		if ( m_crossbarBoneIndex >= 0 )
		{
			GetBonePosition( m_crossbarBoneIndex, m_startingBonePos, m_startingBoneAngles );
			m_crossbarBonePosition = m_startingBonePos;
		}
	}

	if ( m_hasUnlockSequence && GetSequenceActivity( GetSequence() ) == ACT_DOOR_ANIMTOUNLOCK && GetBodygroup( 1 ) != 0 && !m_createdCrossbar )
	{
		if ( m_crossbarBoneIndex >= 0 )
		{
			float deltaT = m_flAnimTime - m_crossbarBoneTime;
			if ( deltaT > 0 )
			{
				Vector origin;
				QAngle angles;
				GetBonePosition( m_crossbarBoneIndex, origin, angles );

				Vector deltaPosition = origin - m_crossbarBonePosition;
				m_crossbarBoneVelocity = deltaPosition / deltaT;
				m_crossbarBonePosition = origin;
				m_crossbarBoneTime = m_flAnimTime;
			}
		}

		if ( GetCycle() > 0.9f )
		{
			SetBodygroup( 1, 0 );
			m_createdCrossbar = true;

			int crossbarModelIndex = modelinfo->GetModelIndex( m_crossbarModelName );
			if ( crossbarModelIndex > 0 )
			{
				if ( m_crossbarBoneIndex >= 0 )
				{
					Vector origin;
					QAngle angles;
					MDLCACHE_CRITICAL_SECTION();
					GetBonePosition( m_crossbarBoneIndex, origin, angles );

					Vector deltaPos = origin - m_startingBonePos;
					QAngle deltaAngles = angles - m_startingBoneAngles;

					CPASFilter filter( WorldSpaceCenter() );
					te->PhysicsProp( filter, -1, crossbarModelIndex, GetSkin(), GetAbsOrigin() + deltaPos, GetAbsAngles() + deltaAngles, m_crossbarBoneVelocity, 0, GetEffects() );
				}
			}
		}
	}
}


//--------------------------------------------------------------------------------------------------------
IMPLEMENT_CLIENTCLASS_DT(C_PropDoorRotatingCheckpoint, DT_PropDoorRotatingCheckpoint, CPropDoorRotatingCheckpoint)
	RecvPropInt( RECVINFO( m_spawnflags ) ),
	RecvPropInt( RECVINFO( m_eDoorState ) ),
	RecvPropBool( RECVINFO( m_bLocked ) ),
	RecvPropBool( RECVINFO( m_isRescueDoor ) ),
END_RECV_TABLE()

// ------------------------------------------------------------------------------------------ //
// Special version of func_physbox.
// ------------------------------------------------------------------------------------------ //
class CPhysBoxMultiplayer : public CPhysBox, public IMultiplayerPhysics
{
public:
	DECLARE_CLASS( CPhysBoxMultiplayer, CPhysBox );

	virtual int GetMultiplayerPhysicsMode()
	{
		return m_iPhysicsMode;
	}

	virtual float GetMass()
	{
		return m_fMass;
	}

	virtual bool IsAsleep()
	{
		Assert ( 0 );
		return true;
	}

	CNetworkVar( int, m_iPhysicsMode );	// One of the PHYSICS_MULTIPLAYER_ defines.	
	CNetworkVar( float, m_fMass );

	DECLARE_CLIENTCLASS();
};

IMPLEMENT_CLIENTCLASS_DT( CPhysBoxMultiplayer, DT_PhysBoxMultiplayer, CPhysBoxMultiplayer )
	RecvPropInt( RECVINFO( m_iPhysicsMode ) ),
	RecvPropFloat( RECVINFO( m_fMass ) ),
END_RECV_TABLE()


/* TERROR: prop_physics_multiplayer is exactly prop_physics
class CPhysicsPropMultiplayer : public CPhysicsProp, public IMultiplayerPhysics
{
	DECLARE_CLASS( CPhysicsPropMultiplayer, CPhysicsProp );

	virtual int GetMultiplayerPhysicsMode()
	{
		Assert( m_iPhysicsMode != PHYSICS_MULTIPLAYER_CLIENTSIDE );
		Assert( m_iPhysicsMode != PHYSICS_MULTIPLAYER_AUTODETECT );
		return m_iPhysicsMode;
	}

	virtual float GetMass()
	{
		return m_fMass;
	}

	virtual bool IsAsleep()
	{
		return !m_bAwake;
	}

	virtual void ComputeWorldSpaceSurroundingBox( Vector *mins, Vector *maxs )
	{
		Assert( mins != NULL && maxs != NULL );
		if ( !mins || !maxs )
			return;

		// Take our saved collision bounds, and transform into world space
		TransformAABB( EntityToWorldTransform(), m_collisionMins, m_collisionMaxs, *mins, *maxs );
	}

	CNetworkVar( int, m_iPhysicsMode );	// One of the PHYSICS_MULTIPLAYER_ defines.	
	CNetworkVar( float, m_fMass );
	CNetworkVector( m_collisionMins );
	CNetworkVector( m_collisionMaxs );

	DECLARE_CLIENTCLASS();
};

IMPLEMENT_CLIENTCLASS_DT( CPhysicsPropMultiplayer, DT_PhysicsPropMultiplayer, CPhysicsPropMultiplayer )
	RecvPropInt( RECVINFO( m_iPhysicsMode ) ),
	RecvPropFloat( RECVINFO( m_fMass ) ),
	RecvPropVector( RECVINFO( m_collisionMins ) ),
	RecvPropVector( RECVINFO( m_collisionMaxs ) ),
END_RECV_TABLE()
*/
