//========= Copyright (c) 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include "vcollide_parse.h"
#include "filesystem.h"
#include "engine/istaticpropmgr.h"
#include "solidsetdefaults.h"
#include "engine/ienginesound.h"
#include "vphysics_sound.h"
#include "movevars_shared.h"
#include "engine/ivmodelinfo.h"
#include "fx.h"
#include "tier0/vprof.h"
#include "c_world.h"
#include "vphysics/object_hash.h"
#include "vphysics/collision_set.h"
#include "soundenvelope.h"
#include "fx_water.h"
#include "positionwatcher.h"
#include "vphysics/constraints.h"
#include "tier0/miniprofiler.h"
#include "engine/ivdebugoverlay.h"
#include "view.h"
#include "vstdlib/jobthread.h"
#if 0
#include "../ivp/ivp_utility/ivu_miniprofiler.h"
#endif
#include "tier1/fmtstr.h"
#include "vphysics/friction.h"
#include "vphysics2_interface_flags.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// file system interface
extern IFileSystem *filesystem;

static ConVar	cl_phys_timescale( "cl_phys_timescale", "1.0", FCVAR_CHEAT, "Sets the scale of time for client-side physics (ragdolls)" );
static ConVar	cl_phys_maxticks( "cl_phys_maxticks", IsX360() ? "2" : "0", FCVAR_NONE, "Sets the max number of physics ticks allowed for client-side physics (ragdolls)" );
static ConVar	cl_ragdoll_gravity( "cl_ragdoll_gravity", "386", FCVAR_CHEAT, "Sets the gravity client-side ragdolls" );

// blocked entity detecting
static ConVar cl_phys_block_fraction( "cl_phys_block_fraction", "0.1" );
static ConVar cl_phys_block_dist( "cl_phys_block_dist", "1.0" );

void PrecachePhysicsSounds( void );

//FIXME: Replicated from server end, consolidate?


extern IVEngineClient *engine;
CCallQueue g_SimulationQueue;

// This is a queue for moving stuff over to the physics thread just before physenv->Simulate
// Currently we use this to enable collisions (searches BVH) on ragdolls on the async thread to 
// save CPU on the main client thread, but it is generally useful to defer calls into physics environments/objects
// for processing on the async thread
CCallQueue g_ThreadedPhysicsCalls;
CCallQueue *g_pThreadedPreSimulation = NULL;

struct penetrateevent_t
{
	C_BaseEntity *pEntity0;
	C_BaseEntity *pEntity1;
	float		startTime;
	float		timeStamp;
};


class CCollisionEvent : public IPhysicsCollisionEvent, public IPhysicsCollisionSolver, public IPhysicsObjectEvent
{
public:
	CCollisionEvent( void );

	void	ObjectSound( int index, vcollisionevent_t *pEvent );
	void	PreCollision( vcollisionevent_t *pEvent ) {}
	void	PostCollision( vcollisionevent_t *pEvent );
	void	Friction( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit, IPhysicsCollisionData *pData );

	void	BufferTouchEvents( bool enable )
	{
		m_bBufferTouchEvents = enable;
	}

	void	StartTouch( IPhysicsObject *pObject1, IPhysicsObject *pObject2, IPhysicsCollisionData *pTouchData );
	void	EndTouch( IPhysicsObject *pObject1, IPhysicsObject *pObject2, IPhysicsCollisionData *pTouchData );

	void	FluidStartTouchGuts( IPhysicsObject *pObject, IPhysicsFluidController *pFluid );
	void	FluidStartTouch( IPhysicsObject *pObject, IPhysicsFluidController *pFluid )
	{
		if ( PhysicsIsQueued() )
		{
			g_SimulationQueue.QueueCall( this, &CCollisionEvent::FluidStartTouchGuts, pObject, pFluid );
		}
		else
		{
			FluidStartTouchGuts( pObject, pFluid );
		}

	}
	void	FluidEndTouch( IPhysicsObject *pObject, IPhysicsFluidController *pFluid ) {}
	void	PostSimulationFrame() {}

	virtual void ObjectEnterTrigger( IPhysicsObject *pTrigger, IPhysicsObject *pObject ) {}
	virtual void ObjectLeaveTrigger( IPhysicsObject *pTrigger, IPhysicsObject *pObject ) {}

	float	DeltaTimeSinceLastFluid( CBaseEntity *pEntity );
	void	FrameUpdate( void );

	void	UpdateFluidEvents( void );
	void	UpdateTouchEvents( void );
	void	UpdatePenetrateEvents();

	void	LevelShutdown();
	// IPhysicsCollisionSolver
	int		ShouldCollide( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, const PhysicsCollisionRulesCache_t &cache0, const PhysicsCollisionRulesCache_t &cache1 );
#if _DEBUG
	int		ShouldCollide_2( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, const PhysicsCollisionRulesCache_t &cache0, const PhysicsCollisionRulesCache_t &cache1 );
#endif
	// debugging collision problem in TF2
	int		ShouldSolvePenetration( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, float dt );
	bool	ShouldFreezeObject( IPhysicsObject *pObject )
	{
		// shadow controlled objects are probably server side.
		// UNDONE: Explicitly flag server side objects?
		if ( pObject->GetShadowController() )
			return false;
		return true;
	}
	int		AdditionalCollisionChecksThisTick( int currentChecksDone )
	{
		return 0;
	}
	bool ShouldFreezeContacts( IPhysicsObject **pObjectList, int objectCount )
	{
		return true;
	}

	// IPhysicsObjectEvent
	void ObjectWakeGuts( IPhysicsObject *pObject )
	{
		C_BaseEntity *pEntity = static_cast<C_BaseEntity *>( pObject->GetGameData() );
		if ( pEntity && pEntity->HasDataObjectType( VPHYSICSWATCHER ) )
		{
			ReportVPhysicsStateChanged( pObject, pEntity, true );
		}
	}

	void ObjectSleepGuts( IPhysicsObject *pObject )
	{
		C_BaseEntity *pEntity = static_cast<C_BaseEntity *>( pObject->GetGameData() );
		if ( pEntity && pEntity->HasDataObjectType( VPHYSICSWATCHER ) )
		{
			ReportVPhysicsStateChanged( pObject, pEntity, false );
		}
	}

	virtual void ObjectWake( IPhysicsObject *pObject )
	{
		if ( PhysicsIsQueued() )
		{
			g_SimulationQueue.QueueCall( this, &CCollisionEvent::ObjectWakeGuts, pObject );
		}
		else
		{
			ObjectWakeGuts( pObject );
		}
	}

	virtual void ObjectSleep( IPhysicsObject *pObject )
	{
		if ( PhysicsIsQueued() )
		{
			g_SimulationQueue.QueueCall( this, &CCollisionEvent::ObjectSleepGuts, pObject );
		}
		else
		{
			ObjectSleepGuts( pObject );
		}
	}


	friction_t *FindFriction( CBaseEntity *pObject );
	void ShutdownFriction( friction_t &friction );
	void UpdateFrictionSounds();
	bool IsInCallback()
	{
		return m_inCallback > 0 ? true : false;
	}

private:
	class CallbackContext
	{
	public:
		CallbackContext( CCollisionEvent *pOuter )
		{
			m_pOuter = pOuter;
			m_pOuter->m_inCallback++;
		}
		~CallbackContext()
		{
			m_pOuter->m_inCallback--;
		}
	private:
		CCollisionEvent *m_pOuter;
	};
	friend class CallbackContext;

	void	AddTouchEvent( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1, int touchType, const Vector &point, const Vector &normal );
	void	DispatchStartTouch( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1, const Vector &point, const Vector &normal );
	void	DispatchEndTouch( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1 );
	void	FindOrAddPenetrateEvent( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1 );

	friction_t					m_current[8];
	CUtlVector<fluidevent_t>	m_fluidEvents;
	CUtlVector<touchevent_t>	m_touchEvents;
	CUtlVector<penetrateevent_t> m_penetrateEvents;
	int							m_inCallback;
	bool						m_bBufferTouchEvents;
};

CCollisionEvent g_Collisions;

static IThreadPool * g_pPhysThreadPool = NULL;
static CJob *g_pAsyncPhysicsJob = NULL;

