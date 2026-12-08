//========= Copyright c 1996-2009, Valve Corporation, All rights reserved. ============//
//
// Purpose:  interface encapsulating an array of physics2 actors
//
// $NoKeywords: $
//
//=============================================================================//
#ifndef PUBLIC_VPHYSICS2_SHAPE_INTERFACE_H
#define PUBLIC_VPHYSICS2_SHAPE_INTERFACE_H

#include <tier0/platform.h>
//#include <datalinker_interface.h>
#include <mathlib/ssemath.h>
#include <mathlib/vector4d.h>
// #include <appframework/iappsystem.h>
// #include <vphysics/constraints.h>

class CPhysics2Shape;

namespace Physics2
{
	struct ALIGN16 Bbox_t;
}
class IPhysics2CookedMeshBase;
struct Physics2ShapeDesc_t;

class IPhysics2Shape
{
public:
	virtual ~IPhysics2Shape() {} // doesn't link as abstract
	virtual uint32 GetType() = 0;
	virtual void Release() = 0;
	virtual int CreateDebugMesh( Vector **ppOutVerts ) = 0;

	virtual void * Serialize ( DataLinker::IStream *pStream ) = 0;

	virtual void Validate() = 0;

	virtual int GetSizeOfRuntime() = 0;

	virtual int DebugPrint( char *pBuffer, int nBufferSize )const = 0;

	virtual void GetBbox( Physics2::Bbox_t &bbox )const = 0; // BBox in METERS

	virtual IPhysics2CookedMeshBase* CookProxy( const matrix3x4_t &xform ) = 0;

	virtual void BindSurfaceProp( const char *pSurfaceProp ) = 0;
	virtual void BindSurfaceProp( int nSurfaceProp ) = 0;
	virtual void BindSurfaceProp( const int *pSurfacePropMap ) = 0;
	virtual int GetDefaultSurfaceProp() = 0;
	virtual int GetSurfaceProp( int nTriangle ) = 0;
	virtual void GetSurfaceProps( int *pSurfaceProps ) = 0;

	virtual float  GetMass() const = 0 ;
	virtual void GetShapeDesc( Physics2ShapeDesc_t *pDescOut ) = 0;
	virtual void Release( Physics2ShapeDesc_t *pDesc ) = 0;
	
	virtual void SetSkinWidthHL( float flSkinWidth ) = 0;
	virtual void SetMaxVelocityHL( float flMaxVelocity ) = 0;
	virtual float GetCcdSkeletonDepthHL()const = 0;
	
	virtual void GetBboxHL( Physics2::Bbox_t &bbox )const = 0;  // BBox in HL units (inches)
	virtual int NumElementaryShapes()const = 0;
	virtual CPhysics2Shape * GetElementaryShape( int nIndex ) const = 0;
};


#endif