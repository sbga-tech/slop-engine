//========= Copyright c 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:  interface encapsulating an array of physics2 actors
//
// $NoKeywords: $
//
//=============================================================================//
#ifndef PUBLIC_VPHYSICS2_ACTOR_INTERFACE_H
#define PUBLIC_VPHYSICS2_ACTOR_INTERFACE_H

#include <tier0/platform.h>
//#include <datalinker_interface.h>
#include <mathlib/ssemath.h>
#include <mathlib/vector4d.h>
// #include <appframework/iappsystem.h>
// #include <vphysics/constraints.h>

namespace Physics2
{
struct ALIGN16 Bbox_t;
}

struct Physics2ShapeDesc_t
{
	enum {FLAG_ALLOCATION = 1}; // allocation has been made
	int m_nFlags;
	int m_nVertCount;
	int m_nVertStride;
	float m_flRadius;
	float *m_pVerts;
	
	Physics2ShapeDesc_t()
	{
		m_pVerts = NULL;
	}
	~Physics2ShapeDesc_t()
	{
		Assert( !m_pVerts || ! ( m_nFlags & FLAG_ALLOCATION ) ); // forgot to Release this description?
	}

	void Reset()
	{
		m_nFlags      = 0;
		m_nVertCount  = 0;
		m_nVertStride = 0;
		m_flRadius	= 0;
		m_pVerts      = 0;
	}
};


abstract_class IPhysics2Actor
{
public:
	virtual class NxActor * GetActor() = 0; // this is for quick prototyping only ; behavior is undefined

	virtual const float GetSkinWidth() = 0;

	virtual uintp GetUserData() = 0; // this is actually game's CBaseEntity* pointer
	virtual void SetUserData( uintp userData ) = 0;

	virtual const Vector GetPosition() = 0;
	virtual void SetPosition( const Vector &vel ) = 0;

	virtual const QuaternionAligned GetOrientation() = 0;
	virtual void SetOrientation( const QuaternionAligned &orientation ) = 0;

	virtual const Vector GetVelocity() = 0;
	virtual void SetVelocity( const Vector &vel ) = 0;
	virtual void AddVelocity( const Vector &vel, const Vector &angVel ) = 0;

	virtual const Vector GetAngularVelocity() = 0;
	virtual void SetAngularVelocity( const Vector &angVel ) = 0;

	virtual void SetMotionType( int nType ) = 0;
	virtual int GetMotionType() = 0;

	virtual void SetDebugName( const char *szNameFormat, ... ) = 0;
	virtual void SetDebugNameV( const char *szNameFormat, va_list args ) = 0;
	virtual const char* GetDebugName() const = 0;

	virtual void GetWorldBbox( Physics2::Bbox_t &bboxOut ) = 0; // return the Aabb using the current transform of the actor
	virtual void GetLocalBbox( Physics2::Bbox_t &bboxOut ) = 0; // return the Aabb in the local actor's coordiantes

	virtual const matrix3x4_t GetTransform() = 0;
	virtual void SetTransform( const matrix3x4_t &tmOut ) = 0;

	virtual void AddGameFlags( uint ) {}

	virtual void DeprecatedDestroy() = 0;

	virtual class IPhysicsObject * GetPhysicsObject() = 0;

	virtual int GetShapeCount() const = 0;
	virtual void GetShapeDesc( uint nPolytope, Physics2ShapeDesc_t *pPolytopeOut ) const = 0;
	virtual void Release( Physics2ShapeDesc_t *pShape ) const = 0;
	virtual float GetBoundingRadius() const = 0;

	virtual void PutToSleep() = 0;
	virtual void WakeUp() = 0;
	virtual void Slowdown( float flHowMuch ) = 0;

	virtual void ScaleMassTo( float flNewMass ) = 0;
	virtual class IPhysicsObject * GetPhysicsObjectUnmutable() = 0;

	virtual void BindSurfaceProp( const char *pSurfaceProp ) = 0;
	virtual void BindSurfaceProp( int nSurfaceProp ) = 0;

	virtual void ClampSpeed( float flMaxSpeed, float flMaxAngular ) = 0;
	virtual Vector GetCMassGlobalPosition() = 0;

	virtual void SetCollisionGroup( int nCollisionGroup ) = 0;
	virtual bool IsBuoyancyEnabled()const = 0;
	virtual void EnableBuoyancy( bool bEnable ) = 0;
	
	virtual void SetDragCoefficient( float flDrag ) = 0;
	virtual float GetDragCoefficient( ) = 0;
	
	virtual void SetDragBase( const Vector &vecBase ) = 0;
	virtual const Vector GetDragBase( ) = 0;
	virtual void SetAngDragBase( const Vector &vecBase ) = 0;
	virtual const Vector GetAngDragBase( ) = 0;
};

#endif