void CreatePhysThreadPool()
{
	if( !g_pPhysThreadPool )
	{
		ThreadPoolStartParams_t startParams;
		// 360 overrides defaults, 2 computation threads distributed to core 1 and 2
		startParams.nThreads = 1;
		startParams.nStackSize = 256*1024; // TODO: Tune. Don't forget about 150kb charge in Ipion constraint solver.
		startParams.fDistribute = TRS_TRUE;
		if( IsX360() )
		{
			static int nOtherProcessors[2] = {XBOX_PROCESSOR_2, XBOX_PROCESSOR_4};
			int nAvailableThread = engine->GetAvailableAsyncThread();
			int nProcessor = XBOX_PROCESSOR_1;
			// if the engine isn't also running a server, use the server's core for physics
			if ( nAvailableThread >= 0 && nAvailableThread < ARRAYSIZE(nOtherProcessors) )
			{
				nProcessor = nOtherProcessors[nAvailableThread];
			}
			startParams.bUseAffinityTable = true;
			startParams.iAffinityTable[0] = nProcessor;
		}
		g_pPhysThreadPool = CreateThreadPool();
		g_pPhysThreadPool->Start( startParams, "Physics" );
	}
}

void DestroyPhysThreadPool()
{	
	if( g_pPhysThreadPool )
	{
		g_pPhysThreadPool->Stop();
		delete g_pPhysThreadPool;
		g_pPhysThreadPool = NULL;
	}
}


bool PhysIsInCallback()
{
	if ( ( physenv && physenv->IsInSimulation() ) || g_Collisions.IsInCallback() )
		return true;

	return false;
}

bool PhysicsDLLInit( CreateInterfaceFn physicsFactory )
{
	if ( ( physics = ( IPhysics * )physicsFactory( VPHYSICS_INTERFACE_VERSION, NULL ) ) == NULL ||
	        ( physprops = ( IPhysicsSurfaceProps * )physicsFactory( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, NULL ) ) == NULL ||
	        ( physcollision = ( IPhysicsCollision * )physicsFactory( VPHYSICS_COLLISION_INTERFACE_VERSION, NULL ) ) == NULL )
	{
		return false;
	}

	PhysParseSurfaceData( physprops, filesystem );
	return true;
}

void PhysicsLevelInit( void )
{
	if( !g_pPhysics2 || g_pPhysics2->GetSupportLevel() < 5 )
	{
		physenv = physics->CreateEnvironment();
	}
	
	if ( g_pPhysics2 )
	{
		g_pPhys2World = g_pPhysics2->CreateWorld( PHYSICS2_CREATE_CLIENT_WORLD, physenv, g_PhysWorldObject );
		enginetrace->SetPhysics2World( g_pPhys2World );
	}

#ifdef PORTAL
	physenv_main = physenv;
#endif
	{
		MEM_ALLOC_CREDIT();
		g_EntityCollisionHash = physics->CreateObjectPairHash();
	}

	if( physenv )
	{
		// TODO: need to get the right factory function here
		//physenv->SetDebugOverlay( appSystemFactory );
		physenv->SetGravity( Vector( 0, 0, -sv_gravity.GetFloat() ) );
		physenv->SetAlternateGravity( Vector( 0, 0, -cl_ragdoll_gravity.GetFloat() ) );

		// NOTE: Always run client physics at a rate >= 45Hz - helps keep ragdolls stable
		const float defaultPhysicsTick = 1.0f / 60.0f; // 60Hz to stay in sync with x360 framerate of 30Hz
		physenv->SetSimulationTimestep( defaultPhysicsTick );
		physenv->SetCollisionEventHandler( &g_Collisions );
		physenv->SetCollisionSolver( &g_Collisions );

		g_PhysWorldObject = PhysCreateWorld_Shared( GetClientWorldEntity(), modelinfo->GetVCollide( 1 ), g_PhysDefaultObjectParams );
	}
	else
	{
		g_PhysWorldObject = NULL;
	}
	if( g_pPhys2World )
	{
		g_pPhys2World->Connect( physenv, g_PhysWorldObject, GetClientWorldEntity() );
	}

	PhysicsCollisionRulesCache_t ccrc ;
	if( GetClientWorldEntity() )
	{
		GetClientWorldEntity()->GetPhysicsCollisionRulesCache( ccrc );
	}
	staticpropmgr->CreateVPhysicsRepresentations( physenv, g_pPhys2World , &g_SolidSetup, GetClientWorldEntity(), ccrc );
}

void PhysicsReset()
{
	if ( g_pPhys2World )
		g_pPhys2World->Reset();

	if ( !physenv )
		return;

	physenv->ResetSimulationClock();
}


static CBaseEntity *FindPhysicsBlocker( IPhysicsObject *pPhysics )
{
	IPhysicsFrictionSnapshot *pSnapshot = pPhysics->CreateFrictionSnapshot();
	CBaseEntity *pBlocker = NULL;
	float maxVel = 10.0f;
	while ( pSnapshot->IsValid() )
	{
		IPhysicsObject *pOther = pSnapshot->GetObject( 1 );
		if ( pOther->IsMoveable() )
		{
			CBaseEntity *pOtherEntity = static_cast<CBaseEntity *>( pOther->GetGameData() );
			// dot with this if you have a direction
			//Vector normal;
			//pSnapshot->GetSurfaceNormal(normal);
			float force = pSnapshot->GetNormalForce();
			float vel = force * pOther->GetInvMass();
			if ( vel > maxVel )
			{
				pBlocker = pOtherEntity;
				maxVel = vel;
			}

		}
		pSnapshot->NextFrictionData();
	}
	pPhysics->DestroyFrictionSnapshot( pSnapshot );

	return pBlocker;
}


extern ConVar ragdoll_collide;

int CCollisionEvent::ShouldCollide( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, const PhysicsCollisionRulesCache_t &cache0, const PhysicsCollisionRulesCache_t &cache1 )
#if _DEBUG
{
	int x0 = ShouldCollide_2( pObj0, pObj1, pGameData0, pGameData1, cache0, cache1 );
	int x1 = ShouldCollide_2( pObj1, pObj0, pGameData1, pGameData0, cache1, cache0 );
	Assert( x0 == x1 );
	return x0;
}
int CCollisionEvent::ShouldCollide_2( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, const PhysicsCollisionRulesCache_t &cache0, const PhysicsCollisionRulesCache_t &cache1 )
#endif
{
	CallbackContext callback( this );

	if ( !pGameData0 || !pGameData1 )
		return 1;

	unsigned short gameFlags0 = pObj0->GetGameFlags();
	unsigned short gameFlags1 = pObj1->GetGameFlags();

	if ( pGameData0 == pGameData1 )
	{
		// allow all-or-nothing per-entity disable
		if ( ( gameFlags0 | gameFlags1 ) & FVPHYSICS_NO_SELF_COLLISIONS )
			return 0;

		IPhysicsCollisionSet *pSet = physics->FindCollisionSet( cache0.m_nModelIndex );
		if ( pSet )
			return pSet->ShouldCollide( pObj0->GetGameIndex(), pObj1->GetGameIndex() );

		return 1;
	}
	if ( ( pObj0->GetGameFlags() & FVPHYSICS_PART_OF_RAGDOLL ) && ( pObj1->GetGameFlags() & FVPHYSICS_PART_OF_RAGDOLL ) )
	{
		return ragdoll_collide.GetBool();
	}

	// Obey collision group rules
	Assert( GameRules() );
	if ( GameRules() )
	{
		if ( !GameRules()->ShouldCollide( cache0.m_nCollisionGroup, cache1.m_nCollisionGroup ) )
			return 0;
	}

	// check contents
	if ( !( pObj0->GetContents() & cache1.m_nPhysicsSolidMaskForEntity ) || !( pObj1->GetContents() & cache0.m_nPhysicsSolidMaskForEntity ) )
		return 0;

	if ( g_EntityCollisionHash->IsObjectPairInHash( pGameData0, pGameData1 ) )
		return 0;

	if ( g_EntityCollisionHash->IsObjectPairInHash( pObj0, pObj1 ) )
		return 0;

	// entities with non-physical move parents or entities with MOVETYPE_PUSH
	// are considered as "AI movers".  They are unchanged by collision; they exert
	// physics forces on the rest of the system.
	bool aiMove0 = cache0.m_aiMoveTrue;
	bool aiMove1 = cache1.m_aiMoveTrue;

	// AI movers don't collide with the world/static/pinned objects or other AI movers
	if ( ( aiMove0 && !pObj1->IsMoveable() ) ||
	        ( aiMove1 && !pObj0->IsMoveable() ) ||
	        ( aiMove0 && aiMove1 ) )
		return 0;

	// two objects under shadow control should not collide.  The AI will figure it out
	if ( pObj0->GetShadowController() && pObj1->GetShadowController() )
		return 0;
	return 1;
}

