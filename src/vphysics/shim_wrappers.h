// Thin 2019 wrappers for the stock constraint, spring, controller and key parser objects. They
// carry no state except the stock pointer, the game data the wrapper keeps for constraints, and
// the reverse adapters handed to the stock module.

#ifndef VPHYSICS_SHIM_WRAPPERS_H
#define VPHYSICS_SHIM_WRAPPERS_H
#ifdef _WIN32
#pragma once
#endif

#include "shim_common.h"
#include "shim_object.h"

namespace vps
{

class CPhysicsConstraintShim : public IPhysicsConstraint
{
public:
	CPhysicsConstraintShim( CPhysicsEnvironmentShim *pEnvironment, stock::IPhysicsConstraint *pConstraint );

	stock::IPhysicsConstraint *StockConstraint() const { return m_pStock; }

	virtual void Activate() override { m_pStock->Activate(); }

	virtual void Deactivate() override { m_pStock->Deactivate(); }

	virtual void SetGameData( void *gameData ) override { m_pGameData = gameData; }

	virtual void *GetGameData() const override { return m_pGameData; }

	virtual IPhysicsObject *GetReferenceObject() const override
	{
		return CPhysicsObjectShim::FromStock( m_pStock->GetReferenceObject() );
	}

	virtual IPhysicsObject *GetAttachedObject() const override
	{
		return CPhysicsObjectShim::FromStock( m_pStock->GetAttachedObject() );
	}

	virtual void SetLinearMotor( float speed, float maxLinearImpulse ) override
	{
		m_pStock->SetLinearMotor( speed, maxLinearImpulse );
	}

	virtual void SetAngularMotor( float rotSpeed, float maxAngularImpulse ) override
	{
		m_pStock->SetAngularMotor( rotSpeed, maxAngularImpulse );
	}

	virtual void UpdateRagdollTransforms( const matrix3x4_t &constraintToReference,
	    const matrix3x4_t &constraintToAttached ) override
	{
		m_pStock->UpdateRagdollTransforms( constraintToReference, constraintToAttached );
	}

	virtual bool GetConstraintTransform( matrix3x4_t *pConstraintToReference,
	    matrix3x4_t *pConstraintToAttached ) const override
	{
		return m_pStock->GetConstraintTransform( pConstraintToReference, pConstraintToAttached );
	}

	virtual bool GetConstraintParams( constraint_breakableparams_t *pParams ) const override
	{
		return m_pStock->GetConstraintParams(
		    reinterpret_cast<stock::constraint_breakableparams_t *>( pParams ) );
	}

	virtual void OutputDebugInfo() override { m_pStock->OutputDebugInfo(); }

private:
	CPhysicsEnvironmentShim *m_pEnvironment;
	stock::IPhysicsConstraint *m_pStock;
	void *m_pGameData;
};

class CPhysicsConstraintGroupShim : public IPhysicsConstraintGroup
{
public:
	explicit CPhysicsConstraintGroupShim( stock::IPhysicsConstraintGroup *pGroup ) : m_pStock( pGroup ) {}

	stock::IPhysicsConstraintGroup *StockGroup() const { return m_pStock; }

	virtual void Activate() override { m_pStock->Activate(); }

	virtual bool IsInErrorState() override { return m_pStock->IsInErrorState(); }

	virtual void ClearErrorState() override { m_pStock->ClearErrorState(); }

	virtual void GetErrorParams( constraint_groupparams_t *pParams ) override
	{
		m_pStock->GetErrorParams( reinterpret_cast<stock::constraint_groupparams_t *>( pParams ) );
	}

	virtual void SetErrorParams( const constraint_groupparams_t &params ) override
	{
		m_pStock->SetErrorParams( *reinterpret_cast<const stock::constraint_groupparams_t *>( &params ) );
	}

	virtual void SolvePenetration( IPhysicsObject *pObj0, IPhysicsObject *pObj1 ) override
	{
		m_pStock->SolvePenetration( pObj0 ? static_cast<CPhysicsObjectShim *>( pObj0 )->StockObject() : NULL,
		    pObj1 ? static_cast<CPhysicsObjectShim *>( pObj1 )->StockObject() : NULL );
	}

private:
	stock::IPhysicsConstraintGroup *m_pStock;
};

class CPhysicsSpringShim : public IPhysicsSpring
{
public:
	explicit CPhysicsSpringShim( stock::IPhysicsSpring *pSpring ) : m_pStock( pSpring ) {}

