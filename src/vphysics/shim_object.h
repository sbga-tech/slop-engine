// 2019 IPhysicsObject in front of a stock SDK 2013 object. The stock object's game data holds
// the wrapper and the wrapper holds the game's pointer, so stock -> wrapper is one load and the
// game data the game sees never changes.

#ifndef VPHYSICS_SHIM_OBJECT_H
#define VPHYSICS_SHIM_OBJECT_H
#ifdef _WIN32
#pragma once
#endif

#include "shim_common.h"

namespace vps
{

class CPhysicsFrictionSnapshotShim;
class CPhysicsEnvironmentShim;

class CPhysicsObjectShim : public IPhysicsObject
{
public:
	CPhysicsObjectShim( CPhysicsEnvironmentShim *pEnvironment, void *pGameData );

	// The environment owns the stock object; this only binds and unbinds the wrapper.
	CPhysicsObjectShim *Attach( stock::IPhysicsObject *pObject );

	stock::IPhysicsObject *StockObject() const { return m_pStock; }

	// Reverse lookup for every stock -> 2019 direction: the stock game data is the wrapper.
	static CPhysicsObjectShim *FromStock( const stock::IPhysicsObject *pObject )
	{
		return pObject ? static_cast<CPhysicsObjectShim *>( pObject->GetGameData() ) : NULL;
	}

	bool UsesAlternateGravity() const { return m_bUseAlternateGravity; }

	void SetEnvironment( CPhysicsEnvironmentShim *pEnvironment ) { m_pEnvironment = pEnvironment; }

	virtual bool IsStatic() const override { return m_pStock->IsStatic(); }

	virtual bool IsAsleep() const override { return m_pStock->IsAsleep(); }

	virtual bool IsTrigger() const override { return m_pStock ? m_pStock->IsTrigger() : false; }

	virtual bool IsFluid() const override { return m_pStock->IsFluid(); }

	virtual bool IsHinged() const override { return m_pStock->IsHinged(); }

	virtual bool IsCollisionEnabled() const override { return m_pStock->IsCollisionEnabled(); }

	virtual bool IsGravityEnabled() const override { return m_pStock->IsGravityEnabled(); }

	virtual bool IsDragEnabled() const override { return m_pStock->IsDragEnabled(); }

	virtual bool IsMotionEnabled() const override { return m_pStock->IsMotionEnabled(); }

	virtual bool IsMoveable() const override { return m_pStock ? m_pStock->IsMoveable() : false; }

	virtual bool IsAttachedToConstraint( bool bExternalOnly ) const override
	{
		return m_pStock->IsAttachedToConstraint( bExternalOnly );
	}

	virtual void EnableCollisions( bool enable ) override { m_pStock->EnableCollisions( enable ); }

	virtual void EnableGravity( bool enable ) override { m_pStock->EnableGravity( enable ); }

	virtual void EnableDrag( bool enable ) override { m_pStock->EnableDrag( enable ); }

	virtual void EnableMotion( bool enable ) override { m_pStock->EnableMotion( enable ); }

	virtual void SetGameData( void *pGameData ) override { m_pGameData = pGameData; }

	virtual void *GetGameData() const override { return m_pGameData; }

	virtual void SetGameFlags( unsigned short userFlags ) override { m_pStock->SetGameFlags( userFlags ); }

	// The stock core runs collision filtering while it is still creating the object, before Attach()
	// binds m_pStock; queries that can reach the game during that window answer as a fresh object.
	virtual unsigned short GetGameFlags() const override { return m_pStock ? m_pStock->GetGameFlags() : 0; }

	virtual void SetGameIndex( unsigned short gameIndex ) override { m_pStock->SetGameIndex( gameIndex ); }

	virtual unsigned short GetGameIndex() const override { return m_pStock ? m_pStock->GetGameIndex() : 0; }

	virtual void SetCallbackFlags( unsigned short callbackflags ) override
	{
		m_pStock->SetCallbackFlags( callbackflags );
	}

