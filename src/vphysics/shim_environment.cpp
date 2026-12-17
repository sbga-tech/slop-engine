// Environment wrapper: object creation and destruction, the reverse adapters installed on the
// stock environment, and the 2019-only methods.

#include "shim_environment.h"

#include "shim_collision.h"
#include "shim_wrappers.h"

namespace vps
{

CPhysicsEnvironmentShim::CPhysicsEnvironmentShim( stock::IPhysicsEnvironment *pEnvironment )
    : m_pStock( pEnvironment ),
      m_bQueueDeleteObject( false ),
      m_AlternateGravity( 0.0f, 0.0f, 0.0f ),
      m_bHasAlternateGravity( false ),
      m_pCollisionEvent( new CPhysicsCollisionEventAdapter( NULL ) ),
      m_pObjectEvent( new CPhysicsObjectEventAdapter( NULL ) ),
      m_pConstraintEvent( new CPhysicsConstraintEventAdapter( NULL ) ),
      m_pCollisionSolver( new CPhysicsCollisionSolverAdapter( NULL ) )
{
}

CPhysicsEnvironmentShim::~CPhysicsEnvironmentShim()
{
	delete m_pCollisionEvent;
	delete m_pObjectEvent;
	delete m_pConstraintEvent;
	delete m_pCollisionSolver;

	// Objects still registered or queued die with the stock environment; only the wrappers are ours.
	for ( int i = 0; i < m_Objects.Count(); i++ )
	{
		delete m_Objects[i];
	}
	m_Objects.RemoveAll();
	DeleteDeadObjects();
}

void CPhysicsEnvironmentShim::AddObject( CPhysicsObjectShim *pObject )
{
	m_Objects.AddToTail( pObject );
}

void CPhysicsEnvironmentShim::RemoveObject( CPhysicsObjectShim *pObject )
{
	m_Objects.FindAndRemove( pObject );
}

void CPhysicsEnvironmentShim::SetDebugOverlay( CreateInterfaceFn debugOverlayFactory )
{
	m_pStock->SetDebugOverlay( debugOverlayFactory );
}

IVPhysicsDebugOverlay *CPhysicsEnvironmentShim::GetDebugOverlay()
{
	return reinterpret_cast<IVPhysicsDebugOverlay *>( m_pStock->GetDebugOverlay() );
}

IPhysicsObject *CPhysicsEnvironmentShim::CreatePolyObject( const CPhysCollide *pCollisionModel, int materialIndex,
    const Vector &position, const QAngle &angles, objectparams_t *pParams )
{
	Assert( pParams );

	CPhysicsObjectShim *pObject = new CPhysicsObjectShim( this, pParams->pGameData );

	stock::objectparams_t stockParams;
	ObjectParamsToStock( *pParams, stockParams );
	stockParams.pGameData = pObject;

	stock::IPhysicsObject *pStock = m_pStock->CreatePolyObject( ToStock( pCollisionModel ), materialIndex,
	    position, angles, &stockParams );
	if ( !pStock )
	{
		delete pObject;
		return NULL;
	}

	return pObject->Attach( pStock );
}

IPhysicsObject *CPhysicsEnvironmentShim::CreatePolyObjectStatic( const CPhysCollide *pCollisionModel,
    int materialIndex, const Vector &position, const QAngle &angles, objectparams_t *pParams )
{
	Assert( pParams );

	CPhysicsObjectShim *pObject = new CPhysicsObjectShim( this, pParams->pGameData );

	stock::objectparams_t stockParams;
	ObjectParamsToStock( *pParams, stockParams );
	stockParams.pGameData = pObject;

	stock::IPhysicsObject *pStock = m_pStock->CreatePolyObjectStatic( ToStock( pCollisionModel ), materialIndex,
	    position, angles, &stockParams );
	if ( !pStock )
	{
		delete pObject;
		return NULL;
	}

	return pObject->Attach( pStock );
}

IPhysicsObject *CPhysicsEnvironmentShim::CreateSphereObject( float radius, int materialIndex,
    const Vector &position, const QAngle &angles, objectparams_t *pParams, bool isStatic )
{
	Assert( pParams );

	CPhysicsObjectShim *pObject = new CPhysicsObjectShim( this, pParams->pGameData );

	stock::objectparams_t stockParams;
	ObjectParamsToStock( *pParams, stockParams );
	stockParams.pGameData = pObject;

	stock::IPhysicsObject *pStock = m_pStock->CreateSphereObject( radius, materialIndex, position, angles,
	    &stockParams, isStatic );
	if ( !pStock )
	{
		delete pObject;
		return NULL;
	}

	return pObject->Attach( pStock );
}

void CPhysicsEnvironmentShim::DestroyObject( IPhysicsObject *pObject )
{
	if ( !pObject )
	{
		return;
	}

	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pObject );
	stock::IPhysicsObject *pStock = pShim->StockObject();