	stock::IPhysicsSpring *StockSpring() const { return m_pStock; }

	virtual void GetEndpoints( Vector *worldPositionStart, Vector *worldPositionEnd ) override
	{
		m_pStock->GetEndpoints( worldPositionStart, worldPositionEnd );
	}

	virtual void SetSpringConstant( float flSpringContant ) override
	{
		m_pStock->SetSpringConstant( flSpringContant );
	}

	virtual void SetSpringDamping( float flSpringDamping ) override { m_pStock->SetSpringDamping( flSpringDamping ); }

	virtual void SetSpringLength( float flSpringLenght ) override { m_pStock->SetSpringLength( flSpringLenght ); }

	virtual IPhysicsObject *GetStartObject() override
	{
		return CPhysicsObjectShim::FromStock( m_pStock->GetStartObject() );
	}

	virtual IPhysicsObject *GetEndObject() override
	{
		return CPhysicsObjectShim::FromStock( m_pStock->GetEndObject() );
	}

private:
	stock::IPhysicsSpring *m_pStock;
};

class CPhysicsMotionEventAdapter;
class CPhysicsPlayerControllerEventAdapter;

class CPhysicsMotionControllerShim : public IPhysicsMotionController
{
public:
	CPhysicsMotionControllerShim( CPhysicsEnvironmentShim *pEnvironment, IMotionEvent *pHandler );
	virtual ~CPhysicsMotionControllerShim();

	CPhysicsMotionControllerShim *Attach( stock::IPhysicsMotionController *pController )
	{
		m_pStock = pController;
		return this;
	}

	stock::IPhysicsMotionController *StockController() const { return m_pStock; }

	CPhysicsMotionEventAdapter *EventAdapter() const { return m_pEventAdapter; }

	virtual void SetEventHandler( IMotionEvent *handler ) override;

	virtual void AttachObject( IPhysicsObject *pObject, bool checkIfAlreadyAttached ) override
	{
		m_pStock->AttachObject( pObject ? static_cast<CPhysicsObjectShim *>( pObject )->StockObject() : NULL,
		    checkIfAlreadyAttached );
	}

	virtual void DetachObject( IPhysicsObject *pObject ) override
	{
		m_pStock->DetachObject( pObject ? static_cast<CPhysicsObjectShim *>( pObject )->StockObject() : NULL );
	}

	virtual int CountObjects() override { return m_pStock->CountObjects(); }

	virtual void GetObjects( IPhysicsObject **pObjectList ) override;

	virtual void ClearObjects() override { m_pStock->ClearObjects(); }

	virtual void WakeObjects() override { m_pStock->WakeObjects(); }

	virtual void SetPriority( priority_t priority ) override
	{
		m_pStock->SetPriority( static_cast<stock::IPhysicsMotionController::priority_t>( priority ) );
	}

private:
	CPhysicsEnvironmentShim *m_pEnvironment;
	stock::IPhysicsMotionController *m_pStock;
	CPhysicsMotionEventAdapter *m_pEventAdapter;
	CUtlVector<stock::IPhysicsObject *> m_Objects;
};

class CPhysicsPlayerControllerShim : public IPhysicsPlayerController
{
public:
	CPhysicsPlayerControllerShim( CPhysicsEnvironmentShim *pEnvironment,
	    stock::IPhysicsPlayerController *pController );
	virtual ~CPhysicsPlayerControllerShim();

	stock::IPhysicsPlayerController *StockController() const { return m_pStock; }

	virtual void Update( const Vector &position, const Vector &velocity, float secondsToArrival, bool onground,
	    IPhysicsObject *ground ) override
	{
		m_pStock->Update( position, velocity, secondsToArrival, onground,
		    ground ? static_cast<CPhysicsObjectShim *>( ground )->StockObject() : NULL );
	}

	virtual void SetEventHandler( IPhysicsPlayerControllerEvent *handler ) override;

	virtual bool IsInContact() override { return m_pStock->IsInContact(); }

	virtual void MaxSpeed( const Vector &maxVelocity ) override { m_pStock->MaxSpeed( maxVelocity ); }

	virtual void SetObject( IPhysicsObject *pObject ) override
	{
		m_pStock->SetObject( pObject ? static_cast<CPhysicsObjectShim *>( pObject )->StockObject() : NULL );
	}