	virtual unsigned short GetCallbackFlags() const override { return m_pStock ? m_pStock->GetCallbackFlags() : 0; }

	virtual void Wake() override { m_pStock->Wake(); }

	virtual void Sleep() override { m_pStock->Sleep(); }

	virtual void RecheckCollisionFilter() override { m_pStock->RecheckCollisionFilter(); }

	virtual void RecheckContactPoints( bool bSearchForNewContacts = false ) override
	{
		m_pStock->RecheckContactPoints();
	}

	virtual void SetMass( float mass ) override { m_pStock->SetMass( mass ); }

	virtual float GetMass() const override { return m_pStock->GetMass(); }

	virtual float GetInvMass() const override { return m_pStock->GetInvMass(); }

	virtual Vector GetInertia() const override { return m_pStock->GetInertia(); }

	virtual Vector GetInvInertia() const override { return m_pStock->GetInvInertia(); }

	virtual void SetInertia( const Vector &inertia ) override { m_pStock->SetInertia( inertia ); }

	virtual void SetDamping( const float *speed, const float *rot ) override
	{
		m_pStock->SetDamping( speed, rot );
	}

	virtual void GetDamping( float *speed, float *rot ) const override { m_pStock->GetDamping( speed, rot ); }

	virtual void SetDragCoefficient( float *pDrag, float *pAngularDrag ) override
	{
		m_pStock->SetDragCoefficient( pDrag, pAngularDrag );
	}

	virtual void SetBuoyancyRatio( float ratio ) override { m_pStock->SetBuoyancyRatio( ratio ); }

	virtual int GetMaterialIndex() const override { return m_pStock->GetMaterialIndex(); }

	virtual void SetMaterialIndex( int materialIndex ) override { m_pStock->SetMaterialIndex( materialIndex ); }

	virtual unsigned int GetContents() const override { return m_pStock ? m_pStock->GetContents() : 0; }

	virtual void SetContents( unsigned int contents ) override { m_pStock->SetContents( contents ); }

	virtual float GetSphereRadius() const override { return m_pStock->GetSphereRadius(); }

	virtual void SetSphereRadius( float radius ) override {}

	virtual float GetEnergy() const override { return m_pStock->GetEnergy(); }

	virtual Vector GetMassCenterLocalSpace() const override { return m_pStock->GetMassCenterLocalSpace(); }

	// The stock core beams the object without checking the target, and a non-finite one turns the hull
	// event times it derives from the distance moved into NaN; the next step then reads past an empty event
	// hash. Such a teleport is refused and the object stays where it is.
	virtual void SetPosition( const Vector &worldPosition, const QAngle &angles, bool isTeleport ) override
	{
		if ( AcceptsTarget( worldPosition.IsValid() && angles.IsValid() ) )
		{
			m_pStock->SetPosition( worldPosition, angles, isTeleport );
		}
	}

	virtual void SetPositionMatrix( const matrix3x4_t &matrix, bool isTeleport ) override
	{
		if ( AcceptsTarget( matrix.IsValid() ) )
		{
			m_pStock->SetPositionMatrix( matrix, isTeleport );
		}
	}

	virtual void GetPosition( Vector *worldPosition, QAngle *angles ) const override
	{
		m_pStock->GetPosition( worldPosition, angles );
	}

	virtual void GetPositionMatrix( matrix3x4_t *positionMatrix ) const override
	{
		m_pStock->GetPositionMatrix( positionMatrix );
	}

	virtual void SetVelocity( const Vector *velocity, const AngularImpulse *angularVelocity ) override
	{
		m_pStock->SetVelocity( velocity, angularVelocity );
	}

	virtual void SetVelocityInstantaneous( const Vector *velocity, const AngularImpulse *angularVelocity ) override
	{
		m_pStock->SetVelocityInstantaneous( velocity, angularVelocity );
	}

	virtual void GetVelocity( Vector *velocity, AngularImpulse *angularVelocity ) const override
	{
		m_pStock->GetVelocity( velocity, angularVelocity );
	}