	RemoveObject( pShim );
	m_pStock->DestroyObject( pStock );

	// The stock environment defers the delete exactly in these two cases.
	if ( m_bQueueDeleteObject || m_pStock->IsInSimulation() )
	{
		m_DeadObjects.AddToTail( pShim );
	}
	else
	{
		delete pShim;
	}
}

IPhysicsFluidController *CPhysicsEnvironmentShim::CreateFluidController( IPhysicsObject *pFluidObject,
    fluidparams_t *pParams )
{
	stock::fluidparams_t stockParams;
	FluidParamsToStock( *pParams, stockParams );

	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pFluidObject );
	return reinterpret_cast<IPhysicsFluidController *>(
	    m_pStock->CreateFluidController( pShim ? pShim->StockObject() : NULL, &stockParams ) );
}

void CPhysicsEnvironmentShim::DestroyFluidController( IPhysicsFluidController *pFluidController )
{
	m_pStock->DestroyFluidController(
	    reinterpret_cast<stock::IPhysicsFluidController *>( pFluidController ) );
}

IPhysicsSpring *CPhysicsEnvironmentShim::CreateSpring( IPhysicsObject *pObjectStart, IPhysicsObject *pObjectEnd,
    springparams_t *pParams )
{
	stock::springparams_t stockParams;
	SpringParamsToStock( *pParams, stockParams );

	CPhysicsObjectShim *pStart = static_cast<CPhysicsObjectShim *>( pObjectStart );
	CPhysicsObjectShim *pEnd = static_cast<CPhysicsObjectShim *>( pObjectEnd );

	stock::IPhysicsSpring *pSpring = m_pStock->CreateSpring( pStart ? pStart->StockObject() : NULL,
	    pEnd ? pEnd->StockObject() : NULL, &stockParams );
	return pSpring ? new CPhysicsSpringShim( pSpring ) : NULL;
}

void CPhysicsEnvironmentShim::DestroySpring( IPhysicsSpring *pSpring )
{
	CPhysicsSpringShim *pShim = static_cast<CPhysicsSpringShim *>( pSpring );
	if ( !pShim )
	{
		return;
	}

	m_pStock->DestroySpring( pShim->StockSpring() );
	delete pShim;
}

IPhysicsConstraint *CPhysicsEnvironmentShim::CreateRagdollConstraint( IPhysicsObject *pReferenceObject,
    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_ragdollparams_t &ragdoll )
{
	CPhysicsObjectShim *pReference = static_cast<CPhysicsObjectShim *>( pReferenceObject );
	CPhysicsObjectShim *pAttached = static_cast<CPhysicsObjectShim *>( pAttachedObject );
	CPhysicsConstraintGroupShim *pGroupShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );

	stock::IPhysicsConstraint *pConstraint = m_pStock->CreateRagdollConstraint(
	    pReference ? pReference->StockObject() : NULL, pAttached ? pAttached->StockObject() : NULL,
	    pGroupShim ? pGroupShim->StockGroup() : NULL,
	    *reinterpret_cast<const stock::constraint_ragdollparams_t *>( &ragdoll ) );
	return pConstraint ? new CPhysicsConstraintShim( this, pConstraint ) : NULL;
}