	virtual int GetShadowPosition( Vector *position, QAngle *angles ) override
	{
		return m_pStock->GetShadowPosition( position, angles );
	}

	virtual void StepUp( float height ) override { m_pStock->StepUp( height ); }

	virtual void Jump() override { m_pStock->Jump(); }

	virtual void GetShadowVelocity( Vector *velocity ) override { m_pStock->GetShadowVelocity( velocity ); }

	virtual IPhysicsObject *GetObject() override { return CPhysicsObjectShim::FromStock( m_pStock->GetObject() ); }

	virtual void GetLastImpulse( Vector *pOut ) override { m_pStock->GetLastImpulse( pOut ); }

	virtual void SetPushMassLimit( float maxPushMass ) override { m_pStock->SetPushMassLimit( maxPushMass ); }

	virtual void SetPushSpeedLimit( float maxPushSpeed ) override { m_pStock->SetPushSpeedLimit( maxPushSpeed ); }

	virtual float GetPushMassLimit() override { return m_pStock->GetPushMassLimit(); }

	virtual float GetPushSpeedLimit() override { return m_pStock->GetPushSpeedLimit(); }

	virtual bool WasFrozen() override { return m_pStock->WasFrozen(); }

	virtual uint32 GetContactState( uint16 nGameFlags ) override { return 0; }

private:
	CPhysicsEnvironmentShim *m_pEnvironment;
	stock::IPhysicsPlayerController *m_pStock;
	CPhysicsPlayerControllerEventAdapter *m_pEventAdapter;
};

class CPhysicsVehicleControllerShim : public IPhysicsVehicleController
{
public:
	explicit CPhysicsVehicleControllerShim( stock::IPhysicsVehicleController *pController )
	    : m_pStock( pController )
	{
	}

	stock::IPhysicsVehicleController *StockController() const { return m_pStock; }

	virtual void Update( float dt, vehicle_controlparams_t &controls ) override
	{
		m_pStock->Update( dt, *reinterpret_cast<stock::vehicle_controlparams_t *>( &controls ) );
	}

	virtual const vehicle_operatingparams_t &GetOperatingParams() override
	{
		return *reinterpret_cast<const vehicle_operatingparams_t *>( &m_pStock->GetOperatingParams() );
	}

	virtual const vehicleparams_t &GetVehicleParams() override
	{
		return *reinterpret_cast<const vehicleparams_t *>( &m_pStock->GetVehicleParams() );
	}

	virtual vehicleparams_t &GetVehicleParamsForChange() override
	{
		return *reinterpret_cast<vehicleparams_t *>( &m_pStock->GetVehicleParamsForChange() );
	}

	virtual float UpdateBooster( float dt ) override { return m_pStock->UpdateBooster( dt ); }

	virtual int GetWheelCount() override { return m_pStock->GetWheelCount(); }

	virtual IPhysicsObject *GetWheel( int index ) override
	{
		return CPhysicsObjectShim::FromStock( m_pStock->GetWheel( index ) );
	}

	virtual bool GetWheelContactPoint( int index, Vector *pContactPoint, int *pSurfaceProps ) override
	{
		return m_pStock->GetWheelContactPoint( index, pContactPoint, pSurfaceProps );
	}

	virtual void SetSpringLength( int wheelIndex, float length ) override
	{
		m_pStock->SetSpringLength( wheelIndex, length );
	}

	virtual void SetWheelFriction( int wheelIndex, float friction ) override
	{
		m_pStock->SetWheelFriction( wheelIndex, friction );
	}

	virtual void OnVehicleEnter() override { m_pStock->OnVehicleEnter(); }

	virtual void OnVehicleExit() override { m_pStock->OnVehicleExit(); }

	virtual void SetEngineDisabled( bool bDisable ) override { m_pStock->SetEngineDisabled( bDisable ); }

	virtual bool IsEngineDisabled() override { return m_pStock->IsEngineDisabled(); }

	virtual void GetCarSystemDebugData( vehicle_debugcarsystem_t &debugCarSystem ) override
	{
		m_pStock->GetCarSystemDebugData( *reinterpret_cast<stock::vehicle_debugcarsystem_t *>( &debugCarSystem ) );
	}