	virtual void AddVelocity( const Vector *velocity, const AngularImpulse *angularVelocity ) override
	{
		m_pStock->AddVelocity( velocity, angularVelocity );
	}

	virtual void GetVelocityAtPoint( const Vector &worldPosition, Vector *pVelocity ) const override
	{
		m_pStock->GetVelocityAtPoint( worldPosition, pVelocity );
	}

	virtual void GetImplicitVelocity( Vector *velocity, AngularImpulse *angularVelocity ) const override
	{
		m_pStock->GetImplicitVelocity( velocity, angularVelocity );
	}

	virtual void LocalToWorld( Vector *worldPosition, const Vector &localPosition ) const override
	{
		m_pStock->LocalToWorld( worldPosition, localPosition );
	}

	virtual void WorldToLocal( Vector *localPosition, const Vector &worldPosition ) const override
	{
		m_pStock->WorldToLocal( localPosition, worldPosition );
	}

	virtual void LocalToWorldVector( Vector *worldVector, const Vector &localVector ) const override
	{
		m_pStock->LocalToWorldVector( worldVector, localVector );
	}

	virtual void WorldToLocalVector( Vector *localVector, const Vector &worldVector ) const override
	{
		m_pStock->WorldToLocalVector( localVector, worldVector );
	}

	virtual void ApplyForceCenter( const Vector &forceVector ) override
	{
		m_pStock->ApplyForceCenter( forceVector );
	}

	virtual void ApplyForceOffset( const Vector &forceVector, const Vector &worldPosition ) override
	{
		m_pStock->ApplyForceOffset( forceVector, worldPosition );
	}

	virtual void ApplyTorqueCenter( const AngularImpulse &torque ) override
	{
		m_pStock->ApplyTorqueCenter( torque );
	}

	virtual void CalculateForceOffset( const Vector &forceVector, const Vector &worldPosition,
	    Vector *centerForce, AngularImpulse *centerTorque ) const override
	{
		m_pStock->CalculateForceOffset( forceVector, worldPosition, centerForce, centerTorque );
	}

	virtual void CalculateVelocityOffset( const Vector &forceVector, const Vector &worldPosition,
	    Vector *centerVelocity, AngularImpulse *centerAngularVelocity ) const override
	{
		m_pStock->CalculateVelocityOffset( forceVector, worldPosition, centerVelocity, centerAngularVelocity );
	}

	virtual float CalculateLinearDrag( const Vector &unitDirection ) const override
	{
		return m_pStock->CalculateLinearDrag( unitDirection );
	}

	virtual float CalculateAngularDrag( const Vector &objectSpaceRotationAxis ) const override
	{
		return m_pStock->CalculateAngularDrag( objectSpaceRotationAxis );
	}

	virtual bool GetContactPoint( Vector *contactPoint, IPhysicsObject **contactObject ) const override;

	virtual void SetShadow( float maxSpeed, float maxAngularSpeed, bool allowPhysicsMovement,
	    bool allowPhysicsRotation ) override
	{
		m_pStock->SetShadow( maxSpeed, maxAngularSpeed, allowPhysicsMovement, allowPhysicsRotation );
	}

	virtual void UpdateShadow( const Vector &targetPosition, const QAngle &targetAngles,
	    bool tempDisableGravity, float timeOffset ) override
	{
		m_pStock->UpdateShadow( targetPosition, targetAngles, tempDisableGravity, timeOffset );
	}

	virtual int GetShadowPosition( Vector *position, QAngle *angles ) const override
	{
		return m_pStock->GetShadowPosition( position, angles );
	}

	virtual IPhysicsShadowController *GetShadowController() const override
	{
		// Reached from the game's ShouldCollide for MOVETYPE_CUSTOM entities; pre-attach there is no
		// stock object, hence no shadow controller.
		return m_pStock ? reinterpret_cast<IPhysicsShadowController *>( m_pStock->GetShadowController() ) : NULL;
	}