IPhysicsConstraint *CPhysicsEnvironmentShim::CreateHingeConstraint( IPhysicsObject *pReferenceObject,
    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_hingeparams_t &hinge )
{
	CPhysicsObjectShim *pReference = static_cast<CPhysicsObjectShim *>( pReferenceObject );
	CPhysicsObjectShim *pAttached = static_cast<CPhysicsObjectShim *>( pAttachedObject );
	CPhysicsConstraintGroupShim *pGroupShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );

	stock::IPhysicsConstraint *pConstraint = m_pStock->CreateHingeConstraint(
	    pReference ? pReference->StockObject() : NULL, pAttached ? pAttached->StockObject() : NULL,
	    pGroupShim ? pGroupShim->StockGroup() : NULL,
	    *reinterpret_cast<const stock::constraint_hingeparams_t *>( &hinge ) );
	return pConstraint ? new CPhysicsConstraintShim( this, pConstraint ) : NULL;
}

IPhysicsConstraint *CPhysicsEnvironmentShim::CreateFixedConstraint( IPhysicsObject *pReferenceObject,
    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_fixedparams_t &fixed )
{
	CPhysicsObjectShim *pReference = static_cast<CPhysicsObjectShim *>( pReferenceObject );
	CPhysicsObjectShim *pAttached = static_cast<CPhysicsObjectShim *>( pAttachedObject );
	CPhysicsConstraintGroupShim *pGroupShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );

	stock::IPhysicsConstraint *pConstraint = m_pStock->CreateFixedConstraint(
	    pReference ? pReference->StockObject() : NULL, pAttached ? pAttached->StockObject() : NULL,
	    pGroupShim ? pGroupShim->StockGroup() : NULL,
	    *reinterpret_cast<const stock::constraint_fixedparams_t *>( &fixed ) );
	return pConstraint ? new CPhysicsConstraintShim( this, pConstraint ) : NULL;
}

IPhysicsConstraint *CPhysicsEnvironmentShim::CreateSlidingConstraint( IPhysicsObject *pReferenceObject,
    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_slidingparams_t &sliding )
{
	CPhysicsObjectShim *pReference = static_cast<CPhysicsObjectShim *>( pReferenceObject );
	CPhysicsObjectShim *pAttached = static_cast<CPhysicsObjectShim *>( pAttachedObject );
	CPhysicsConstraintGroupShim *pGroupShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );

	stock::IPhysicsConstraint *pConstraint = m_pStock->CreateSlidingConstraint(
	    pReference ? pReference->StockObject() : NULL, pAttached ? pAttached->StockObject() : NULL,
	    pGroupShim ? pGroupShim->StockGroup() : NULL,
	    *reinterpret_cast<const stock::constraint_slidingparams_t *>( &sliding ) );
	return pConstraint ? new CPhysicsConstraintShim( this, pConstraint ) : NULL;
}

IPhysicsConstraint *CPhysicsEnvironmentShim::CreateBallsocketConstraint( IPhysicsObject *pReferenceObject,
    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup,
    const constraint_ballsocketparams_t &ballsocket )
{
	CPhysicsObjectShim *pReference = static_cast<CPhysicsObjectShim *>( pReferenceObject );
	CPhysicsObjectShim *pAttached = static_cast<CPhysicsObjectShim *>( pAttachedObject );
	CPhysicsConstraintGroupShim *pGroupShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );

	stock::IPhysicsConstraint *pConstraint = m_pStock->CreateBallsocketConstraint(
	    pReference ? pReference->StockObject() : NULL, pAttached ? pAttached->StockObject() : NULL,
	    pGroupShim ? pGroupShim->StockGroup() : NULL,
	    *reinterpret_cast<const stock::constraint_ballsocketparams_t *>( &ballsocket ) );
	return pConstraint ? new CPhysicsConstraintShim( this, pConstraint ) : NULL;
}