int CCollisionEvent::ShouldSolvePenetration( IPhysicsObject *pObj0, IPhysicsObject *pObj1, void *pGameData0, void *pGameData1, float dt )
{
	CallbackContext callback( this );
	C_BaseEntity *pEntity0 = static_cast<C_BaseEntity *>( pGameData0 );
	C_BaseEntity *pEntity1 = static_cast<C_BaseEntity *>( pGameData1 );

	// solve it yourself here and return 0, or have the default implementation do it
	if ( pEntity0 > pEntity1 )
	{
		// swap sort
		CBaseEntity *pTmp = pEntity0;
		pEntity0 = pEntity1;
		pEntity1 = pTmp;
		IPhysicsObject *pTmpObj = pObj0;
		pObj0 = pObj1;
		pObj1 = pTmpObj;
	}

	if ( !pEntity0 || !pEntity1 )
		return 1;

	unsigned short gameFlags0 = pObj0->GetGameFlags();
	unsigned short gameFlags1 = pObj1->GetGameFlags();

	// solve it yourself here and return 0, or have the default implementation do it
	if ( pGameData0 == pGameData1 )
	{
		if ( gameFlags0 & FVPHYSICS_PART_OF_RAGDOLL )
		{
			// this is a ragdoll, self penetrating
			C_BaseEntity *pEnt = reinterpret_cast<C_BaseEntity *>( pGameData0 );
			C_BaseAnimating *pAnim = pEnt->GetBaseAnimating();

			if ( pAnim && pAnim->m_pRagdoll )
			{
				if ( !pAnim->m_pRagdoll->SolvePenetrations( pObj0, pObj1 ) )
					return false;
			}
		}
	}
	else if ( ( gameFlags0 | gameFlags1 ) & FVPHYSICS_PART_OF_RAGDOLL )
	{
		// ragdoll penetrating shadow object, just give up for now
		if ( pObj0->GetShadowController() || pObj1->GetShadowController() )
		{
			FindOrAddPenetrateEvent( pEntity0, pEntity1 );
			return true;
		}

	}

	return true;
}


// A class that implements an IClientSystem for physics
class CPhysicsSystem : public CAutoGameSystemPerFrame
{
public:
	CPhysicsSystem( char const *name ) : CAutoGameSystemPerFrame( name )
	{
	}

	// HACKHACK: PhysicsDLLInit() is called explicitly because it requires a parameter
	virtual bool Init();
	virtual void Shutdown();

	// Level init, shutdown
	virtual void LevelInitPreEntity();
	virtual void LevelInitPostEntity();

	// The level is shutdown in two parts
	virtual void LevelShutdownPreEntity();

	virtual void LevelShutdownPostEntity();

	void AddImpactSound( void *pGameData, IPhysicsObject *pObject, int surfaceProps, int surfacePropsHit, float volume, float speed );

	virtual void Update( float frametime );

	void PhysicsSimulateStart();
	void PhysicsSimulateFinish();

	void DebugDraw( Physics2DebugRenderableData_t &data );
private:
	physicssound::soundlist_t m_impactSounds;
	CMaterialReference	m_ModulateSingleColor;
	int m_nFleshProps;
	float m_flLastFleshSoundTime;
};

static CPhysicsSystem g_PhysicsSystem( "CPhysicsSystem" );
// singleton to hook into the client system
IGameSystem *PhysicsGameSystem( void )
{
	return &g_PhysicsSystem;
}


// HACKHACK: PhysicsDLLInit() is called explicitly because it requires a parameter
bool CPhysicsSystem::Init()
{
	return true;
}

void CPhysicsSystem::Shutdown()
{
}

// Level init, shutdown
void CPhysicsSystem::LevelInitPreEntity( void )
{
	m_impactSounds.RemoveAll();
	PrecachePhysicsSounds();
	m_nFleshProps = physprops->GetSurfaceIndex("flesh");
	m_flLastFleshSoundTime = gpGlobals->curtime;

}

void CPhysicsSystem::LevelInitPostEntity( void )
{
	PhysicsLevelInit();
}

// The level is shutdown in two parts
void CPhysicsSystem::LevelShutdownPreEntity()
{
	if ( physenv )
	{
		// we may have deleted multiple objects including the world by now, so
		// don't try to wake them up
		physenv->SetQuickDelete( true );
	}
}

void CPhysicsSystem::LevelShutdownPostEntity()
{
	// defensive call to this.  It should be empty, but just in case we exit without finishing the frame.
	if ( g_ThreadedPhysicsCalls.Count() )
	{
		DebuggerBreakIfDebugging();
		g_ThreadedPhysicsCalls.Flush();
	}
	g_Collisions.LevelShutdown();
	if ( physenv )
	{
		// environment destroys all objects
		// entities are gone, so this is safe now
		physics->DestroyEnvironment( physenv );
	}
	if ( g_pPhys2World )
	{
		enginetrace->SetPhysics2World( NULL );
		g_pPhysics2->Destroy( g_pPhys2World );
	}
	g_pPhys2World = NULL;
	physics->DestroyObjectPairHash( g_EntityCollisionHash );
	g_EntityCollisionHash = NULL;

	physics->DestroyAllCollisionSets();

	physenv = NULL;
	g_PhysWorldObject = NULL;
	DestroyPhysThreadPool();
}

// keeps ragdoll flesh impact sounds from using too many sound channels
ConVar cl_flesh_sound_frequency("cl_flesh_sound_frequency", "0.120");

void CPhysicsSystem::AddImpactSound( void *pGameData, IPhysicsObject *pObject, int surfaceProps, int surfacePropsHit, float volume, float speed )
{
	if ( surfaceProps == m_nFleshProps )
	{
		// number of frames since last flesh impact
		float dt = gpGlobals->curtime - m_flLastFleshSoundTime;
		if ( dt > 0 && dt < cl_flesh_sound_frequency.GetFloat() )
			return;
		m_flLastFleshSoundTime = gpGlobals->curtime;
	}

	physicssound::AddImpactSound( m_impactSounds, pGameData, SOUND_FROM_WORLD, CHAN_STATIC, pObject, surfaceProps, surfacePropsHit, volume, speed );
}


void CPhysicsSystem::Update( float frametime )
{
	// THIS WAS MOVED TO POST-ENTITY SIM
	//PhysicsSimulate();
}

DLL_IMPORT CLinkedMiniProfiler *g_pPhysicsMiniProfilers;
CLinkedMiniProfiler g_mp_PhysicsSimulate( "Client.dll PhysicsSimulate", &g_pPhysicsMiniProfilers );
CLinkedMiniProfiler g_mp_active_object_count( "client.dll active_object_count", &g_pPhysicsMiniProfilers );

//ConVar cl_visualize_physics_shadows("cl_visualize_physics_shadows","0");

struct blocklist_t
{
	C_BaseEntity *pEntity;
	int firstBlockFrame;
	int lastBlockFrame;
};
static blocklist_t g_BlockList[4];

bool IsBlockedShouldDisableCollisions( C_BaseEntity *pEntity )
{
	int listCount = ARRAYSIZE( g_BlockList );
	int available = -1;
	for ( int i = 0; i < listCount; i++ )
	{
		if ( gpGlobals->framecount - g_BlockList[i].lastBlockFrame > 4 )
		{
			available = i;
			g_BlockList[i].pEntity = NULL;
		}
		if ( g_BlockList[i].pEntity == pEntity )
		{
			available = i;
			break;
		}
	}
	if ( available )
	{
		if ( g_BlockList[available].pEntity != pEntity )
		{
			g_BlockList[available].pEntity = pEntity;
			g_BlockList[available].firstBlockFrame = gpGlobals->framecount;
		}
		g_BlockList[available].lastBlockFrame = gpGlobals->framecount;
		if ( g_BlockList[available].lastBlockFrame - g_BlockList[available].firstBlockFrame > 2 )
			return true;
	}
	return false;
}


ConVar phys2_debug_draw("phys2_debug_draw", "0");
ConVar phys2_debug_draw_scale("phys2_debug_draw_scale", "1.0");

class CPhysicsMeshBuilder: public CMeshBuilder
{
public:
	