	virtual void RemoveShadowController() override { m_pStock->RemoveShadowController(); }

	virtual float ComputeShadowControl( const hlshadowcontrol_params_t &params, float secondsToArrival,
	    float dt ) override
	{
		return m_pStock->ComputeShadowControl(
		    *reinterpret_cast<const stock::hlshadowcontrol_params_t *>( &params ), secondsToArrival, dt );
	}

	virtual const CPhysCollide *GetCollide() const override { return vps::FromStock( m_pStock->GetCollide() ); }

	virtual const char *GetName() const override { return m_pStock->GetName(); }

	virtual void BecomeTrigger() override { m_pStock->BecomeTrigger(); }

	virtual void RemoveTrigger() override { m_pStock->RemoveTrigger(); }

	virtual void BecomeHinged( int localAxis ) override { m_pStock->BecomeHinged( localAxis ); }

	virtual void RemoveHinged() override { m_pStock->RemoveHinged(); }

	virtual IPhysicsFrictionSnapshot *CreateFrictionSnapshot() override;
	virtual void DestroyFrictionSnapshot( IPhysicsFrictionSnapshot *pSnapshot ) override;

	virtual void OutputDebugInfo() const override { m_pStock->OutputDebugInfo(); }

	virtual void SetUseAlternateGravity( bool bSet ) override;

	virtual void SetCollisionHints( uint32 collisionHints ) override { m_CollisionHints = collisionHints; }

	virtual uint32 GetCollisionHints() const override { return m_CollisionHints; }

	virtual IPredictedPhysicsObject *GetPredictedInterface() const override { return NULL; }

	virtual void SyncWith( IPhysicsObject *pOther ) override {}

private:
	// Warns once per process about a refused target.
	bool AcceptsTarget( bool bFinite ) const;

	stock::IPhysicsObject *m_pStock;
	CPhysicsEnvironmentShim *m_pEnvironment;
	void *m_pGameData;
	bool m_bUseAlternateGravity;
	uint32 m_CollisionHints;
};

// 2019 IPhysicsFrictionSnapshot in front of a stock one; only GetObject needs translation.
class CPhysicsFrictionSnapshotShim : public IPhysicsFrictionSnapshot
{
public:
	explicit CPhysicsFrictionSnapshotShim( stock::IPhysicsFrictionSnapshot *pSnapshot )
	    : m_pStock( pSnapshot )
	{
	}

	stock::IPhysicsFrictionSnapshot *StockSnapshot() const { return m_pStock; }

	virtual bool IsValid() override { return m_pStock->IsValid(); }

	virtual IPhysicsObject *GetObject( int index ) override
	{
		return CPhysicsObjectShim::FromStock( m_pStock->GetObject( index ) );
	}

	virtual int GetMaterial( int index ) override { return m_pStock->GetMaterial( index ); }

	virtual void GetContactPoint( Vector &out ) override { m_pStock->GetContactPoint( out ); }

	virtual void GetSurfaceNormal( Vector &out ) override { m_pStock->GetSurfaceNormal( out ); }

	virtual float GetNormalForce() override { return m_pStock->GetNormalForce(); }

	virtual float GetEnergyAbsorbed() override { return m_pStock->GetEnergyAbsorbed(); }

	virtual void RecomputeFriction() override { m_pStock->RecomputeFriction(); }

	virtual void ClearFrictionForce() override { m_pStock->ClearFrictionForce(); }

	virtual void MarkContactForDelete() override { m_pStock->MarkContactForDelete(); }

	virtual void DeleteAllMarkedContacts( bool wakeObjects ) override
	{
		m_pStock->DeleteAllMarkedContacts( wakeObjects );
	}

	virtual void NextFrictionData() override { m_pStock->NextFrictionData(); }

	virtual float GetFrictionCoefficient() override { return m_pStock->GetFrictionCoefficient(); }

private:
	stock::IPhysicsFrictionSnapshot *m_pStock;
};

} // namespace vps

#endif // VPHYSICS_SHIM_OBJECT_H