IPhysicsConstraint *CPhysicsEnvironmentShim::CreatePulleyConstraint( IPhysicsObject *pReferenceObject,
    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_pulleyparams_t &pulley )
{
	CPhysicsObjectShim *pReference = static_cast<CPhysicsObjectShim *>( pReferenceObject );
	CPhysicsObjectShim *pAttached = static_cast<CPhysicsObjectShim *>( pAttachedObject );
	CPhysicsConstraintGroupShim *pGroupShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );

	stock::IPhysicsConstraint *pConstraint = m_pStock->CreatePulleyConstraint(
	    pReference ? pReference->StockObject() : NULL, pAttached ? pAttached->StockObject() : NULL,
	    pGroupShim ? pGroupShim->StockGroup() : NULL,
	    *reinterpret_cast<const stock::constraint_pulleyparams_t *>( &pulley ) );
	return pConstraint ? new CPhysicsConstraintShim( this, pConstraint ) : NULL;
}

IPhysicsConstraint *CPhysicsEnvironmentShim::CreateLengthConstraint( IPhysicsObject *pReferenceObject,
    IPhysicsObject *pAttachedObject, IPhysicsConstraintGroup *pGroup, const constraint_lengthparams_t &length )
{
	CPhysicsObjectShim *pReference = static_cast<CPhysicsObjectShim *>( pReferenceObject );
	CPhysicsObjectShim *pAttached = static_cast<CPhysicsObjectShim *>( pAttachedObject );
	CPhysicsConstraintGroupShim *pGroupShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );

	stock::IPhysicsConstraint *pConstraint = m_pStock->CreateLengthConstraint(
	    pReference ? pReference->StockObject() : NULL, pAttached ? pAttached->StockObject() : NULL,
	    pGroupShim ? pGroupShim->StockGroup() : NULL,
	    *reinterpret_cast<const stock::constraint_lengthparams_t *>( &length ) );
	return pConstraint ? new CPhysicsConstraintShim( this, pConstraint ) : NULL;
}

void CPhysicsEnvironmentShim::DestroyConstraint( IPhysicsConstraint *pConstraint )
{
	if ( pConstraint )
	{
		DestroyWrappedConstraint( pConstraint );
	}
}

IPhysicsConstraintGroup *CPhysicsEnvironmentShim::CreateConstraintGroup(
    const constraint_groupparams_t &groupParams )
{
	stock::IPhysicsConstraintGroup *pGroup = m_pStock->CreateConstraintGroup(
	    *reinterpret_cast<const stock::constraint_groupparams_t *>( &groupParams ) );
	return pGroup ? new CPhysicsConstraintGroupShim( pGroup ) : NULL;
}

void CPhysicsEnvironmentShim::DestroyConstraintGroup( IPhysicsConstraintGroup *pGroup )
{
	if ( pGroup )
	{
		DestroyWrappedConstraintGroup( pGroup );
	}
}

IPhysicsShadowController *CPhysicsEnvironmentShim::CreateShadowController( IPhysicsObject *pObject,
    bool allowTranslation, bool allowRotation )
{
	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pObject );
	return reinterpret_cast<IPhysicsShadowController *>( m_pStock->CreateShadowController(
	    pShim ? pShim->StockObject() : NULL, allowTranslation, allowRotation ) );
}

void CPhysicsEnvironmentShim::DestroyShadowController( IPhysicsShadowController *pController )
{
	m_pStock->DestroyShadowController( reinterpret_cast<stock::IPhysicsShadowController *>( pController ) );
}

IPhysicsPlayerController *CPhysicsEnvironmentShim::CreatePlayerController( IPhysicsObject *pObject )
{
	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pObject );
	stock::IPhysicsPlayerController *pController = m_pStock->CreatePlayerController(
	    pShim ? pShim->StockObject() : NULL );
	return pController ? new CPhysicsPlayerControllerShim( this, pController ) : NULL;
}