	void Add(const Vector &v, uint nColor)
	{
		float flScale = phys2_debug_draw_scale.GetFloat();
		Position3f( v.x * flScale, v.y * flScale, v.z * flScale );
		Color3ub((uint8)(nColor >> 16), (uint8)(nColor>>8), (uint8)(nColor));
		AdvanceVertex();
	}

	void Add(int a, int b, int c)
	{
		Index(a);
		AdvanceIndex();
		Index(b);
		AdvanceIndex();
		Index(c);
		AdvanceIndex();
	}
};



/*
static Vector test_forward(0,0,0), test_right(0,0,0), test_up(0,0,0), test_pos(0,0,0);


CON_COMMAND_F( phys2_debug_draw_test, "Test phys2 debug draw.", FCVAR_CHEAT )
{
	CBasePlayer *commandIssuer = UTIL_GetCommandClient();
	if( commandIssuer == NULL )
		return ;
	
	commandIssuer->EyeVectors( &test_forward, &test_right, &test_up );
	test_pos = commandIssuer->EyePosition();
}

*/

void CPhysicsSystem::DebugDraw( Physics2DebugRenderableData_t &data )
{
	CMatRenderContextPtr pRenderContext( materials );
	if( !m_ModulateSingleColor.IsValid() )
	{
		m_ModulateSingleColor.Init( "Debug/debugwireframevertexcolor.vmt", TEXTURE_GROUP_OTHER );
	}
	pRenderContext->Bind( m_ModulateSingleColor );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->LoadIdentity();

/*
	{
		IMesh* pMesh = pRenderContext->GetDynamicMesh( );
		CPhysicsMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_LINE_LOOP, 4 * 2 );
		meshBuilder.Add(test_pos);
		meshBuilder.Add(test_pos + 40 * test_right);
		meshBuilder.Add(test_pos + 40 * test_up);
		meshBuilder.Add(test_pos - 40 * test_right);
		meshBuilder.Add(test_pos - 40 * test_up);
		meshBuilder.End();
		pMesh->Draw();
	}
*/

	if( data.m_nPointCount )
	{
		data.m_nPointCount  = MIN(data.m_nPointCount, 2000);
		IMesh* pMesh = pRenderContext->GetDynamicMesh( );
		CPhysicsMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_POINTS, data.m_nPointCount );
		for( uint i = 0; i < data.m_nPointCount; ++i )
		{
			meshBuilder.Add(data.m_pPoints[i].p, data.m_pPoints[i].color);
		}
		meshBuilder.End();
		pMesh->Draw();
	}


	//if( data.m_nLineCount)
	{
		data.m_nLineCount = MIN(data.m_nLineCount, 2000);

		IMesh* pMesh = pRenderContext->GetDynamicMesh( );
		CPhysicsMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_LINES, data.m_nLineCount + 3 );
		/*static float flWide = 10000;
		meshBuilder.Add(Vector(-flWide,0,0), 0xFF00FFFF);
		meshBuilder.Add(Vector( flWide,0,0), 0xFF00FFFF);
		meshBuilder.Add(Vector(0,-flWide,0), 0xFFFF00FF);
		meshBuilder.Add(Vector(0, flWide,0), 0xFFFF00FF);
		meshBuilder.Add(Vector(0,0,-flWide), 0xFFFFFFFF);
		meshBuilder.Add(Vector(0,0, flWide), 0xFFFFFFFF);*/
		for( uint i = 0; i < data.m_nLineCount; ++i )
		{
			meshBuilder.Add(data.m_pLines[i].p0 * data.m_flScale, 0xFFFFFFFF/*data.m_pLines[i].color*/);
			meshBuilder.Add(data.m_pLines[i].p1 * data.m_flScale, 0xFFFFFFFF/*data.m_pLines[i].color*/);
		}
		meshBuilder.End();
		pMesh->Draw();
	}

	{
		IMesh* pMesh = pRenderContext->GetDynamicMesh( );
		CPhysicsMeshBuilder meshBuilder;
		int numNests = 5;
		meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, 4*numNests, 4 * 3 * numNests);
		static float s_flWidthStart = 10, s_flWidthStep = 4;
		float w = s_flWidthStart;

		for(int i = 0; i < numNests; ++i)
		{
			meshBuilder.Add(Vector(-w,-w,w), 0xFFFFFFFF);
			meshBuilder.Add(Vector(w,w,w), 0xFFFFFFFF);
			meshBuilder.Add(Vector(w,-w,-w), 0xFFFFFFFF);
			meshBuilder.Add(Vector(-w,w,-w), 0xFFFFFFFF);
			meshBuilder.Add(0,1,2);
			meshBuilder.Add(1,0,3);
			meshBuilder.Add(2,3,0);
			meshBuilder.Add(3,2,1);
			w *= s_flWidthStep;
		}
		meshBuilder.End();
		pMesh->Draw();
	}


	if( data.m_nTriangleCount)
	{
		data.m_nTriangleCount  = MIN(data.m_nTriangleCount, 2000);
		IMesh* pMesh = pRenderContext->GetDynamicMesh( );
		CPhysicsMeshBuilder meshBuilder;
		meshBuilder.Begin( pMesh, MATERIAL_TRIANGLES, data.m_nTriangleCount );
		for( uint i = 0; i < data.m_nTriangleCount; ++i )
		{
			meshBuilder.Add(data.m_pTriangles[i].p0, data.m_pTriangles[i].color);
			meshBuilder.Add(data.m_pTriangles[i].p1, data.m_pTriangles[i].color);
			meshBuilder.Add(data.m_pTriangles[i].p2, data.m_pTriangles[i].color);
		}
		meshBuilder.End();
		pMesh->Draw();
	}
}



void PhysicsDebugDraw()
{
	if( phys2_debug_draw.GetBool() && g_pPhys2World )
	{
		Physics2DebugRenderableData_t debugData;
		if( g_pPhys2World->GetDebugRenderableData( &debugData ) )
		{
			g_PhysicsSystem.DebugDraw(debugData);
		}
	}
}


ConVar phys_debug_check_contacts( "phys_debug_check_contacts", "0" );

void CPhysicsSystem::PhysicsSimulateStart()
{
	CMiniProfilerGuard mpg( &g_mp_PhysicsSimulate );
	VPROF_BUDGET( "CPhysicsSystem::PhysicsSimulate", VPROF_BUDGETGROUP_PHYSICS );
	float flFrameTime = gpGlobals->frametime;

	g_Collisions.BufferTouchEvents( true );
	g_ThreadedPhysicsCalls.CallQueued();
	if( phys_debug_check_contacts.GetBool() && physenv )
	{
		physenv->DebugCheckContacts();
	}
	flFrameTime *= cl_phys_timescale.GetFloat();

	if( physenv )
	{
		int maxTicks = cl_phys_maxticks.GetInt();
		if ( maxTicks )
		{
			float maxFrameTime = physenv->GetDeltaFrameTime( maxTicks ) - 1e-4f;
			flFrameTime = clamp( flFrameTime, 0, maxFrameTime );
		}

		physenv->SimulateAsyncBegin( flFrameTime );
	}
	if ( g_pPhys2World )
	{
		int nTotalActors = g_pPhys2World->NumActors();
		IPhysics2Actor **ppActors = ( IPhysics2Actor ** )stackalloc( sizeof( IPhysics2Actor * ) * MAX(nTotalActors,1) );
		int nActiveActors = g_pPhys2World->StepFetch( flFrameTime, ppActors );
		if ( nActiveActors )
		{
			// numActiveActors <= numActors
			for ( int i = 0; i < nActiveActors; ++i )
			{
				if ( IPhysics2Actor *pActor = ppActors[i] )
				{
					if ( CBaseEntity *pEntity = ( CBaseEntity* )( pActor->GetUserData() ) )
					{
						pEntity->VPhysicsUpdate( pActor->GetPhysicsObject() );
					}
				}
			}
		}
		g_pPhys2World->StepCommit( flFrameTime );
	}
}

