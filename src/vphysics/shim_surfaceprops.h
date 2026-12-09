// 2019 IPhysicsSurfaceProps in front of the stock one. The stock table answers the shared fields;
// the shim keeps a 2019-layout table beside it and parses the fields 2019 added from the same text,
// because the stock parser knows nothing about them.

#ifndef VPHYSICS_SHIM_SURFACEPROPS_H
#define VPHYSICS_SHIM_SURFACEPROPS_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/utldict.h"

#include "shim_common.h"

namespace vps
{

// One material's 2019-only values, as written in the surfaceproperties text, plus its base.
struct SurfaceExtraProps
{
	SurfaceExtraProps()
	    : penetrationModifier( 0.0f ),
	      damageModifier( 0.0f ),
	      damageLossPercentPerPenetration( 0.0f ),
	      hidetargetid( false ),
	      setFlags( 0 )
	{
		base[0] = '\0';
	}

	float penetrationModifier;
	float damageModifier;
	float damageLossPercentPerPenetration;
	bool hidetargetid;
	char base[128];

	enum
	{
		kPenetration = 0x01,
		kDamage = 0x02,
		kDamageLoss = 0x04,
		kHideTargetId = 0x08,
		kBase = 0x10,
	};

	int setFlags;
};

class CPhysicsSurfacePropsShim : public IPhysicsSurfaceProps
{
public:
	CPhysicsSurfacePropsShim() : m_pStock( NULL ), m_nShadowIndex( 0 ) {}

	void Attach( stock::IPhysicsSurfaceProps *pSurfaceProps ) { m_pStock = pSurfaceProps; }

	stock::IPhysicsSurfaceProps *StockSurfaceProps() const { return m_pStock; }

	virtual int ParseSurfaceData( const char *pFilename, const char *pTextfile ) override;

	virtual int SurfacePropCount() const override { return m_pStock->SurfacePropCount(); }

	virtual int GetSurfaceIndex( const char *pSurfacePropName ) const override
	{
		return m_pStock->GetSurfaceIndex( pSurfacePropName );
	}

	virtual void GetPhysicsProperties( int surfaceDataIndex, float *density, float *thickness, float *friction,
	    float *elasticity ) const override
	{
		m_pStock->GetPhysicsProperties( surfaceDataIndex, density, thickness, friction, elasticity );
	}

	virtual surfacedata_t *GetSurfaceData( int surfaceDataIndex ) override;

	virtual const char *GetString( unsigned short stringTableIndex ) const override
	{
		return m_pStock->GetString( stringTableIndex );
	}

	virtual const char *GetPropName( int surfaceDataIndex ) const override
	{
		return m_pStock->GetPropName( surfaceDataIndex );
	}

	virtual void SetWorldMaterialIndexTable( int *pMapArray, int mapSize ) override
	{
		m_pStock->SetWorldMaterialIndexTable( pMapArray, mapSize );
	}

	virtual void GetPhysicsParameters( int surfaceDataIndex, surfacephysicsparams_t *pParamsOut ) const override
	{
		m_pStock->GetPhysicsParameters( surfaceDataIndex,
		    reinterpret_cast<stock::surfacephysicsparams_t *>( pParamsOut ) );
	}

	virtual ISaveRestoreOps *GetMaterialIndexDataOps() const override { return NULL; }

private:
	// The stock module's reserved material index for shadow-controlled objects (MATERIAL_INDEX_SHADOW); the
	// stock module reports it as the surfaceprops of those objects in friction and collision events.
	static const int kMaterialIndexShadow = 0xF000;

	void ParseExtraKeys( const char *pText );
	void ResolveExtras( const char *pName, SurfaceExtraProps &resolved, int depth ) const;
	void RebuildTable();
	void ApplyExtras( const SurfaceExtraProps &extras, surfacedata_t &data ) const;

	stock::IPhysicsSurfaceProps *m_pStock;
	CUtlDict<SurfaceExtraProps, int> m_Extras;
	CUtlVector<surfacedata_t> m_Data;
	int m_nShadowIndex; // m_Data index of the stock "$MATERIAL_INDEX_SHADOW" entry
};

} // namespace vps

#endif // VPHYSICS_SHIM_SURFACEPROPS_H