void CPhysicsEnvironmentShim::DestroyPlayerController( IPhysicsPlayerController *pController )
{
	if ( pController )
	{
		DestroyWrappedPlayerController( pController );
	}
}

IPhysicsMotionController *CPhysicsEnvironmentShim::CreateMotionController( IMotionEvent *pHandler )
{
	CPhysicsMotionControllerShim *pShim = new CPhysicsMotionControllerShim( this, pHandler );
	stock::IPhysicsMotionController *pController = m_pStock->CreateMotionController( pShim->EventAdapter() );
	if ( !pController )
	{
		delete pShim;
		return NULL;
	}

	return pShim->Attach( pController );
}

void CPhysicsEnvironmentShim::DestroyMotionController( IPhysicsMotionController *pController )
{
	if ( pController )
	{
		DestroyWrappedMotionController( pController );
	}
}

IPhysicsVehicleController *CPhysicsEnvironmentShim::CreateVehicleController( IPhysicsObject *pVehicleBodyObject,
    const vehicleparams_t &params, unsigned int nVehicleType, IPhysicsGameTrace *pGameTrace )
{
	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pVehicleBodyObject );

	// IPhysicsGameTrace is passed through unchanged; the vehicle code is the only caller.
	stock::IPhysicsVehicleController *pController = m_pStock->CreateVehicleController(
	    pShim ? pShim->StockObject() : NULL,
	    *reinterpret_cast<const stock::vehicleparams_t *>( &params ), nVehicleType,
	    reinterpret_cast<stock::IPhysicsGameTrace *>( pGameTrace ) );
	return pController ? new CPhysicsVehicleControllerShim( pController ) : NULL;
}

void CPhysicsEnvironmentShim::DestroyVehicleController( IPhysicsVehicleController *pController )
{
	if ( pController )
	{
		DestroyWrappedVehicleController( pController );
	}
}

void CPhysicsEnvironmentShim::SetCollisionSolver( IPhysicsCollisionSolver *pSolver )
{
	m_pCollisionSolver->SetSolver( pSolver );
	m_pStock->SetCollisionSolver( pSolver ? m_pCollisionSolver : NULL );
}

void CPhysicsEnvironmentShim::Simulate( float deltaTime )
{
	ApplyAlternateGravity( deltaTime );
	m_pStock->Simulate( deltaTime );

	// Without the queue the stock environment flushes what it deferred during the step before returning.
	if ( !m_bQueueDeleteObject )
	{
		DeleteDeadObjects();
	}
}

void CPhysicsEnvironmentShim::CleanupDeleteList()
{
	m_pStock->CleanupDeleteList();
	DeleteDeadObjects();
}

void CPhysicsEnvironmentShim::EnableDeleteQueue( bool enable )
{
	m_bQueueDeleteObject = enable;
	m_pStock->EnableDeleteQueue( enable );
}

void CPhysicsEnvironmentShim::DeleteDeadObjects()
{
	for ( int i = 0; i < m_DeadObjects.Count(); i++ )
	{
		delete m_DeadObjects[i];
	}
	m_DeadObjects.RemoveAll();
}

void CPhysicsEnvironmentShim::ApplyAlternateGravity( float deltaTime )
{
	if ( !m_bHasAlternateGravity )
	{
		return;
	}

	// The SDK gravity controller also damps motion. Keep it active so buoyancy can't keep
	// launching ragdolls out of the water, and supply only the missing acceleration.
	Vector gravity;
	m_pStock->GetGravity( &gravity );
	const Vector deltaVelocity = ( m_AlternateGravity - gravity ) * deltaTime;

	for ( int i = 0; i < m_Objects.Count(); i++ )
	{
		CPhysicsObjectShim *pObject = m_Objects[i];
		stock::IPhysicsObject *pStock = pObject->StockObject();

		// Solver gravity only acts on simulated cores; the impulse would wake a sleeping object every frame,
		// so ragdolls at rest could never go to sleep.
		if ( !pObject->UsesAlternateGravity() || pStock->IsAsleep() || !pStock->IsGravityEnabled() )
		{
			continue;
		}

		pStock->ApplyForceCenter( deltaVelocity * pStock->GetMass() );
	}
}