	virtual void VehicleDataReload() override { m_pStock->VehicleDataReload(); }

private:
	stock::IPhysicsVehicleController *m_pStock;
};

// Forwards unknown keys of a stock ParseSolid to the 2019 handler, keeping the two solid_t layouts
// in step: the stock parser writes the stock struct, the handler writes the 2019 one.
class CStockSolidKeyHandler : public stock::IVPhysicsKeyHandler
{
public:
	void Begin( solid_t *pSolid, stock::solid_t *pStockSolid, ::IVPhysicsKeyHandler *pHandler )
	{
		m_pSolid = pSolid;
		m_pStockSolid = pStockSolid;
		m_pHandler = pHandler;
	}

	virtual void ParseKeyValue( void *pData, const char *pKey, const char *pValue ) override;
	virtual void SetDefaults( void *pData ) override;

private:
	void SyncTo2019();
	void SyncToStock();

	solid_t *m_pSolid = NULL;
	stock::solid_t *m_pStockSolid = NULL;
	::IVPhysicsKeyHandler *m_pHandler = NULL;
};

class CVPhysicsKeyParserShim : public IVPhysicsKeyParser
{
public:
	CVPhysicsKeyParserShim( stock::IPhysicsCollision *pCollision, stock::IVPhysicsKeyParser *pParser )
	    : m_pStockCollision( pCollision ), m_pStock( pParser )
	{
	}

	// Frees through the stock collision that created the parser, then this wrapper.
	void Destroy();

	virtual const char *GetCurrentBlockName() override { return m_pStock->GetCurrentBlockName(); }

	virtual bool Finished() override { return m_pStock->Finished(); }

	virtual void ParseSolid( solid_t *pSolid, IVPhysicsKeyHandler *unknownKeyHandler ) override;

	virtual void ParseFluid( fluid_t *pFluid, IVPhysicsKeyHandler *unknownKeyHandler ) override
	{
		m_pStock->ParseFluid( reinterpret_cast<stock::fluid_t *>( pFluid ),
		    reinterpret_cast<stock::IVPhysicsKeyHandler *>( unknownKeyHandler ) );
	}

	virtual void ParseRagdollConstraint( constraint_ragdollparams_t *pConstraint,
	    IVPhysicsKeyHandler *unknownKeyHandler ) override
	{
		m_pStock->ParseRagdollConstraint(
		    reinterpret_cast<stock::constraint_ragdollparams_t *>( pConstraint ),
		    reinterpret_cast<stock::IVPhysicsKeyHandler *>( unknownKeyHandler ) );
	}

	virtual void ParseSurfaceTable( int *table, IVPhysicsKeyHandler *unknownKeyHandler ) override
	{
		m_pStock->ParseSurfaceTable( table, reinterpret_cast<stock::IVPhysicsKeyHandler *>( unknownKeyHandler ) );
	}

	virtual void ParseCustom( void *pCustom, IVPhysicsKeyHandler *unknownKeyHandler ) override
	{
		m_pStock->ParseCustom( pCustom, reinterpret_cast<stock::IVPhysicsKeyHandler *>( unknownKeyHandler ) );
	}

	virtual void ParseVehicle( vehicleparams_t *pVehicle, IVPhysicsKeyHandler *unknownKeyHandler ) override
	{
		m_pStock->ParseVehicle( reinterpret_cast<stock::vehicleparams_t *>( pVehicle ),
		    reinterpret_cast<stock::IVPhysicsKeyHandler *>( unknownKeyHandler ) );
	}

	virtual void SkipBlock() override { m_pStock->SkipBlock(); }

	// 2019-only blocks the stock parser has no key handler for.
	virtual void ParseCollisionRules( ragdollcollisionrules_t *pRules,
	    IVPhysicsKeyHandler *unknownKeyHandler ) override
	{
		m_pStock->SkipBlock();
	}

	virtual void ParseRagdollAnimatedFriction( ragdollanimatedfriction_t *pFriction,
	    IVPhysicsKeyHandler *unknownKeyHandler ) override
	{
		m_pStock->SkipBlock();
	}

private:
	stock::IPhysicsCollision *m_pStockCollision;
	stock::IVPhysicsKeyParser *m_pStock;
	CStockSolidKeyHandler m_SolidHandler;
};

} // namespace vps

#endif // VPHYSICS_SHIM_WRAPPERS_H