void CPhysicsSystem::PhysicsSimulateFinish()
{
	VPROF_BUDGET( "CPhysicsSystem::PhysicsSimulateFinish", VPROF_BUDGETGROUP_PHYSICS );
	if ( physenv )
	{
		tmZone( TELEMETRY_LEVEL0, TMZF_NONE, "%s %d", __FUNCTION__, physenv->GetActiveObjectCount() );

		physenv->SimulateAsyncEnd();
		int activeCount = physenv->GetActiveObjectCount();
		g_mp_active_object_count.Add( activeCount );
		IPhysicsObject **pActiveList = NULL;
		if ( activeCount )
		{
#if 0
			PHYS_PROFILE( aUpdateActiveObjects )
#endif
			pActiveList = ( IPhysicsObject ** )stackalloc( sizeof( IPhysicsObject * ) * activeCount );
			physenv->GetActiveObjects( pActiveList );

			for ( int i = 0; i < activeCount; i++ )
			{
				C_BaseEntity *pEntity = reinterpret_cast<C_BaseEntity *>( pActiveList[i]->GetGameData() );
				if ( pEntity )
				{
					//const CCollisionProperty *collProp = pEntity->CollisionProp();
					//debugoverlay->AddBoxOverlay( collProp->GetCollisionOrigin(), collProp->OBBMins(), collProp->OBBMaxs(), collProp->GetCollisionAngles(), 190, 190, 0, 0, 0.01 );

					if ( pEntity->CollisionProp()->DoesVPhysicsInvalidateSurroundingBox() )
					{
						pEntity->CollisionProp()->MarkSurroundingBoundsDirty();
					}
					pEntity->VPhysicsUpdate( pActiveList[i] );
					IPhysicsShadowController *pShadow = pActiveList[i]->GetShadowController();
					if ( pShadow )
					{
						// active shadow object, check for error
						Vector pos, targetPos;
						QAngle rot, targetAngles;

						// BUGBUG: The target position is usually in the future due to interpolation
						// So this really needs the current sim interval error to detect real blocking
						// on the server this isn't a problem because the shadow updates are usually next frame
						// and every server frame is a physics frame.
						pShadow->GetTargetPosition( &targetPos, &targetAngles );
						pActiveList[i]->GetPosition( &pos, &rot );
						Vector delta = targetPos - pos;
						float dist = VectorNormalize( delta );
						bool bBlocked = false;
						if ( dist > cl_phys_block_dist.GetFloat() )
						{
							Vector vel;
							pActiveList[i]->GetImplicitVelocity( &vel, NULL );
							float proj = DotProduct( vel, delta );
							if ( proj < dist * cl_phys_block_fraction.GetFloat() )
							{
								bBlocked = true;
								//Msg("%s was blocked %.3f (%.3f proj)!\n", pEntity->GetClassname(), dist, proj );
							}
						}
						Vector targetAxis;
						float deltaTargetAngle;
						RotationDeltaAxisAngle( rot, targetAngles, targetAxis, deltaTargetAngle );
						if ( fabsf( deltaTargetAngle ) > 0.5f )
						{
							AngularImpulse angVel;
							pActiveList[i]->GetImplicitVelocity( NULL, &angVel );
							float proj = DotProduct( angVel, targetAxis ) * Sign( deltaTargetAngle );
							if ( proj < ( fabsf( deltaTargetAngle ) * cl_phys_block_fraction.GetFloat() ) )
							{
								bBlocked = true;
								//Msg("%s was rot blocked %.3f proj %.3f!\n", pEntity->GetClassname(), deltaTargetAngle, proj );
							}
						}

						if ( bBlocked )
						{
							C_BaseEntity *pBlocker = FindPhysicsBlocker( pActiveList[i] );
							if ( pBlocker )
							{
								if ( IsBlockedShouldDisableCollisions( pEntity ) )
								{
									PhysDisableEntityCollisions( pEntity, pBlocker );
									pActiveList[i]->RecheckContactPoints();
									// GetClassname returns a pointer to the same buffer always!
									//Msg("%s blocked !", pEntity->GetClassname() ); Msg("by %s\n", pBlocker->GetClassname() );
								}
							}
						}
					}
				}
			}
		}
	}

	Assert( g_ThreadedPhysicsCalls.Count() == 0 );
	g_ThreadedPhysicsCalls.CallQueued();

#if 0
	if ( cl_visualize_physics_shadows.GetBool() )
	{
		int entityCount = NUM_ENT_ENTRIES;
		for ( int i = 0; i < entityCount; i++ )
		{
			IClientEntity *pClientEnt = cl_entitylist->GetClientEntity( i );
			if ( !pClientEnt )
				continue;
			C_BaseEntity *pEntity = pClientEnt->GetBaseEntity();
			if ( !pEntity )
				continue;

			Vector pos;
			QAngle angle;
			IPhysicsObject *pObj = pEntity->VPhysicsGetObject();
			if ( !pObj || !pObj->GetShadowController() )
				continue;

			pObj->GetShadowPosition( &pos, &angle );
			debugoverlay->AddBoxOverlay( pos, pEntity->CollisionProp()->OBBMins(), pEntity->CollisionProp()->OBBMaxs(), angle, 255, 255, 0, 32, 0 );
			char tmp[256];
			V_snprintf( tmp, sizeof( tmp ), "%s, (%s)\n", pEntity->GetClassname(), VecToString( angle ) );
			debugoverlay->AddTextOverlay( pos, 0, tmp );
		}
	}
#endif
	// flush bbox operations on physics objects
	UpdateDirtySpatialPartitionEntities();
	g_Collisions.BufferTouchEvents( false );
	g_Collisions.FrameUpdate();
	physicssound::PlayImpactSounds( m_impactSounds );
}


// JAY: Threaded vphysics on client
static ConVar vphysics_client_threaded("vphysics_client_threaded", "1");
static ConVar vphysics_client_threaded_min_cpus( "vphysics_client_threaded_min_cpus", "4", FCVAR_DEVELOPMENTONLY );

void CallPhysicsSimulate()
{
	g_PhysicsSystem.PhysicsSimulateStart();
}

void PhysicsStartFrame()
{
	if( g_pPhysics2 )
	{
		g_pPhysics2->OnFrameEvent( PHYSICS2_FRAME_LOCK_JOB_POOLS );
	}

	if( vphysics_client_threaded.GetBool() && physenv && ( IsX360() || GetCPUInformation()->m_nLogicalProcessors >= vphysics_client_threaded_min_cpus.GetInt() ) )
	{
		g_pThreadedPreSimulation = &g_ThreadedPhysicsCalls;
		ClientEntityList().QueueDeletes( true );
	}
}

void PhysicsBeginSimulation()
{
	if ( g_pThreadedPreSimulation )
	{
		g_pThreadedPreSimulation = NULL;
		// flush bbox operations on physics objects
		UpdateDirtySpatialPartitionEntities();
		g_SimulationQueue.DisableQueue( false );
		CreatePhysThreadPool();

		// don't queue anything else here
		g_pAsyncPhysicsJob = new CFunctorJob( CreateFunctor( CallPhysicsSimulate ), "CallPhysicsSimulate" );
		g_pPhysThreadPool->AddJob( g_pAsyncPhysicsJob );
	}
	else
	{
		Assert(!g_pAsyncPhysicsJob);
		g_PhysicsSystem.PhysicsSimulateStart();
		g_PhysicsSystem.PhysicsSimulateFinish();
		g_SimulationQueue.DisableQueue( true );
		g_SimulationQueue.CallQueued();
	}
}

void PhysicsGatherResults()
{
	VPROF_BUDGET( "CPhysicsSystem::PhysicsGatherResults", VPROF_BUDGETGROUP_PHYSICS );
	if ( g_pAsyncPhysicsJob )
	{
		g_pAsyncPhysicsJob->WaitForFinishAndRelease();
		g_pAsyncPhysicsJob = NULL;
		g_PhysicsSystem.PhysicsSimulateFinish();
		g_SimulationQueue.DisableQueue( true );
		g_SimulationQueue.CallQueued();
		ClientEntityList().QueueDeletes( false );
	}
}

bool PhysicsIsQueued()
{
	return g_pAsyncPhysicsJob != NULL ? true : false;
}


CCollisionEvent::CCollisionEvent( void )
{
}

void CCollisionEvent::ObjectSound( int index, vcollisionevent_t *pEvent )
{
	IPhysicsObject *pObject = pEvent->pObjects[index];
	if ( !pObject || pObject->IsStatic() )
		return;

	float speed = pEvent->collisionSpeed * pEvent->collisionSpeed;
	int surfaceProps = pEvent->surfaceProps[index];

	void *pGameData = pObject->GetGameData();

	if ( pGameData )
	{
		float volume = speed * ( 1.0f / ( 320.0f * 320.0f ) );	// max volume at 320 in/s

		if ( volume > 1.0f )
			volume = 1.0f;

		if ( surfaceProps >= 0 )
		{
			g_PhysicsSystem.AddImpactSound( pGameData, pObject, surfaceProps, pEvent->surfaceProps[!index], volume, speed );
		}
	}
}