void CPhysicsEnvironmentShim::SetCollisionEventHandler( IPhysicsCollisionEvent *pCollisionEvents )
{
	m_pCollisionEvent->SetEvent( pCollisionEvents );
	m_pStock->SetCollisionEventHandler( pCollisionEvents ? m_pCollisionEvent : NULL );
}

void CPhysicsEnvironmentShim::SetObjectEventHandler( IPhysicsObjectEvent *pObjectEvents )
{
	m_pObjectEvent->SetEvent( pObjectEvents );
	m_pStock->SetObjectEventHandler( pObjectEvents ? m_pObjectEvent : NULL );
}

void CPhysicsEnvironmentShim::SetConstraintEventHandler( IPhysicsConstraintEvent *pConstraintEvents )
{
	m_pConstraintEvent->SetEvent( pConstraintEvents );
	m_pStock->SetConstraintEventHandler( pConstraintEvents ? m_pConstraintEvent : NULL );
}

void CPhysicsEnvironmentShim::GetActiveObjects( IPhysicsObject **pOutputObjectList ) const
{
	int nCount = m_pStock->GetActiveObjectCount();
	m_StockObjectList.SetCount( nCount );
	if ( nCount )
	{
		m_pStock->GetActiveObjects( m_StockObjectList.Base() );
	}

	for ( int i = 0; i < nCount; i++ )
	{
		pOutputObjectList[i] = CPhysicsObjectShim::FromStock( m_StockObjectList[i] );
	}
}

const IPhysicsObject **CPhysicsEnvironmentShim::GetObjectList( int *pOutputObjectCount ) const
{
	int nCount = 0;
	const stock::IPhysicsObject **ppStockObjects = m_pStock->GetObjectList( &nCount );

	m_ObjectList.SetCount( nCount );
	for ( int i = 0; i < nCount; i++ )
	{
		m_ObjectList[i] = CPhysicsObjectShim::FromStock( ppStockObjects[i] );
	}

	*pOutputObjectCount = nCount;
	return m_ObjectList.Base();
}

bool CPhysicsEnvironmentShim::TransferObject( IPhysicsObject *pObject,
    IPhysicsEnvironment *pDestinationEnvironment )
{
	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pObject );
	CPhysicsEnvironmentShim *pDestination = static_cast<CPhysicsEnvironmentShim *>( pDestinationEnvironment );

	if ( !m_pStock->TransferObject( pShim->StockObject(), pDestination->StockEnvironment() ) )
	{
		return false;
	}

	RemoveObject( pShim );
	pDestination->AddObject( pShim );
	pShim->SetEnvironment( pDestination );
	return true;
}

void CPhysicsEnvironmentShim::TraceRay( const Ray_t &ray, unsigned int fMask, IPhysicsTraceFilter *pTraceFilter,
    trace_t *pTrace )
{
	stock::Ray_t stockRay;
	RayToStock( ray, stockRay );

	m_TraceFilterAdapter.SetFilter( pTraceFilter );

	stock::CGameTrace stockTrace;
	m_pStock->TraceRay( stockRay, fMask, pTraceFilter ? &m_TraceFilterAdapter : NULL, &stockTrace );
	TraceFromStock( stockTrace, *pTrace );
}

void CPhysicsEnvironmentShim::SweepCollideable( const CPhysCollide *pCollide, const Vector &vecAbsStart,
    const Vector &vecAbsEnd, const QAngle &vecAngles, unsigned int fMask, IPhysicsTraceFilter *pTraceFilter,
    trace_t *pTrace )
{
	m_TraceFilterAdapter.SetFilter( pTraceFilter );

	stock::CGameTrace stockTrace;
	m_pStock->SweepCollideable( ToStock( pCollide ), vecAbsStart, vecAbsEnd, vecAngles, fMask,
	    pTraceFilter ? &m_TraceFilterAdapter : NULL, &stockTrace );
	TraceFromStock( stockTrace, *pTrace );
}