void CCollisionEvent::PostCollision( vcollisionevent_t *pEvent )
{
	CallbackContext callback( this );
	if ( pEvent->deltaCollisionTime > 0.1f && pEvent->collisionSpeed > 70 )
	{
		ObjectSound( 0, pEvent );
		ObjectSound( 1, pEvent );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCollisionEvent::FrameUpdate( void )
{
	UpdateFrictionSounds();
	UpdateTouchEvents();
	UpdateFluidEvents();
	UpdatePenetrateEvents();
}

void CCollisionEvent::LevelShutdown()
{
	m_penetrateEvents.RemoveAll();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCollisionEvent::UpdateTouchEvents( void )
{
	// Turn on buffering in case new touch events occur during processing
	bool bOldTouchEvents = m_bBufferTouchEvents;
	m_bBufferTouchEvents = true;
	for ( int i = 0; i < m_touchEvents.Count(); i++ )
	{
		const touchevent_t &event = m_touchEvents[i];
		if ( event.touchType == TOUCH_START )
		{
			DispatchStartTouch( event.pEntity0, event.pEntity1, event.endPoint, event.normal );
		}
		else
		{
			// TOUCH_END
			DispatchEndTouch( event.pEntity0, event.pEntity1 );
		}
	}

	m_touchEvents.RemoveAll();
	m_bBufferTouchEvents = bOldTouchEvents;
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pEntity0 -
//			*pEntity1 -
//			touchType -
//-----------------------------------------------------------------------------
void CCollisionEvent::AddTouchEvent( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1, int touchType, const Vector &point, const Vector &normal )
{
	if ( !pEntity0 || !pEntity1 )
		return;

	int index = m_touchEvents.AddToTail();
	touchevent_t &event = m_touchEvents[index];
	event.pEntity0 = pEntity0;
	event.pEntity1 = pEntity1;
	event.touchType = touchType;
	event.endPoint = point;
	event.normal = normal;
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pObject1 -
//			*pObject2 -
//			*pTouchData -
//-----------------------------------------------------------------------------
void CCollisionEvent::StartTouch( IPhysicsObject *pObject1, IPhysicsObject *pObject2, IPhysicsCollisionData *pTouchData )
{
	CallbackContext callback( this );
	C_BaseEntity *pEntity1 = static_cast<C_BaseEntity *>( pObject1->GetGameData() );
	C_BaseEntity *pEntity2 = static_cast<C_BaseEntity *>( pObject2->GetGameData() );

	if ( !pEntity1 || !pEntity2 )
		return;

	Vector endPoint, normal;
	pTouchData->GetContactPoint( endPoint );
	pTouchData->GetSurfaceNormal( normal );
	if ( !m_bBufferTouchEvents )
	{
		DispatchStartTouch( pEntity1, pEntity2, endPoint, normal );
	}
	else
	{
		AddTouchEvent( pEntity1, pEntity2, TOUCH_START, endPoint, normal );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pEntity0 -
//			*pEntity1 -
//-----------------------------------------------------------------------------
void CCollisionEvent::DispatchStartTouch( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1, const Vector &point, const Vector &normal )
{
	trace_t trace;
	memset( &trace, 0, sizeof( trace ) );
	trace.endpos = point;
	trace.plane.dist = DotProduct( point, normal );
	trace.plane.normal = normal;

	// NOTE: This sets up the touch list for both entities, no call to pEntity1 is needed
	pEntity0->PhysicsMarkEntitiesAsTouchingEventDriven( pEntity1, trace );
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pObject1 -
//			*pObject2 -
//			*pTouchData -
//-----------------------------------------------------------------------------
void CCollisionEvent::EndTouch( IPhysicsObject *pObject1, IPhysicsObject *pObject2, IPhysicsCollisionData *pTouchData )
{
	CallbackContext callback( this );
	C_BaseEntity *pEntity1 = static_cast<C_BaseEntity *>( pObject1->GetGameData() );
	C_BaseEntity *pEntity2 = static_cast<C_BaseEntity *>( pObject2->GetGameData() );

	if ( !pEntity1 || !pEntity2 )
		return;

	if ( !m_bBufferTouchEvents )
	{
		DispatchEndTouch( pEntity1, pEntity2 );
	}
	else
	{
		AddTouchEvent( pEntity1, pEntity2, TOUCH_END, vec3_origin, vec3_origin );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pEntity0 -
//			*pEntity1 -
//-----------------------------------------------------------------------------
void CCollisionEvent::DispatchEndTouch( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1 )
{
	// frees the event-driven touchlinks
	pEntity0->PhysicsNotifyOtherOfUntouch( pEntity0, pEntity1 );
	pEntity1->PhysicsNotifyOtherOfUntouch( pEntity1, pEntity0 );
}

// NOTE: This assumes entity pointers are sorted to simplify search!
void CCollisionEvent::FindOrAddPenetrateEvent( C_BaseEntity *pEntity0, C_BaseEntity *pEntity1 )
{
	int count = m_penetrateEvents.Count();
	for ( int i = 0; i < count; i++ )
	{
		if ( m_penetrateEvents[i].pEntity0 == pEntity0 && m_penetrateEvents[i].pEntity1 == pEntity1 )
		{
			m_penetrateEvents[i].timeStamp = gpGlobals->curtime;
			return;
		}
	}
	int index = m_penetrateEvents.AddToTail();
	m_penetrateEvents[index].pEntity0 = pEntity0;
	m_penetrateEvents[index].pEntity1 = pEntity1;
	m_penetrateEvents[index].startTime = gpGlobals->curtime;
	m_penetrateEvents[index].timeStamp = gpGlobals->curtime;
}

// NOTE: This assumes entity pointers are sorted to simplify search!
void CCollisionEvent::UpdatePenetrateEvents()
{
	const float MAX_PENETRATION_TIME = 3.0f;

	for ( int i = m_penetrateEvents.Count() - 1; i >= 0; --i )
	{
		float timeSincePenetration = gpGlobals->curtime - m_penetrateEvents[i].timeStamp;
		if ( timeSincePenetration > 0.1f )
		{
			m_penetrateEvents.FastRemove( i );
			continue;
		}
		float timeInPenetration = m_penetrateEvents[i].timeStamp - m_penetrateEvents[i].startTime;
		// it's been too long, just give up and disable collisions
		if ( timeInPenetration > MAX_PENETRATION_TIME )
		{
			PhysDisableEntityCollisions( m_penetrateEvents[i].pEntity0, m_penetrateEvents[i].pEntity1 );
			m_penetrateEvents.FastRemove( i );
			continue;
		}
	}
}

void CCollisionEvent::Friction( IPhysicsObject *pObject, float energy, int surfaceProps, int surfacePropsHit, IPhysicsCollisionData *pData )
{
	CallbackContext callback( this );
	if ( energy < 0.05f || surfaceProps < 0 )
		return;

	//Get our friction information
	Vector vecPos, vecVel;
	pData->GetContactPoint( vecPos );
	pObject->GetVelocityAtPoint( vecPos, &vecVel );

	CBaseEntity *pEntity = reinterpret_cast<CBaseEntity *>( pObject->GetGameData() );

	if ( pEntity  )
	{
		// TERROR: cut down on dust/sounds playing
		if ( pEntity->m_bClientSideRagdoll )
			return;

		friction_t *pFriction = g_Collisions.FindFriction( pEntity );

		if ( ( gpGlobals->maxClients > 1 ) && pFriction && pFriction->pObject )
		{
			// in MP mode play sound and effects once every 500 msecs,
			// no ongoing updates, takes too much bandwidth
			if ( ( pFriction->flLastEffectTime + 0.5f ) > gpGlobals->curtime )
			{
				pFriction->flLastUpdateTime = gpGlobals->curtime;
				return;
			}
		}

		PhysFrictionSound( pEntity, pObject, energy, surfaceProps, surfacePropsHit );
	}

	PhysFrictionEffect( vecPos, vecVel, energy, surfaceProps, surfacePropsHit );
}

friction_t *CCollisionEvent::FindFriction( CBaseEntity *pObject )
{
	friction_t *pFree = NULL;

	for ( int i = 0; i < ARRAYSIZE( m_current ); i++ )
	{
		if ( !m_current[i].pObject && !pFree )
			pFree = &m_current[i];

		if ( m_current[i].pObject == pObject )
			return &m_current[i];
	}

	return pFree;
}

void CCollisionEvent::ShutdownFriction( friction_t &friction )
{
//	Msg( "Scrape Stop %s \n", STRING(friction.pObject->m_iClassname) );
	CSoundEnvelopeController::GetController().SoundDestroy( friction.patch );
	friction.patch = NULL;
	friction.pObject = NULL;
}

void CCollisionEvent::UpdateFrictionSounds( void )
{
	for ( int i = 0; i < ARRAYSIZE( m_current ); i++ )
	{
		if ( m_current[i].patch )
		{
			if ( m_current[i].flLastUpdateTime < ( gpGlobals->curtime - 0.1f ) )
			{
				// friction wasn't updated the last 100msec, assume fiction finished
				ShutdownFriction( m_current[i] );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : &matrix -
//			&normal -
// Output : static int
//-----------------------------------------------------------------------------
static int BestAxisMatchingNormal( matrix3x4_t &matrix, const Vector &normal )
{
	float bestDot = -1;
	int best = 0;
	for ( int i = 0; i < 3; i++ )
	{
		Vector tmp;
		MatrixGetColumn( matrix, i, tmp );
		float dot = fabs( DotProduct( tmp, normal ) );
		if ( dot > bestDot )
		{
			bestDot = dot;
			best = i;
		}
	}

	return best;
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pFluid -
//			*pObject -
//			*pEntity -
//-----------------------------------------------------------------------------
void PhysicsSplash( IPhysicsFluidController *pFluid, IPhysicsObject *pObject, CBaseEntity *pEntity )
{
	//FIXME: For now just allow ragdolls for E3 - jdw
	if ( ( pObject->GetGameFlags() & FVPHYSICS_PART_OF_RAGDOLL ) == false )
		return;

	Vector velocity;
	pObject->GetVelocity( &velocity, NULL );

	float impactSpeed = velocity.Length();

	if ( impactSpeed < 25.0f )
		return;

	Vector normal;
	float dist;
	pFluid->GetSurfacePlane( &normal, &dist );

	matrix3x4_t &matrix = pEntity->EntityToWorldTransform();

	// Find the local axis that best matches the water surface normal
	int bestAxis = BestAxisMatchingNormal( matrix, normal );

	Vector tangent, binormal;
	MatrixGetColumn( matrix, ( bestAxis + 1 ) % 3, tangent );
	binormal = CrossProduct( normal, tangent );
	VectorNormalize( binormal );
	tangent = CrossProduct( binormal, normal );
	VectorNormalize( tangent );

	// Now we have a basis tangent to the surface that matches the object's local orientation as well as possible
	// compute an OBB using this basis

	// Get object extents in basis
	Vector tanPts[2], binPts[2];
	tanPts[0] = physcollision->CollideGetExtent( pObject->GetCollide(), pEntity->GetAbsOrigin(), pEntity->GetAbsAngles(), -tangent );
	tanPts[1] = physcollision->CollideGetExtent( pObject->GetCollide(), pEntity->GetAbsOrigin(), pEntity->GetAbsAngles(), tangent );
	binPts[0] = physcollision->CollideGetExtent( pObject->GetCollide(), pEntity->GetAbsOrigin(), pEntity->GetAbsAngles(), -binormal );
	binPts[1] = physcollision->CollideGetExtent( pObject->GetCollide(), pEntity->GetAbsOrigin(), pEntity->GetAbsAngles(), binormal );

	// now compute the centered bbox
	float mins[2], maxs[2], center[2], extents[2];
	mins[0] = DotProduct( tanPts[0], tangent );
	maxs[0] = DotProduct( tanPts[1], tangent );

	mins[1] = DotProduct( binPts[0], binormal );
	maxs[1] = DotProduct( binPts[1], binormal );

	center[0] = 0.5 * ( mins[0] + maxs[0] );
	center[1] = 0.5 * ( mins[1] + maxs[1] );

	extents[0] = maxs[0] - center[0];
	extents[1] = maxs[1] - center[1];

	Vector centerPoint = center[0] * tangent + center[1] * binormal + dist * normal;

	Vector axes[2];
	axes[0] = ( maxs[0] - center[0] ) * tangent;
	axes[1] = ( maxs[1] - center[1] ) * binormal;

	// visualize OBB hit
	/*
	Vector corner1 = centerPoint - axes[0] - axes[1];
	Vector corner2 = centerPoint + axes[0] - axes[1];
	Vector corner3 = centerPoint + axes[0] + axes[1];
	Vector corner4 = centerPoint - axes[0] + axes[1];
	NDebugOverlay::Line( corner1, corner2, 0, 0, 255, false, 10 );
	NDebugOverlay::Line( corner2, corner3, 0, 0, 255, false, 10 );
	NDebugOverlay::Line( corner3, corner4, 0, 0, 255, false, 10 );
	NDebugOverlay::Line( corner4, corner1, 0, 0, 255, false, 10 );
	*/

	Vector	corner[4];

	corner[0] = centerPoint - axes[0] - axes[1];
	corner[1] = centerPoint + axes[0] - axes[1];
	corner[2] = centerPoint + axes[0] + axes[1];
	corner[3] = centerPoint - axes[0] + axes[1];

	int contents = enginetrace->GetPointContents( centerPoint - Vector( 0, 0, 2 ), MASK_WATER );

	bool bInSlime = ( contents & CONTENTS_SLIME ) ? true : false;

	Vector	color = vec3_origin;
	float	luminosity = 1.0f;

	if ( !bInSlime )
	{
		// Get our lighting information
		FX_GetSplashLighting( centerPoint + ( normal * 8.0f ), &color, &luminosity );
	}

	if ( impactSpeed > 150 )
	{
		if ( bInSlime )
		{
			FX_GunshotSlimeSplash( centerPoint, normal, random->RandomFloat( 8, 10 ) );
		}
		else
		{
			FX_GunshotSplash( centerPoint, normal, random->RandomFloat( 8, 10 ) );
		}
	}
	else if ( !bInSlime )
	{
		FX_WaterRipple( centerPoint, 1.5f, &color, 1.5f, luminosity );
	}

	int		splashes = 4;
	Vector	point;

	for ( int i = 0; i < splashes; i++ )
	{
		point = RandomVector( -32.0f, 32.0f );
		point[2] = 0.0f;

		point += corner[i];

		if ( impactSpeed > 150 )
		{
			if ( bInSlime )
			{
				FX_GunshotSlimeSplash( centerPoint, normal, random->RandomFloat( 4, 6 ) );
			}
			else
			{
				FX_GunshotSplash( centerPoint, normal, random->RandomFloat( 4, 6 ) );
			}
		}
		else if ( !bInSlime )
		{
			FX_WaterRipple( point, random->RandomFloat( 0.25f, 0.5f ), &color, luminosity, random->RandomFloat( 0.5f, 1.0f ) );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CCollisionEvent::UpdateFluidEvents( void )
{
	for ( int i = m_fluidEvents.Count() - 1; i >= 0; --i )
	{
		if ( ( gpGlobals->curtime - m_fluidEvents[i].impactTime ) > FLUID_TIME_MAX )
		{
			m_fluidEvents.FastRemove( i );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pEntity -
// Output : float
//-----------------------------------------------------------------------------
float CCollisionEvent::DeltaTimeSinceLastFluid( CBaseEntity *pEntity )
{
	for ( int i = m_fluidEvents.Count() - 1; i >= 0; --i )
	{
		if ( m_fluidEvents[i].hEntity.Get() == pEntity )
		{
			return gpGlobals->curtime - m_fluidEvents[i].impactTime;
		}
	}

	int index = m_fluidEvents.AddToTail();
	m_fluidEvents[index].hEntity = pEntity;
	m_fluidEvents[index].impactTime = gpGlobals->curtime;
	return FLUID_TIME_MAX;
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : *pObject -
//			*pFluid -
//-----------------------------------------------------------------------------
void CCollisionEvent::FluidStartTouchGuts( IPhysicsObject *pObject, IPhysicsFluidController *pFluid )
{
	CallbackContext callback( this );
	if ( ( pObject == NULL ) || ( pFluid == NULL ) )
		return;

	CBaseEntity *pEntity = static_cast<CBaseEntity *>( pObject->GetGameData() );

	if ( pEntity )
	{
		float timeSinceLastCollision = DeltaTimeSinceLastFluid( pEntity );

		if ( timeSinceLastCollision < 0.5f )
			return;

		PhysicsSplash( pFluid, pObject, pEntity );
	}
}

IPhysicsObject *GetWorldPhysObject ( void )
{
	return g_PhysWorldObject;
}

void PhysFrictionSound( CBaseEntity *pEntity, IPhysicsObject *pObject, const char *pSoundName, HSOUNDSCRIPTHANDLE& handle, float flVolume )
{
	if ( !pEntity )
		return;

	// cut out the quiet sounds
	// UNDONE: Separate threshold for starting a sound vs. continuing?
	flVolume = clamp( flVolume, 0.0f, 1.0f );
	if ( flVolume > ( 1.0f / 128.0f ) )
	{
		friction_t *pFriction = g_Collisions.FindFriction( pEntity );
		if ( !pFriction )
			return;

		CSoundParameters params;
		if ( !CBaseEntity::GetParametersForSound( pSoundName, handle, params, NULL ) )
			return;

		if ( !pFriction->pObject )
		{
			// don't create really quiet scrapes
			if ( params.volume * flVolume <= 0.1f )
				return;

			pFriction->pObject = pEntity;
			CPASAttenuationFilter filter( pEntity, params.soundlevel );
			int entindex = pEntity->entindex();

			// clientside created entites doesn't have a valid entindex, let 'world' play the sound for them
			if ( entindex < 0 )
				entindex = 0;

			pFriction->patch = CSoundEnvelopeController::GetController().SoundCreate(
			                       filter, entindex, CHAN_BODY, pSoundName, params.soundlevel );
			CSoundEnvelopeController::GetController().Play( pFriction->patch, params.volume * flVolume, params.pitch );
		}
		else
		{
			float pitch = ( flVolume * ( params.pitchhigh - params.pitchlow ) ) + params.pitchlow;
			CSoundEnvelopeController::GetController().SoundChangeVolume( pFriction->patch, params.volume * flVolume, 0.1f );
			CSoundEnvelopeController::GetController().SoundChangePitch( pFriction->patch, pitch, 0.1f );
		}

		pFriction->flLastUpdateTime = gpGlobals->curtime;
		pFriction->flLastEffectTime = gpGlobals->curtime;
	}
}

void PhysCleanupFrictionSounds( CBaseEntity *pEntity )
{
	friction_t *pFriction = g_Collisions.FindFriction( pEntity );
	if ( pFriction && pFriction->patch )
	{
		g_Collisions.ShutdownFriction( *pFriction );
	}
}

float PhysGetNextSimTime()
{
	return ( physenv ? physenv->GetSimulationTime() : g_pPhys2World->GetSimulationTime() ) + gpGlobals->frametime * cl_phys_timescale.GetFloat();
}

float PhysGetSyncCreateTime()
{
	float nextTime = physenv ? physenv->GetNextFrameTime() : g_pPhys2World->GetNextFrameTime() ;
	float simTime = PhysGetNextSimTime();
	if ( nextTime < simTime )
	{
		// The next simulation frame begins before the end of this frame
		// so create physics objects at that time so that they will reach the current
		// position at curtime.  Otherwise the physics object will simulate forward from curtime
		// and pop into the future a bit at this point of transition
		return gpGlobals->curtime + nextTime - simTime;
	}
	return gpGlobals->curtime;
}


void VPhysicsShadowUpdateHierarchy( C_BaseEntity *pEntity, IPhysicsObject *pObject, const Vector &vPosition, const QAngle &angles, float flArrivalTime )
{
	CUtlVector< C_BaseEntity * > childUpdateList;
	for ( C_BaseEntity *pChild = pEntity->FirstMoveChild(); pChild; pChild = pChild->NextMovePeer() )
	{
		IPhysicsObject *pChildPhys = pChild->VPhysicsGetObject();
		if ( pChildPhys && pChildPhys->GetShadowController() )
		{
			childUpdateList.AddToTail( pChild );
		}
	}

	if ( childUpdateList.Count() )
	{
		ALIGN16 matrix3x4_t matParent ALIGN16_POST;
		AngleMatrix( angles, vPosition, matParent );
		for ( int i = 0; i < childUpdateList.Count(); i++ )
		{
			ALIGN16 matrix3x4_t matTransform ALIGN16_POST;
			ALIGN16 matrix3x4_t matEntityToParent ALIGN16_POST;
			Vector vChildOrg;
			QAngle childAngles;

			C_BaseEntity *pChild = childUpdateList[i];
			IPhysicsObject *pChildPhys = pChild->VPhysicsGetObject();
			AngleMatrix( pChild->GetNetworkAngles(), pChild->GetNetworkOrigin(), matEntityToParent );
			ConcatTransforms( matParent, matEntityToParent, matTransform );
			MatrixAngles( matTransform, childAngles, vChildOrg );
			pChildPhys->UpdateShadow( vChildOrg, childAngles, false, flArrivalTime );
		}
	}

	C_BaseEntity *pParent = pEntity->GetMoveParent();
	if ( pParent )
	{
		ALIGN16 matrix3x4_t matEntityToParent ALIGN16_POST;
		AngleMatrix( angles, matEntityToParent );
		MatrixSetColumn( vPosition, 3, matEntityToParent );

		// concatenate with our parent's transform
		ALIGN16 matrix3x4_t matParentTransform ALIGN16_POST;
		MatrixCopy( pParent->EntityToWorldTransform(), matParentTransform );
		if ( !pParent->GetMoveParent() )
		{
			MatrixSetColumn( pParent->GetNetworkOrigin(), 3, matParentTransform );
		}
		ALIGN16 matrix3x4_t matTransform ALIGN16_POST;
		ConcatTransforms( matParentTransform, matEntityToParent, matTransform );
		Vector vAbsPosition;
		QAngle absAngles;
		MatrixAngles( matTransform, absAngles, vAbsPosition );
		pEntity->VPhysicsGetObject()->UpdateShadow( vAbsPosition, absAngles, false, flArrivalTime );
	}
	else
	{
		pEntity->VPhysicsGetObject()->UpdateShadow( vPosition, angles, false, flArrivalTime );
	}
}


void VPhysicsShadowDataChanged( bool bCreate, C_BaseEntity *pEntity )
{
	// client-side vphysics shadow management
	if ( bCreate && !pEntity->VPhysicsGetObject() && !( pEntity->GetSolidFlags() & FSOLID_NOT_SOLID ) )
	{
		if ( pEntity->GetSolid() != SOLID_BSP )
		{
			pEntity->SetSolid( SOLID_VPHYSICS );
		}
		if ( pEntity->GetSolidFlags() & FSOLID_NOT_MOVEABLE )
		{
			pEntity->VPhysicsInitStatic();
		}
		else
		{
			pEntity->VPhysicsInitShadow( false, false );
		}
		pEntity->CollisionRulesChanged();
	}
	else if ( pEntity->VPhysicsGetObject() && !pEntity->VPhysicsGetObject()->IsStatic() )
	{
		float flCurrentSimTime = 0.0f;
		float flNextSimTime = 0.0f;
		if ( pEntity->VPhysicsGetObject()->GetPhysics2Actor() )
		{
			flCurrentSimTime = g_pPhys2World->GetSimulationTime();
			flNextSimTime = g_pPhys2World->GetNextFrameTime();
		}
		else
		{
			flCurrentSimTime = physenv->GetSimulationTime();
			flNextSimTime = physenv->GetNextFrameTime();
		}

		float interpTime = pEntity->GetInterpolationAmount( LATCH_SIMULATION_VAR );
		// this is the client time the network origin will become the entity's render origin
		float schedTime = pEntity->m_flSimulationTime + interpTime;
		// how far is that from now
		float deltaTime = schedTime - gpGlobals->curtime;
		// Compute that time on the client vphysics clock
		float physTime = flCurrentSimTime + deltaTime;
		// arrival time is relative to the next tick
		float flArrivalTime = physTime - flNextSimTime;
		if ( flArrivalTime < 0 )
			flArrivalTime = 0;
		VPhysicsShadowUpdateHierarchy( pEntity, pEntity->VPhysicsGetObject(), pEntity->GetNetworkOrigin(), pEntity->GetNetworkAngles(), flArrivalTime );
	}
}