void CPhysicsEnvironmentShim::GetPerformanceSettings( physics_performanceparams_t *pOutput ) const
{
	m_pStock->GetPerformanceSettings( reinterpret_cast<stock::physics_performanceparams_t *>( pOutput ) );
}

void CPhysicsEnvironmentShim::SetPerformanceSettings( const physics_performanceparams_t *pSettings )
{
	m_pStock->SetPerformanceSettings(
	    reinterpret_cast<const stock::physics_performanceparams_t *>( pSettings ) );
}

void CPhysicsEnvironmentShim::ReadStats( physics_stats_t *pOutput )
{
	m_pStock->ReadStats( reinterpret_cast<stock::physics_stats_t *>( pOutput ) );
}

unsigned int CPhysicsEnvironmentShim::GetObjectSerializeSize( IPhysicsObject *pObject ) const
{
	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pObject );
	return m_pStock->GetObjectSerializeSize( pShim->StockObject() );
}

void CPhysicsEnvironmentShim::SerializeObjectToBuffer( IPhysicsObject *pObject, unsigned char *pBuffer,
    unsigned int bufferSize )
{
	CPhysicsObjectShim *pShim = static_cast<CPhysicsObjectShim *>( pObject );
	m_pStock->SerializeObjectToBuffer( pShim->StockObject(), pBuffer, bufferSize );
}

IPhysicsObject *CPhysicsEnvironmentShim::UnserializeObjectFromBuffer( void *pGameData, unsigned char *pBuffer,
    unsigned int bufferSize, bool enableCollisions )
{
	CPhysicsObjectShim *pObject = new CPhysicsObjectShim( this, pGameData );

	stock::IPhysicsObject *pStock = m_pStock->UnserializeObjectFromBuffer( pObject, pBuffer, bufferSize,
	    enableCollisions );
	if ( !pStock )
	{
		delete pObject;
		return NULL;
	}

	return pObject->Attach( pStock );
}

void CPhysicsEnvironmentShim::ForceObjectsToSleep( IPhysicsObject **pList, int listCount )
{
	for ( int i = 0; i < listCount; i++ )
	{
		if ( pList[i] )
		{
			pList[i]->Sleep();
		}
	}
}

void CPhysicsEnvironmentShim::DestroyWrappedConstraint( IPhysicsConstraint *pConstraint )
{
	CPhysicsConstraintShim *pShim = static_cast<CPhysicsConstraintShim *>( pConstraint );
	m_pStock->DestroyConstraint( pShim->StockConstraint() );
	delete pShim;
}

void CPhysicsEnvironmentShim::DestroyWrappedConstraintGroup( IPhysicsConstraintGroup *pGroup )
{
	CPhysicsConstraintGroupShim *pShim = static_cast<CPhysicsConstraintGroupShim *>( pGroup );
	m_pStock->DestroyConstraintGroup( pShim->StockGroup() );
	delete pShim;
}

void CPhysicsEnvironmentShim::DestroyWrappedMotionController( IPhysicsMotionController *pController )
{
	CPhysicsMotionControllerShim *pShim = static_cast<CPhysicsMotionControllerShim *>( pController );
	m_pStock->DestroyMotionController( pShim->StockController() );
	delete pShim;
}

void CPhysicsEnvironmentShim::DestroyWrappedPlayerController( IPhysicsPlayerController *pController )
{
	CPhysicsPlayerControllerShim *pShim = static_cast<CPhysicsPlayerControllerShim *>( pController );
	m_pStock->DestroyPlayerController( pShim->StockController() );
	delete pShim;
}

void CPhysicsEnvironmentShim::DestroyWrappedVehicleController( IPhysicsVehicleController *pController )
{
	CPhysicsVehicleControllerShim *pShim = static_cast<CPhysicsVehicleControllerShim *>( pController );
	m_pStock->DestroyVehicleController( pShim->StockController() );
	delete pShim;
}

} // namespace vps
