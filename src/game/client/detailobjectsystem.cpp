//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Draws grasses and other small objects  
//
// $Revision: $
// $NoKeywords: $
//===========================================================================//
#include "cbase.h"
#include "c_breakableprop.h"
#include <algorithm>
#include "detailobjectsystem.h"
#include "gamebspfile.h"
#include "utlbuffer.h"
#include "tier1/utlmap.h"
#include "view.h"
#include "clientmode.h"
#include "iviewrender.h"
#include "bsptreedata.h"
#include "tier0/vprof.h"
#include "engine/ivmodelinfo.h"
#include "materialsystem/imesh.h"
#include "engine/iworldtriangles.h"
#include "../../materialsystem/mod_impl/imatsceneupload_dx12.h"
#include "scene_passes_dx12.h"
#include "motionvectors_dx12.h"
#include "upscaler_dx12.h"
#include "view_shared.h"
#include "collisionutils.h"
#include "model_types.h"
#include "env_detail_controller.h"
#include "tier0/icommandline.h"
#include "tier1/callqueue.h"
#include "c_world.h"
#include "viewrender.h"
#include "shadowmaps_dx12.h"
#include "shadowmap_scene.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/itexture.h"
#include "tier1/KeyValues.h"

#if defined(CSTRIKE_DLL)
#define USE_DETAIL_SHAPES
#endif

#ifdef USE_DETAIL_SHAPES
#include "engine/ivdebugoverlay.h"
#include "playerenumerator.h"
#endif

#include "materialsystem/imaterialsystemhardwareconfig.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define DETAIL_SPRITE_MATERIAL		"detail/detailsprites"

//-----------------------------------------------------------------------------
// forward declarations
//-----------------------------------------------------------------------------
struct model_t;


#if defined( USE_DETAIL_SHAPES ) 
ConVar cl_detail_max_sway( "cl_detail_max_sway", "0", FCVAR_ARCHIVE, "Amplitude of the detail prop sway" );
ConVar cl_detail_avoid_radius( "cl_detail_avoid_radius", "0", FCVAR_ARCHIVE, "radius around detail sprite to avoid players" );
ConVar cl_detail_avoid_force( "cl_detail_avoid_force", "0", FCVAR_ARCHIVE, "force with which to avoid players ( in units, percentage of the width of the detail sprite )" );
ConVar cl_detail_avoid_recover_speed( "cl_detail_avoid_recover_speed", "0", FCVAR_ARCHIVE, "how fast to recover position after avoiding players" );
#endif

ConVar r_FlashlightDetailProps( "r_FlashlightDetailProps", "1", 0, "Enable a flashlight drawing pass on detail props. 0 = off, 1 = single pass, 2 = multipass (multipass is PC ONLY)" );
ConVar r_ThreadedDetailProps( "r_threadeddetailprops", "1", 0, "enable threading of detail prop drawing" );

enum DetailPropFlashlightMode_t
{
	DPFM_NONE,
	DPFM_SINGLEPASS,
	DPFM_MULTIPASS,
};

inline DetailPropFlashlightMode_t DetailPropFlashlightMode( void )
{
	switch( r_FlashlightDetailProps.GetInt() )
	{
	case 1:
		return DPFM_SINGLEPASS;
#ifndef _X360
	case 2:
		return DPFM_MULTIPASS;
#endif
	case 0:
	default:
		return DPFM_NONE;
	}
}

// Per detail instance information
struct DetailModelAdvInfo_t
{
	// precaculated angles for shaped sprites
	Vector m_vecAnglesForward[3];
	Vector m_vecAnglesRight[3];		// better to save this mem and calc per sprite ?
	Vector m_vecAnglesUp[3];

	// direction we're avoiding the player
	Vector m_vecCurrentAvoid;

	// yaw to sway on
	float m_flSwayYaw;

	// size of the shape
	float m_flShapeSize;

	int m_iShapeAngle;
	float m_flSwayAmount;

};

class CDetailObjectSystemPerLeafData
{
	unsigned short	m_FirstDetailProp;
	unsigned short	m_DetailPropCount;
	int				m_DetailPropRenderFrame;

	CDetailObjectSystemPerLeafData( void )
	{
		m_FirstDetailProp = 0;
		m_DetailPropCount = 0;
		m_DetailPropRenderFrame = -1;
	}
};

static void DrawMeshCallback( void *pMesh )
{
	((IMesh *)pMesh)->Draw();
}

//-----------------------------------------------------------------------------
// Detail models
//-----------------------------------------------------------------------------
struct SpriteInfo_t
{
	unsigned short	m_nSpriteIndex;
	float16			m_flScale;
};

class CDetailModel : public IClientUnknown, public IClientRenderable
{
	DECLARE_CLASS_NOBASE( CDetailModel );
	friend class CDetailObjectSystem;

public:
	CDetailModel();
	~CDetailModel();


	// Initialization
	bool InitCommon( int index, const Vector& org, const QAngle& angles );
	bool Init( int index, const Vector& org, const QAngle& angles, model_t* pModel, 
		ColorRGBExp32 lighting, int lightstyle, unsigned char lightstylecount, int orientation );

	bool InitSprite( int index, bool bFlipped, const Vector& org, const QAngle& angles,
					 unsigned short nSpriteIndex, 
					 ColorRGBExp32 lighting, int lightstyle, unsigned char lightstylecount,
					 int orientation, float flScale, unsigned char type,
					 unsigned char shapeAngle, unsigned char shapeSize, unsigned char swayAmount );

	bool IsTranslucent() const { return m_bIsTranslucent; }

	// IClientUnknown overrides.
public:
	virtual IClientUnknown*		GetIClientUnknown()		{ return this; }
	virtual ICollideable*		GetCollideable()		{ return 0; }		// Static props DO implement this.
	virtual IClientNetworkable*	GetClientNetworkable()	{ return 0; }
	virtual IClientRenderable*	GetClientRenderable()	{ return this; }
	virtual IClientEntity*		GetIClientEntity()		{ return 0; }
	virtual C_BaseEntity*		GetBaseEntity()			{ return 0; }
	virtual IClientThinkable*	GetClientThinkable()	{ return 0; }
	virtual IClientModelRenderable*	GetClientModelRenderable()	{ return 0; }
	virtual IClientAlphaProperty*	GetClientAlphaProperty()	{ return 0; }
	// IClientRenderable overrides.
public:

	virtual int					GetBody() { return 0; }
	virtual const Vector&		GetRenderOrigin( );
	virtual const QAngle&		GetRenderAngles( );
	virtual const matrix3x4_t &	RenderableToWorldTransform();
	virtual bool				ShouldDraw();
	virtual uint8				OverrideAlphaModulation( uint8 nAlpha ) { return nAlpha; }
	virtual uint8				OverrideShadowAlphaModulation( uint8 nAlpha ) { return nAlpha; }
	virtual void				OnThreadedDrawSetup() {}
	virtual const model_t*		GetModel( ) const;
	virtual int					DrawModel( int flags, const RenderableInstance_t &instance );
	virtual bool				SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime );
	virtual void				SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights );
	virtual bool				UsesFlexDelayedWeights() { return false; }
	virtual void				DoAnimationEvents( void );
	virtual void				GetRenderBounds( Vector& mins, Vector& maxs );
	virtual IPVSNotify*			GetPVSNotifyInterface();
	virtual void				GetRenderBoundsWorldspace( Vector& mins, Vector& maxs );
	virtual bool				ShouldReceiveProjectedTextures( int flags );
	virtual bool				GetShadowCastDistance( float *pDist, ShadowType_t shadowType ) const			{ return false; }
	virtual bool				GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const	{ return false; }
	virtual int				    GetRenderFlags( void );
	virtual bool				LODTest() { return true; }

	virtual ClientShadowHandle_t	GetShadowHandle() const;
	virtual ClientRenderHandle_t&	RenderHandle();
	virtual void				GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType );
	virtual bool IsShadowDirty( )			     { return false; }
	virtual void MarkShadowDirty( bool bDirty )  {}
	virtual IClientRenderable *GetShadowParent() { return NULL; }
	virtual IClientRenderable *FirstShadowChild(){ return NULL; }
	virtual IClientRenderable *NextShadowPeer()  { return NULL; }
	virtual ShadowType_t		ShadowCastType() { return SHADOWS_NONE; }
	virtual void CreateModelInstance()			 {}
	virtual ModelInstanceHandle_t GetModelInstance() { return MODEL_INSTANCE_INVALID; }
	virtual int					LookupAttachment( const char *pAttachmentName ) { return -1; }
	virtual bool				GetAttachment( int number, matrix3x4_t &matrix );
	virtual	bool				GetAttachment( int number, Vector &origin, QAngle &angles );
	virtual bool				ComputeLightingOrigin( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter );
	virtual float *				GetRenderClipPlane() { return NULL; }
	virtual int					GetSkin() { return 0; }
	virtual void				RecordToolMessage() {}
	virtual bool				ShouldDrawForSplitScreenUser( int nSlot ) { return true; }

	void GetColorModulation( float* color );

	// Computes the render angles for screen alignment
	void ComputeAngles( void );

	// Calls the correct rendering func. bShadowOnly draws the authored, immutable card for shadow depth
	// (no avoidance or sway); footprint receives the submitted quads.
	void DrawSprite( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly = false, ShadowMapDepthFootprint_t *footprint = NULL );
	// Feature-lit sprites (DX12_DetailShadowLit) carry their lighting point and normal in texcoords 1 and 2.
	void ShadowTexCoords( CMeshBuilder &meshBuilder ) const;

	// Returns the number of quads the sprite will draw
	int QuadsToDraw() const;

	// Draw functions for the different types of sprite
	void DrawTypeSprite( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly, ShadowMapDepthFootprint_t *footprint );


#ifdef USE_DETAIL_SHAPES
	void DrawTypeShapeCross( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly, ShadowMapDepthFootprint_t *footprint );
	void DrawTypeShapeTri( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly, ShadowMapDepthFootprint_t *footprint );

	// check for players nearby and angle away from them
	void UpdatePlayerAvoid( void );

	void InitShapedSprite( unsigned char shapeAngle, unsigned char shapeSize, unsigned char swayAmount );
	void InitShapeTri();
	void InitShapeCross();

	void DrawSwayingQuad( CMeshBuilder &meshBuilder, Vector vecOrigin, Vector vecSway, Vector2D texul, Vector2D texlr, unsigned char *color,
		Vector width, Vector height, ShadowMapDepthFootprint_t *footprint );
#endif

	int GetType() const { return m_Type; }
	bool ShadowOrientationDependent() const { return m_Orientation != 0; }
	// Orients a view-facing card toward the receiver view of a shadow chart instead of the current view.
	void ComputeShadowAngles( const ShadowMapDetailOrientation_t &orientation )
	{
		if ( !m_Orientation )
			return;
		Vector direction = orientation.m_vecViewOrigin - m_Origin;
		if ( m_Orientation == 2 )
			direction.z = 0;
		if ( direction.LengthSqr() < 1.0e-8f )
			direction = -orientation.m_vecViewForward;
		VectorAngles( direction, m_Angles );
	}

	bool IsDetailModelTranslucent();

	// IHandleEntity stubs.
public:
	virtual void SetRefEHandle( const CBaseHandle &handle )	{ Assert( false ); }
	virtual const CBaseHandle& GetRefEHandle() const		{ Assert( false ); return *((CBaseHandle*)0); }

	//---------------------------------
	struct LightStyleInfo_t
	{
		unsigned int	m_LightStyle:24;
		unsigned int	m_LightStyleCount:8;
	};

protected:
	Vector	m_Origin;
	QAngle	m_Angles;
	Vector	m_ShadowLightingOrigin;		// feature-lit sprite lighting point (matches the baker's card center)
	Vector	m_ShadowLightingNormal;

	ColorRGBExp32	m_Color;

	unsigned char	m_Orientation:2;
	unsigned char	m_Type:2;
	unsigned char	m_bHasLightStyle:1;
	unsigned char	m_bFlipped:1;
	unsigned char	m_bIsTranslucent:1;

	static CUtlMap<CDetailModel *, LightStyleInfo_t> gm_LightStylesMap;

#pragma warning( disable : 4201 ) //warning C4201: nonstandard extension used : nameless struct/union
	union
	{
		model_t* m_pModel;
		SpriteInfo_t m_SpriteInfo;
	};
#pragma warning( default : 4201 )

#ifdef USE_DETAIL_SHAPES
	// pointer to advanced properties
	DetailModelAdvInfo_t *m_pAdvInfo;
#endif
};

static ConVar mat_fullbright( "mat_fullbright", "0", FCVAR_CHEAT ); // hook into engine's cvars..
extern ConVar r_DrawDetailProps;


//-----------------------------------------------------------------------------
// Dictionary for detail sprites
//-----------------------------------------------------------------------------
struct DetailPropSpriteDict_t 
{
	Vector2D	m_UL;		// Coordinate of upper left
	Vector2D	m_LR;		// Coordinate of lower right
	Vector2D	m_TexUL;	// Texcoords of upper left
	Vector2D	m_TexLR;	// Texcoords of lower left
};

struct FastSpriteX4_t
{
	// mess with this structure without care and you'll be in a world of trouble. layout matters.
	FourVectors m_Pos;
	fltx4 m_HalfWidth;
	fltx4 m_Height;
	uint8 m_RGBColor[4][4];
	DetailPropSpriteDict_t *m_pSpriteDefs[4];
	Vector m_LightingOrigins[4];
	Vector4D m_LightingNormals[4];		// w: orientation

	void ReplicateFirstEntryToOthers( void )
	{
		m_HalfWidth = ReplicateX4( SubFloat( m_HalfWidth, 0 ) );
		m_Height = ReplicateX4( SubFloat( m_Height, 0 ) );

		for( int i = 1; i < 4; i++ )
			for( int j = 0; j < 4; j++ )
			{
				m_RGBColor[i][j] = m_RGBColor[0][j];
			}
		for ( int i = 1; i < 4; ++i )
		{
			m_LightingOrigins[i] = m_LightingOrigins[0];
			m_LightingNormals[i] = m_LightingNormals[0];
		}
		m_Pos.x = ReplicateX4( SubFloat( m_Pos.x, 0 ) );
		m_Pos.y = ReplicateX4( SubFloat( m_Pos.y, 0 ) );
		m_Pos.z = ReplicateX4( SubFloat( m_Pos.z, 0 ) );
	}

};


struct FastSpriteQuadBuildoutBufferX4_t
{
	// mess with this structure without care and you'll be in a world of trouble. layout matters.
	FourVectors m_Coords[4];
	uint8 m_RGBColor[4][4];
	fltx4 m_Alpha;
	DetailPropSpriteDict_t *m_pSpriteDefs[4];
	Vector4D m_Normal;
	Vector m_LightingOrigins[4];
	Vector4D m_LightingNormals[4];
};

struct FastSpriteQuadBuildoutBufferNonSIMDView_t
{
	// mess with this structure without care and you'll be in a world of trouble. layout matters.
	float m_flX0[4], m_flY0[4], m_flZ0[4];
	float m_flX1[4], m_flY1[4], m_flZ1[4];
	float m_flX2[4], m_flY2[4], m_flZ2[4];
	float m_flX3[4], m_flY3[4], m_flZ3[4];

	uint8 m_RGBColor[4][4];
	float m_Alpha[4];
	DetailPropSpriteDict_t *m_pSpriteDefs[4];
	Vector4D m_Normal;
	Vector m_LightingOrigins[4];
	Vector4D m_LightingNormals[4];
};


FourVectors vgarbage;

class CFastDetailLeafSpriteList : public CClientLeafSubSystemData
{
	friend class CDetailObjectSystem;
	int m_nNumSprites;
	int m_nNumSIMDSprites;									// #sprites/4, rounded up
	// simd pointers into larger array - don't free individually or you will be sad
	FastSpriteX4_t *m_pSprites;
	int m_nGpuFirst = 0, m_nGpuCount = 0;
	Vector m_GpuMins, m_GpuMaxs;

	// state for partially drawn sprite lists
	int m_nNumPendingSprites;
	int m_nStartSpriteIndex;

	CFastDetailLeafSpriteList( void )
	{
		m_nNumPendingSprites = 0;
		m_nStartSpriteIndex = 0;
	}
	void TouchData( void )
	{
		vgarbage.x = Four_Zeros;
		vgarbage.y = Four_Zeros;
		vgarbage.z = Four_Zeros;
		for( int i =0; i < m_nNumSIMDSprites; i++ )
		{
			vgarbage += m_pSprites[i].m_Pos;
		}

	}

};




//-----------------------------------------------------------------------------
// Responsible for managing detail objects
//-----------------------------------------------------------------------------
class CDetailObjectSystem : public IDetailObjectSystem
{
public:
	char const *Name() { return "DetailObjectSystem"; }

	// constructor, destructor
	CDetailObjectSystem();
	~CDetailObjectSystem();

	bool IsPerFrame() { return false; }

	// Init, shutdown
	bool Init()
	{
		m_flDetailFadeStart = 0.0f;
		m_flDetailFadeEnd = 0.0f;
		return true;
	}
	void PostInit() {}
	void Shutdown() {}

	// Level init, shutdown
	void LevelInitPreEntity();
	void LevelInitPostEntity();
	void LevelShutdownPreEntity();
	void LevelShutdownPostEntity();

	void OnSave() {}
	void OnRestore() {}
	void SafeRemoveIfDesired() {}

    // Gets a particular detail object
	virtual IClientRenderable* GetDetailModel( int idx );
	virtual int GetDetailModelCount() const;
	virtual void BuildRenderingData( DetailRenderableList_t &list, const SetupRenderInfo_t &info, float flDetailDist, const DistanceFadeInfo_t &fadeInfo );
	virtual float ComputeDetailFadeInfo( DistanceFadeInfo_t *pInfo );

	// Renders all opaque detail objects in a particular set of leaves
	void RenderOpaqueDetailObjects( int nLeafCount, LeafIndex_t *pLeafList );

	// Renders all translucent detail objects in a particular set of leaves
	void RenderTranslucentDetailObjects( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeafCount, LeafIndex_t *pLeafList );

	// Renders all translucent detail objects in a particular leaf up to a particular point
	void RenderTranslucentDetailObjectsInLeaf( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeaf, const Vector *pVecClosestPoint );
	void RenderFastTranslucentDetailObjectsInLeaf( CFastDetailLeafSpriteList *pData, const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeaf, const Vector &vecClosestPoint, bool bFirstLeaf );

	// Call this before rendering translucent detail objects
	void BeginTranslucentDetailRendering( );

	DetailPropLightstylesLump_t& DetailLighting( int i ) { return m_DetailLighting[i]; }
	DetailPropSpriteDict_t& DetailSpriteDict( int i ) { return m_DetailSpriteDict[i]; }
	const ShadowMapDetailOrientation_t &SnapshotShadowOrientation( const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp );
	void DrawShadowCasters( const ShadowCasterVolume_t &volume, const ShadowMapDetailOrientation_t &orientation, bool orientationDependent, ShadowMapDepthFootprint_t *footprint );
	bool GetShadowCasterBounds( Vector &mins, Vector &maxs );
	bool HasShadowCasters( const ShadowCasterVolume_t &volume, bool orientationDependent ) const;
	bool UsesShadowLitSprites() const;
	void GetShadowReport( ShadowReport_t &report ) const;
	void UpdateGpuFrame() override;
	void ReportGpuCards() const;
	int PrepareGpuView( bool main, const WorldListLeafData_t *leaves, int count, int build,
	    const DistanceFadeInfo_t &fade, const Vector &eye, const VPlane *planes ) override;

	void EndGpuView( int previous ) override { m_nGpuView = previous; }

	void DrawGpuSprites() override;
	uint32 AddGpuCasterVolume( const ShadowCasterVolume_t &volume, const Vector &eye ) override;
	bool DrawGpuSpriteMotion( const VMatrix &previousClip ) override;

	void RenderFastSprites( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeafCount, LeafIndex_t const * pLeafList );

	uint8 ComputeDistanceFade( float *pDistSqr, const DistanceFadeInfo_t &info, const Vector &vecViewOrigin, const Vector &vecRenderOrigin ) const;

	void UpdateDetailFadeValues();

private:
	struct DetailModelDict_t
	{
		model_t* m_pModel;
	};

	struct EnumContext_t
	{
		Vector m_vViewOrigin;
		int	m_BuildWorldListNumber;
	};

	struct SortInfo_t
	{
		int m_nIndex : 24;
		int m_nAlpha : 8;
		float m_flDistance;
	};

	int BuildOutSortedSprites( CFastDetailLeafSpriteList *pData,
								const DistanceFadeInfo_t &info,
								Vector const &viewOrigin,
								Vector const &viewForward,
								Vector const &viewRight,
								Vector const &viewUp );


	void UnserializeFastSprite( FastSpriteX4_t *pSpritex4, int nSubField, DetailObjectLump_t const &lump, bool bFlipped, Vector const &posOffset );

	// Unserialization
	int ScanForCounts( CUtlBuffer &buf, int *pNumOldStyleObjects,
	    int *pNumFastSpritesToAllocate, int *nMaxOldInLeaf,
	    int *nMaxFastInLeaf ) const;

	void UnserializeModelDict( CUtlBuffer& buf );
	void UnserializeDetailSprites( CUtlBuffer& buf );
	void UnserializeModels( CUtlBuffer& buf );
	void UnserializeModelLighting( CUtlBuffer& buf );
	void InitShadowSpriteMaterials();
	void BuildGpuCards();
	void RebuildGpuCards( IMatRenderContextDX12 &native, int density );
	void UpdatePushField( IMatRenderContextDX12 &native );
	bool CullGpuPages( int slot, const WorldListLeafData_t *leaves, int count, int build,
	    const DistanceFadeInfo_t &fade, const Vector &eye, const VPlane *planes );
	void DrawGpuRegion( int slot, IMaterial *material );
	void ReleaseGpuCards();
	static void RestoreGpuCards( int flags );
	void DrawShadowLeaf( int leaf, const ShadowMapDetailOrientation_t &orientation, bool orientationDependent, ShadowMapDepthFootprint_t *footprint );
	void CacheShadowCasterBounds();
	struct ShadowBoundsNode_t
	{
		Vector mins, maxs;
		int left, right;
		unsigned char kinds; // bit 0 fixed, bit 1 receiver-oriented
		ShadowBoundsNode_t() : left( -1 ), right( -1 ), kinds( 0 ) {}
	};
	struct ShadowBoundsCompare_t
	{
		int axis;
		bool operator()( const ShadowBoundsNode_t &a, const ShadowBoundsNode_t &b ) const
		{
			return a.mins[axis] + a.maxs[axis] < b.mins[axis] + b.maxs[axis];
		}
	};
	int BuildShadowBoundsTree( CUtlVector< ShadowBoundsNode_t > &entries, int first, int count );
	bool QueryShadowBoundsTree( int node, const ShadowMapInfluenceVolume_t &volume, unsigned char kind ) const;
	struct ShadowLeafEnumerator_t : public ISpatialLeafEnumerator
	{
		CUtlVector< int > leaves;
		Vector mins, maxs;
		bool valid = false;
		bool EnumerateLeaf( int leaf, intp )
		{
			int first, count;
			ClientLeafSystem()->GetDetailObjectsInLeaf( leaf, first, count );
			if ( count || ClientLeafSystem()->GetSubSystemDataInLeaf( leaf, CLSUBSYSTEM_DETAILOBJECTS ) )
				leaves.AddToTail( leaf );
			return true;
		}
	};
	// BSP detail registrations do not move during the level. Keep the exact ordered leaf visits for recurring
	// light/cascade boxes, not view-facing geometry.
	ShadowLeafEnumerator_t m_ShadowLeafSets[32];
	unsigned m_NextShadowLeafSet = 0;

	Vector GetSpriteMiddleBottomPosition( DetailObjectLump_t const &lump ) const;
	// Count the number of detail sprites in the leaf list
	int CountSpritesInLeafList( int nLeafCount, LeafIndex_t *pLeafList ) const;

	// Count the number of detail sprite quads in the leaf list
	int CountSpriteQuadsInLeafList( int nLeafCount, LeafIndex_t *pLeafList ) const;

	int CountFastSpritesInLeafList( int nLeafCount, LeafIndex_t const *pLeafList, int *nMaxInLeaf ) const;

	void FreeSortBuffers( void );

	// Sorts sprites in back-to-front order
	static bool SortLessFunc( const SortInfo_t &left, const SortInfo_t &right );
	int SortSpritesBackToFront( int nLeaf, const Vector &viewOrigin, const DistanceFadeInfo_t &fadeInfo, SortInfo_t *pSortInfo );

	// For fast detail object insertion
	IterationRetval_t EnumElement( int userId, int context );

	CUtlVector<DetailModelDict_t>			m_DetailObjectDict;
	CUtlVector<CDetailModel>				m_DetailObjects;
	CUtlVector<DetailPropSpriteDict_t>		m_DetailSpriteDict;
	CUtlVector<DetailPropSpriteDict_t>		m_DetailSpriteDictFlipped;
	CUtlVector<DetailPropLightstylesLump_t>	m_DetailLighting;
	FastSpriteX4_t *m_pFastSpriteData;

	// Necessary to get sprites to batch correctly
	CMaterialReference m_DetailSpriteMaterial;
	CMaterialReference m_DetailWireframeMaterial;
	CMaterialReference m_DetailShadowLitMaterial;
	CMaterialReference m_DetailShadowDepthMaterial;
	int m_nFastSpriteBlocks;

	// Client render producer owns the view slots, page scratch and retained load-time sources.
	struct DetailCard_t
	{
		Vector base;
		uint16 halfWidth, height, rect[4];
		uint8 light[4];
		uint32 ground;
	};

	static_assert( sizeof( DetailCard_t ) == 32, "detail_cull_cs51 source and vertex row layout" );

	struct GpuView_t
	{
		uint32 first, capacity;
		uint32 pages, layers;
		Vector eye;
		float fade[4], dither;
	};

	// Slot 0 is the main view, 1..3 are reserved for sun charts, 4..5 are auxiliary scene views.
	static constexpr int kFirstAuxView = 4;
	static constexpr uint32 kDrawBytes = 5 * sizeof( uint32 );

	struct GpuCaster_t
	{
		ShadowLeafEnumerator_t set;
		Vector mins, maxs, volumeMins, volumeMaxs;
	};

	GpuCaster_t m_GpuCasters[3];
	int m_nGpuCasters = 0;
	uint32 m_nGrassGeneration = 1;
	bool m_bGrassAnimated = false;
	CMaterialReference m_GpuDepth;
	IMaterialVar *m_pDepthEye, *m_pDepthMotion, *m_pDepthPush, *m_pDepthField;
	GpuView_t m_GpuViews[6];
	int m_nGpuView = -1, m_nNextGpuView = kFirstAuxView;
	bool m_bGpuSprites = false, m_bGpuDirty = false;
	int m_nGpuDensity = 0, m_nGroundTriangles = 0;
	CUtlVector<DetailCard_t> m_GpuSources;
	CUtlVector<uint32> m_GpuPages;
	CUtlVector<uint8> m_GpuPageSeen;
	IMatSceneUploadDX12 *m_pGpuUpload = nullptr;
	IComputeBuffer *m_pGpuSources, *m_pGpuArgs, *m_pGpuVisible, *m_pGpuPages;
	IComputeBuffer *m_pGpuClones = nullptr;
	IVertexBuffer *m_pGpuCorners;
	IIndexBuffer *m_pGpuIndices;
	CMaterialReference m_GpuMaterial, m_GpuCull, m_GpuScatter;
	IMaterialVar *m_pCullPlanes[FRUSTUM_NUMPLANES], *m_pCullEye, *m_pCullFade, *m_pCullCounts;
	IMaterialVar *m_pCardEye, *m_pCardFade, *m_pCardDither;
	CMaterialReference m_GpuPush;
	CTextureReference m_PushField[2];
	IComputeBuffer *m_pPushers;
	IMaterialVar *m_pPushPrevious, *m_pPushOutput, *m_pPushWindow, *m_pPushHistory;
	IMaterialVar *m_pCardMotion, *m_pCardPush, *m_pCardField;
	Vector4D m_GpuMotion, m_GpuWindow;
	int m_nPushFrame = -1, m_nPushIndex = 0, m_nPushers = 0, m_nBots = 0;
	CMaterialReference m_MotionMaterial;
	IMaterialVar *m_pMotionEye, *m_pMotionWind, *m_pMotionPush, *m_pMotionField;
	IMaterialVar *m_pMotionJitter;
	IMaterialVar *m_pPreviousPush, *m_pPreviousField, *m_pPreviousClip;
	Vector4D m_PreviousWindow;
	int m_nPreviousIndex = 0, m_nGrassFrame = -1;

	ShadowMapDetailOrientation_t m_ShadowOrientation;
	enum { SHADOW_ORIENTATION_HISTORY = 8 };
	ShadowMapDetailOrientation_t m_ShadowOrientationHistory[SHADOW_ORIENTATION_HISTORY];
	int m_nShadowOrientationCount, m_nNextShadowOrientation;
	uint32 m_nLastShadowOrientationGeneration;
	Vector m_ShadowCasterMins, m_ShadowCasterMaxs;
	bool m_bShadowCasterBounds;
	CUtlVector< ShadowBoundsNode_t > m_ShadowBoundsTree;
	ShadowReport_t m_ShadowReport;

	// State stored off for rendering detail sprites in a single leaf
	int m_nSpriteCount;
	int m_nFirstSprite;
	int m_nSortedLeaf;
	int m_nSortedFastLeaf;
	SortInfo_t *m_pSortInfo;
	SortInfo_t *m_pFastSortInfo;
	FastSpriteQuadBuildoutBufferX4_t *m_pBuildoutBuffer;

	bool m_bFirstLeaf;
	float m_flDetailFadeStart;
	float m_flDetailFadeEnd;
};


//-----------------------------------------------------------------------------
// System for dealing with detail objects
//-----------------------------------------------------------------------------
static CDetailObjectSystem s_DetailObjectSystem;
IDetailObjectSystem *g_pDetailObjectSystem = &s_DetailObjectSystem;

static ConVar r_detail_density( "r_detail_density", "1", FCVAR_ARCHIVE,
	"Ground-projected grass density on enhanced maps, rounded down to a power of two", true, 1, true, 64 );
static ConVar r_detail_sway( "r_detail_sway", "1", FCVAR_ARCHIVE, "Grass wind strength", true, 0, true, 2 );
static ConVar r_detail_push( "r_detail_push", "1", FCVAR_ARCHIVE, "Actors bend nearby grass", true, 0, true, 1 );

CON_COMMAND_F( r_detail_report, "Report GPU grass placement and per-view culling", FCVAR_CHEAT )
{
	s_DetailObjectSystem.ReportGpuCards();
}

static void DetailFadeCallback( IConVar *var, const char *pOldValue, float flOldValue )
{
	s_DetailObjectSystem.UpdateDetailFadeValues();
}
								   
ConVar cl_detaildist( "cl_detaildist", "1200", 0, "Distance at which detail props are no longer visible", DetailFadeCallback );
ConVar cl_detailfade( "cl_detailfade", "400", 0, "Distance across which detail props fade in", DetailFadeCallback );


// Matches vrad_restir::ComputeWorldCenter; lighting never follows card vertices.
static void DetailLightingPoint( const Vector &origin, const QAngle &angles,
	const DetailPropSpriteDict_t &dict, float scale, int type, Vector &point, Vector &normal )
{
	Vector right;
	AngleVectors( angles, NULL, &right, &normal );
	point = origin;
	if ( type == DETAIL_PROP_TYPE_SPRITE )
	{
		VectorMA( point, -0.5f * ( dict.m_UL.x + dict.m_LR.x ) * scale, right, point );
		VectorMA( point, 0.5f * ( dict.m_UL.y + dict.m_LR.y ) * scale, normal, point );
	}
}

static void DetailShadowTexCoords( CMeshBuilder &builder, const Vector &origin, const Vector4D &normal )
{
	if ( !s_DetailObjectSystem.UsesShadowLitSprites() )
		return;
	builder.TexCoord4f( 1, origin.x, origin.y, origin.z, 0 );
	builder.TexCoord4fv( 2, normal.Base() );
}

void CDetailModel::ShadowTexCoords( CMeshBuilder &builder ) const
{
	DetailShadowTexCoords( builder, m_ShadowLightingOrigin,
		Vector4D( m_ShadowLightingNormal.x, m_ShadowLightingNormal.y, m_ShadowLightingNormal.z, m_Orientation ) );
}

// Fast-path vertex advance: feature-lit sprites add their lighting point and normal as texcoords 1 and 2.
static inline void AdvanceFastSpriteVertex( CMeshBuilder &meshBuilder, bool bShadowLit, const Vector &origin, const Vector4D &normal )
{
	if ( bShadowLit )
	{
		meshBuilder.TexCoord4f( 1, origin.x, origin.y, origin.z, 0 );
		meshBuilder.TexCoord4fv( 2, normal.Base() );
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR | VTX_HAVENORMAL, 3>();
	}
	else
	{
		meshBuilder.AdvanceVertexF<VTX_HAVEPOS | VTX_HAVECOLOR | VTX_HAVENORMAL, 1>();
	}
}

//-----------------------------------------------------------------------------
// Initialization
//-----------------------------------------------------------------------------

CUtlMap<CDetailModel *, CDetailModel::LightStyleInfo_t> CDetailModel::gm_LightStylesMap( DefLessFunc( CDetailModel * ) );

bool CDetailModel::InitCommon( int index, const Vector& org, const QAngle& angles )
{
	VectorCopy( org, m_Origin );
	VectorCopy( angles, m_Angles );
	return true;
}


//-----------------------------------------------------------------------------
// Inline methods
//-----------------------------------------------------------------------------

// NOTE: If DetailPropType_t enum changes, change CDetailModel::QuadsToDraw
static int s_pQuadCount[4] =
{
	0, //DETAIL_PROP_TYPE_MODEL
	1, //DETAIL_PROP_TYPE_SPRITE
	4, //DETAIL_PROP_TYPE_SHAPE_CROSS
	3, //DETAIL_PROP_TYPE_SHAPE_TRI
};

inline int CDetailModel::QuadsToDraw() const
{
	return s_pQuadCount[m_Type];
}

	
//-----------------------------------------------------------------------------
// Data accessors
//-----------------------------------------------------------------------------
const Vector& CDetailModel::GetRenderOrigin( void )
{
	return m_Origin;
}

const QAngle& CDetailModel::GetRenderAngles( void )
{
	return m_Angles;
}

const matrix3x4_t &CDetailModel::RenderableToWorldTransform()
{
	// Setup our transform.
	static matrix3x4_t mat;
	AngleMatrix( GetRenderAngles(), GetRenderOrigin(), mat );
	return mat;
}

bool CDetailModel::GetAttachment( int number, matrix3x4_t &matrix )
{
	MatrixCopy( RenderableToWorldTransform(), matrix );
	return true;
}

bool CDetailModel::GetAttachment( int number, Vector &origin, QAngle &angles )
{
	origin = m_Origin;
	angles = m_Angles;
	return true;
}

bool CDetailModel::ComputeLightingOrigin( int nAttachmentIndex, Vector modelLightingCenter, const matrix3x4_t &matrix, Vector &transformedLightingCenter )
{
	if ( nAttachmentIndex <= 0 )
	{
		VectorTransform( modelLightingCenter, matrix, transformedLightingCenter );
	}
	else
	{
		matrix3x4_t attachmentTransform;
		GetAttachment( nAttachmentIndex, attachmentTransform );
		VectorTransform( modelLightingCenter, attachmentTransform, transformedLightingCenter );
	}
	return true;
}

bool CDetailModel::ShouldDraw()
{
	// Don't draw in commander mode
	return GetClientMode()->ShouldDrawDetailObjects();
}

void CDetailModel::GetRenderBounds( Vector& mins, Vector& maxs )
{
	if ( m_Type == DETAIL_PROP_TYPE_MODEL )
	{
		int nModelType = modelinfo->GetModelType( m_pModel );
		if ( nModelType == mod_studio || nModelType == mod_brush )
		{
			modelinfo->GetModelRenderBounds( GetModel(), mins, maxs );
		}
		else
		{
			mins.Init( 0,0,0 );
			maxs.Init( 0,0,0 );
		}
		return;
	}

	// NOTE: Sway isn't taken into account here
	DetailPropSpriteDict_t &dict = s_DetailObjectSystem.DetailSpriteDict( m_SpriteInfo.m_nSpriteIndex );
	Vector2D ul, lr;
	float flScale = m_SpriteInfo.m_flScale.GetFloat();
	Vector2DMultiply( dict.m_UL, flScale, ul );
	Vector2DMultiply( dict.m_LR, flScale, lr );
	float flSizeX = MAX( fabs(lr.x), fabs(ul.x) );
	float flSizeY = MAX( fabs(lr.y), fabs(ul.y) );
	float flRadius = sqrt( flSizeX * flSizeX + flSizeY * flSizeY );
	mins.Init( -flRadius, -flRadius, -flRadius );
	maxs.Init( flRadius, flRadius, flRadius );
}

IPVSNotify* CDetailModel::GetPVSNotifyInterface()
{
	return NULL;
}

void CDetailModel::GetRenderBoundsWorldspace( Vector& mins, Vector& maxs )
{
	DefaultRenderBoundsWorldspace( this, mins, maxs );
}

bool CDetailModel::ShouldReceiveProjectedTextures( int flags )
{
	return false;
}

int CDetailModel::GetRenderFlags( void )
{
	return 0;
}


void CDetailModel::GetShadowRenderBounds( Vector &mins, Vector &maxs, ShadowType_t shadowType )
{
	GetRenderBounds( mins, maxs );
}

ClientShadowHandle_t CDetailModel::GetShadowHandle() const
{
	return CLIENTSHADOW_INVALID_HANDLE;
}

ClientRenderHandle_t& CDetailModel::RenderHandle()
{
	AssertMsg( 0, "CDetailModel has no render handle" );
	return *((ClientRenderHandle_t*)NULL);
}	


//-----------------------------------------------------------------------------
// Render setup
//-----------------------------------------------------------------------------
bool CDetailModel::SetupBones( matrix3x4a_t *pBoneToWorldOut, int nMaxBones, int boneMask, float currentTime )
{
	if (!m_pModel)
		return false;

	// Setup our transform.
	matrix3x4_t parentTransform;
	const QAngle &vRenderAngles = GetRenderAngles();
	const Vector &vRenderOrigin = GetRenderOrigin();
	AngleMatrix( vRenderAngles, parentTransform );
	parentTransform[0][3] = vRenderOrigin.x;
	parentTransform[1][3] = vRenderOrigin.y;
	parentTransform[2][3] = vRenderOrigin.z;

	// Just copy it on down baby
	studiohdr_t *pStudioHdr = modelinfo->GetStudiomodel( m_pModel );
	for (int i = 0; i < pStudioHdr->numbones; i++) 
	{
		MatrixCopy( parentTransform, pBoneToWorldOut[i] );
	}

	return true;
}

void	CDetailModel::SetupWeights( const matrix3x4_t *pBoneToWorld, int nFlexWeightCount, float *pFlexWeights, float *pFlexDelayedWeights )
{
}

void	CDetailModel::DoAnimationEvents( void )
{
}


//-----------------------------------------------------------------------------
// Render baby!
//-----------------------------------------------------------------------------
const model_t* CDetailModel::GetModel( ) const
{
	return m_pModel;
}

int CDetailModel::DrawModel( int flags, const RenderableInstance_t &instance )
{
	if (( instance.m_nAlpha == 0) || (!m_pModel))
		return 0;

	render->SetBlend( instance.m_nAlpha / 255.0f );	
	int drawn = modelrender->DrawModel( 
		flags, 
		this,
		MODEL_INSTANCE_INVALID,
		-1,		// no entity index
		m_pModel,
		m_Origin,
		m_Angles,
		0,	// skin
		0,	// body
		0  // hitboxset
		);
	return drawn;
}


//-----------------------------------------------------------------------------
// Detail models stuff
//-----------------------------------------------------------------------------
CDetailModel::CDetailModel()
{
	m_Color.r = m_Color.g = m_Color.b = 255;
	m_Color.exponent = 0;
	m_bFlipped = 0;
	m_bHasLightStyle = 0;
	m_bIsTranslucent = false;

#ifdef USE_DETAIL_SHAPES
	m_pAdvInfo = NULL;
#endif
}

//-----------------------------------------------------------------------------
// Destructor
//-----------------------------------------------------------------------------
CDetailModel::~CDetailModel()
{
#ifdef USE_DETAIL_SHAPES
	// delete advanced
	if ( m_pAdvInfo )
	{
		delete m_pAdvInfo;
		m_pAdvInfo = NULL;
	}
#endif

	if ( m_bHasLightStyle )
		gm_LightStylesMap.Remove( this );
}


//-----------------------------------------------------------------------------
// Initialization
//-----------------------------------------------------------------------------
bool CDetailModel::Init( int index, const Vector& org, const QAngle& angles, 
	model_t* pModel, ColorRGBExp32 lighting, int lightstyle, unsigned char lightstylecount, 
	int orientation)
{
	m_Color = lighting;
	if ( lightstylecount > 0)
	{
		m_bHasLightStyle = 1;
		int iInfo = gm_LightStylesMap.Insert( this );
		if ( lightstyle >= 0x1000000 || lightstylecount >= 100  )
			Error( "Light style overflow\n" );
		gm_LightStylesMap[iInfo].m_LightStyle = lightstyle;
		gm_LightStylesMap[iInfo].m_LightStyleCount = lightstylecount;
	}
	m_Orientation = orientation;
	m_Type = DETAIL_PROP_TYPE_MODEL;
	m_pModel = pModel;
	m_bIsTranslucent = modelinfo->IsTranslucent( m_pModel );
	return InitCommon( index, org, angles );
}

bool CDetailModel::InitSprite( int index, bool bFlipped, const Vector& org, const QAngle& angles, unsigned short nSpriteIndex, 
	ColorRGBExp32 lighting, int lightstyle, unsigned char lightstylecount, int orientation, float flScale,
	unsigned char type, unsigned char shapeAngle, unsigned char shapeSize, unsigned char swayAmount )
{
	m_Color = lighting;
	if ( lightstylecount > 0)
	{
		m_bHasLightStyle = 1;
		int iInfo = gm_LightStylesMap.Insert( this );
		if ( lightstyle >= 0x1000000 || lightstylecount >= 100  )
			Error( "Light style overflow\n" );
		gm_LightStylesMap[iInfo].m_LightStyle = lightstyle;
		gm_LightStylesMap[iInfo].m_LightStyleCount = lightstylecount;
	}
	m_Orientation = orientation;
	m_SpriteInfo.m_nSpriteIndex = nSpriteIndex;
	m_Type = type;
	m_SpriteInfo.m_flScale.SetFloat( flScale );
	DetailLightingPoint( org, angles, s_DetailObjectSystem.DetailSpriteDict( nSpriteIndex ),
		flScale, type, m_ShadowLightingOrigin, m_ShadowLightingNormal );
	m_bIsTranslucent = true;

#ifdef USE_DETAIL_SHAPES
	m_pAdvInfo = NULL;
	Assert( type <= 3 );
	// precalculate angles for shapes
	if ( type == DETAIL_PROP_TYPE_SHAPE_TRI || type == DETAIL_PROP_TYPE_SHAPE_CROSS || swayAmount > 0 )
	{
		m_Angles = angles;
		InitShapedSprite( shapeAngle, shapeSize, swayAmount);
	}

#endif

	m_bFlipped = bFlipped;
	return InitCommon( index, org, angles );
}

#ifdef USE_DETAIL_SHAPES
void CDetailModel::InitShapedSprite( unsigned char shapeAngle, unsigned char shapeSize, unsigned char swayAmount )
{
	// Set up pointer to advanced shape properties object ( per instance )
	Assert( m_pAdvInfo == NULL );
	m_pAdvInfo = new DetailModelAdvInfo_t;
	Assert( m_pAdvInfo );

	if ( m_pAdvInfo )
	{
		m_pAdvInfo->m_iShapeAngle = shapeAngle;
		m_pAdvInfo->m_flSwayAmount = (float)swayAmount / 255.0f;
		m_pAdvInfo->m_flShapeSize = (float)shapeSize / 255.0f;
		m_pAdvInfo->m_vecCurrentAvoid = vec3_origin;
		m_pAdvInfo->m_flSwayYaw = random->RandomFloat( 0, 180 );
	}

	switch ( m_Type )
	{
	case DETAIL_PROP_TYPE_SHAPE_TRI:
		InitShapeTri();
		break;

	case DETAIL_PROP_TYPE_SHAPE_CROSS:
		InitShapeCross();
		break;

	default:	// sprite will get here
		break;
	}
}

void CDetailModel::InitShapeTri( void )
{
	// store the three sets of directions
	matrix3x4_t matrix;

	// Convert roll/pitch only to matrix
	AngleMatrix( m_Angles, matrix );

	// calculate the vectors for the three sides so they can be used in the sorting test
	// as well as in drawing
	for ( int i=0; i<3; i++ )
	{		
		// Convert desired rotation to angles
		QAngle anglesRotated( m_pAdvInfo->m_iShapeAngle, i*120, 0 );

		Vector rotForward, rotRight, rotUp;
		AngleVectors( anglesRotated, &rotForward, &rotRight, &rotUp );

		// Rotate direction vectors
		VectorRotate( rotForward, matrix, m_pAdvInfo->m_vecAnglesForward[i] );
		VectorRotate( rotRight, matrix, m_pAdvInfo->m_vecAnglesRight[i] );
		VectorRotate( rotUp, matrix, m_pAdvInfo->m_vecAnglesUp[i] );
	}
}

void CDetailModel::InitShapeCross( void )
{
	AngleVectors( m_Angles,
		&m_pAdvInfo->m_vecAnglesForward[0],
		&m_pAdvInfo->m_vecAnglesRight[0],
		&m_pAdvInfo->m_vecAnglesUp[0] );
}
#endif

//-----------------------------------------------------------------------------
// Color, alpha modulation
//-----------------------------------------------------------------------------
void CDetailModel::GetColorModulation( float *color )
{
	if (mat_fullbright.GetInt() == 1)
	{
		color[0] = color[1] = color[2] = 1.0f;
		return;
	}

	Vector tmp;
	Vector normal( 1, 0, 0);
	engine->ComputeDynamicLighting( m_Origin, &normal, tmp );

	float val = engine->LightStyleValue( 0 );
	color[0] = tmp[0] + val * TexLightToLinear( m_Color.r, m_Color.exponent );
	color[1] = tmp[1] + val * TexLightToLinear( m_Color.g, m_Color.exponent );
	color[2] = tmp[2] + val * TexLightToLinear( m_Color.b, m_Color.exponent );

	// Add in the lightstyles
	if ( m_bHasLightStyle )
	{
		int iInfo = gm_LightStylesMap.Find( this );
		Assert( iInfo != gm_LightStylesMap.InvalidIndex() );
		if ( iInfo != gm_LightStylesMap.InvalidIndex() )
		{
			int nLightStyles = gm_LightStylesMap[iInfo].m_LightStyleCount;
			int iLightStyle = gm_LightStylesMap[iInfo].m_LightStyle;
			for (int i = 0; i < nLightStyles; ++i)
			{
				DetailPropLightstylesLump_t& lighting = s_DetailObjectSystem.DetailLighting( iLightStyle + i );
				val = engine->LightStyleValue( lighting.m_Style );
				if (val != 0)
				{
					color[0] += val * TexLightToLinear( lighting.m_Lighting.r, lighting.m_Lighting.exponent ); 
					color[1] += val * TexLightToLinear( lighting.m_Lighting.g, lighting.m_Lighting.exponent ); 
					color[2] += val * TexLightToLinear( lighting.m_Lighting.b, lighting.m_Lighting.exponent ); 
				}
			}
		}
	}

	// Gamma correct....
	engine->LinearToGamma( color, color );
}


//-----------------------------------------------------------------------------
// Is the model itself translucent, regardless of modulation?
//-----------------------------------------------------------------------------
bool CDetailModel::IsDetailModelTranslucent()
{
	// FIXME: This is only true for my first pass of this feature
	if (m_Type >= DETAIL_PROP_TYPE_SPRITE)
		return true;

	return modelinfo->IsTranslucent(GetModel());
}


//-----------------------------------------------------------------------------
// Computes the render angles for screen alignment
//-----------------------------------------------------------------------------
void CDetailModel::ComputeAngles( void )
{
	switch( m_Orientation )
	{
	case 0:
		break;

	case 1:
		{
			Vector vecDir;
			VectorSubtract( CurrentViewOrigin(), m_Origin, vecDir );
			VectorAngles( vecDir, m_Angles );
		}
		break;

	case 2:
		{
			Vector vecDir;
			VectorSubtract( CurrentViewOrigin(), m_Origin, vecDir );
			vecDir.z = 0.0f;
			VectorAngles( vecDir, m_Angles );
		}
		break;
	}
}


//-----------------------------------------------------------------------------
// Select which rendering func to call
//-----------------------------------------------------------------------------
void CDetailModel::DrawSprite( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly, ShadowMapDepthFootprint_t *footprint )
{
	switch( m_Type )
	{
#ifdef USE_DETAIL_SHAPES
	case DETAIL_PROP_TYPE_SHAPE_CROSS:
		DrawTypeShapeCross( meshBuilder, nAlpha, bShadowOnly, footprint );
		break;

	case DETAIL_PROP_TYPE_SHAPE_TRI:
		DrawTypeShapeTri( meshBuilder, nAlpha, bShadowOnly, footprint );
		break;
#endif
	case DETAIL_PROP_TYPE_SPRITE:
		DrawTypeSprite( meshBuilder, nAlpha, bShadowOnly, footprint );
		break;

	default:
		Assert(0);
		if ( footprint )
			footprint->SetFull();
		break;
	}
}


//-----------------------------------------------------------------------------
// Draws the single sprite type
//-----------------------------------------------------------------------------
void CDetailModel::DrawTypeSprite( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly, ShadowMapDepthFootprint_t *footprint )
{
	Assert( m_Type == DETAIL_PROP_TYPE_SPRITE );

	Vector vecColor;
	GetColorModulation( vecColor.Base() );

	unsigned char color[4];
	color[0] = (unsigned char)(vecColor[0] * 255.0f);
	color[1] = (unsigned char)(vecColor[1] * 255.0f);
	color[2] = (unsigned char)(vecColor[2] * 255.0f);
	color[3] = nAlpha;

	DetailPropSpriteDict_t &dict = s_DetailObjectSystem.DetailSpriteDict( m_SpriteInfo.m_nSpriteIndex );

	Vector vecOrigin, dx, dy, dz;
	AngleVectors( m_Angles, &dz, &dx, &dy );

	Vector2D ul, lr;
	float scale = m_SpriteInfo.m_flScale.GetFloat();
	Vector2DMultiply( dict.m_UL, scale, ul );
	Vector2DMultiply( dict.m_LR, scale, lr );

#ifdef USE_DETAIL_SHAPES
	if ( !bShadowOnly )
		UpdatePlayerAvoid();

	Vector vecSway = vec3_origin;

	if ( !bShadowOnly && m_pAdvInfo )
	{
		vecSway = m_pAdvInfo->m_vecCurrentAvoid * m_SpriteInfo.m_flScale.GetFloat();
		float flSwayAmplitude = m_pAdvInfo->m_flSwayAmount * cl_detail_max_sway.GetFloat();
		if ( flSwayAmplitude > 0 )
		{
			// sway based on time plus a random seed that is constant for this instance of the sprite
			vecSway += dx * sin(gpGlobals->curtime+m_Origin.x) * flSwayAmplitude;
		}
	}
#endif

	VectorMA( m_Origin, ul.x, dx, vecOrigin );
	VectorMA( vecOrigin, ul.y, dy, vecOrigin );
	dx *= (lr.x - ul.x);
	dy *= (lr.y - ul.y);

	Vector2D texul, texlr;
	texul = dict.m_TexUL;
	texlr = dict.m_TexLR;

	if ( !m_bFlipped )
	{
		texul.x = dict.m_TexLR.x;
		texlr.x = dict.m_TexUL.x;
	}

	Vector quad[4];
#ifndef USE_DETAIL_SHAPES
	quad[0] = vecOrigin;
#else
	quad[0] = vecOrigin + vecSway;
#endif
	meshBuilder.Position3fv( quad[0].Base() );

	meshBuilder.Color4ubv( color );
	meshBuilder.TexCoord2fv( 0, texul.Base() );
	meshBuilder.Normal3fv( &dz.x );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();

	vecOrigin += dy;
	quad[1] = vecOrigin;
	meshBuilder.Position3fv( quad[1].Base() );
	meshBuilder.Color4ubv( color );
	meshBuilder.TexCoord2f( 0, texul.x, texlr.y );
	meshBuilder.Normal3fv( &dz.x );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();

	vecOrigin += dx;
	quad[2] = vecOrigin;
	meshBuilder.Position3fv( quad[2].Base() );
	meshBuilder.Color4ubv( color );
	meshBuilder.TexCoord2fv( 0, texlr.Base() );
	meshBuilder.Normal3fv( &dz.x );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();

	vecOrigin -= dy;
#ifndef USE_DETAIL_SHAPES
	quad[3] = vecOrigin;
#else
	quad[3] = vecOrigin + vecSway;
#endif
	meshBuilder.Position3fv( quad[3].Base() );
	meshBuilder.Color4ubv( color );
	meshBuilder.TexCoord2f( 0, texlr.x, texul.y );
	meshBuilder.Normal3fv( &dz.x );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();
	if ( footprint )
		footprint->AddQuad( quad );
}

//-----------------------------------------------------------------------------
// draws a procedural model, cross shape
// two perpendicular sprites
//-----------------------------------------------------------------------------
#ifdef USE_DETAIL_SHAPES
void CDetailModel::DrawTypeShapeCross( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly, ShadowMapDepthFootprint_t *footprint )
{
	Assert( m_Type == DETAIL_PROP_TYPE_SHAPE_CROSS );

	Vector vecColor;
	GetColorModulation( vecColor.Base() );

	unsigned char color[4];
	color[0] = (unsigned char)(vecColor[0] * 255.0f);
	color[1] = (unsigned char)(vecColor[1] * 255.0f);
	color[2] = (unsigned char)(vecColor[2] * 255.0f);
	color[3] = nAlpha;

	DetailPropSpriteDict_t &dict = s_DetailObjectSystem.DetailSpriteDict( m_SpriteInfo.m_nSpriteIndex );

	Vector2D texul, texlr;
	texul = dict.m_TexUL;
	texlr = dict.m_TexLR;

	// What a shameless re-use of bits (m_pModel == 0 when it should be flipped horizontally)
	if ( !m_pModel )
	{
		texul.x = dict.m_TexLR.x;
		texlr.x = dict.m_TexUL.x;
	}

	Vector2D texumid, texlmid;
	texumid.y = texul.y;
	texlmid.y = texlr.y;
	texumid.x = texlmid.x = ( texul.x + texlr.x ) / 2;

	Vector2D texll;
	texll.x = texul.x;
	texll.y = texlr.y;

	Vector2D ul, lr;
	float flScale = m_SpriteInfo.m_flScale.GetFloat();
	Vector2DMultiply( dict.m_UL, flScale, ul );
	Vector2DMultiply( dict.m_LR, flScale, lr );

	float flSizeX = ( lr.x - ul.x ) / 2;
	float flSizeY = ( lr.y - ul.y );

	// Cached caster cards have authored, immutable geometry. Only the
	// ordinary receiver pass updates avoidance or evaluates time-based sway.
	Vector vecSway = vec3_origin;
	if ( !bShadowOnly )
	{
		UpdatePlayerAvoid();
		vecSway = m_pAdvInfo->m_vecCurrentAvoid * flSizeX * 2;
		float flSwayAmplitude = m_pAdvInfo->m_flSwayAmount * cl_detail_max_sway.GetFloat();
		if ( flSwayAmplitude > 0 )
			vecSway += UTIL_YawToVector( m_pAdvInfo->m_flSwayYaw ) * sin(gpGlobals->curtime+m_Origin.x) * flSwayAmplitude;
	}

	Vector vecOrigin;
	VectorMA( m_Origin, ul.y, m_pAdvInfo->m_vecAnglesUp[0], vecOrigin );

	Vector forward, right, up;
	forward = m_pAdvInfo->m_vecAnglesForward[0] * flSizeX;
	right = m_pAdvInfo->m_vecAnglesRight[0] * flSizeX;
	up = m_pAdvInfo->m_vecAnglesUp[0] * flSizeY;

	// figure out drawing order so the branches sort properly
	// do dot products with the forward and right vectors to determine the quadrant the viewer is in
	// assume forward points North , right points East
	/*
			   N
			   |
			3  |  0
		  W---------E
			2  |  1
			   |
			   S
	*/ 
	// eg if they are in quadrant 0, set iBranch to 0, and the draw order will be
	// 0, 1, 2, 3, or South, west, north, east
	Vector viewOffset = bShadowOnly ? vec3_origin : CurrentViewOrigin() - m_Origin;
	bool bForward = ( DotProduct( forward, viewOffset ) > 0 );
	bool bRight = ( DotProduct( right, viewOffset ) > 0 );	
	int iBranch = bForward ? ( bRight ? 0 : 3 ) : ( bRight ? 1 : 2 );

	//debugoverlay->AddLineOverlay( m_Origin, m_Origin + right * 20, 255, 0, 0, true, 0.01 );
	//debugoverlay->AddLineOverlay( m_Origin, m_Origin + forward * 20, 0, 0, 255, true, 0.01 );

	int iDrawn = 0;
	while( iDrawn < 4 )
	{
		switch( iBranch )
		{
		case 0:		// south
			DrawSwayingQuad( meshBuilder, vecOrigin, vecSway, texumid, texlr, color, -forward, up, footprint );
			break;
		case 1:		// west
			DrawSwayingQuad( meshBuilder, vecOrigin, vecSway, texumid, texll, color, -right, up, footprint );
			break;
		case 2:		// north
			DrawSwayingQuad( meshBuilder, vecOrigin, vecSway, texumid, texll, color, forward, up, footprint );
			break;
		case 3:		// east
			DrawSwayingQuad( meshBuilder, vecOrigin, vecSway, texumid, texlr, color, right, up, footprint );
			break;
		}

		iDrawn++;
		iBranch++;
		if ( iBranch > 3 )
			iBranch = 0;
	}	
}
#endif

//-----------------------------------------------------------------------------
// draws a procedural model, tri shape
//-----------------------------------------------------------------------------
#ifdef USE_DETAIL_SHAPES
void CDetailModel::DrawTypeShapeTri( CMeshBuilder &meshBuilder, uint8 nAlpha, bool bShadowOnly, ShadowMapDepthFootprint_t *footprint )
{
	Assert( m_Type == DETAIL_PROP_TYPE_SHAPE_TRI );

	Vector vecColor;
	GetColorModulation( vecColor.Base() );

	unsigned char color[4];
	color[0] = (unsigned char)(vecColor[0] * 255.0f);
	color[1] = (unsigned char)(vecColor[1] * 255.0f);
	color[2] = (unsigned char)(vecColor[2] * 255.0f);
	color[3] = nAlpha;

	DetailPropSpriteDict_t &dict = s_DetailObjectSystem.DetailSpriteDict( m_SpriteInfo.m_nSpriteIndex );

	Vector2D texul, texlr;
	texul = dict.m_TexUL;
	texlr = dict.m_TexLR;

	// What a shameless re-use of bits (m_pModel == 0 when it should be flipped horizontally)
	if ( !m_pModel )
	{
		texul.x = dict.m_TexLR.x;
		texlr.x = dict.m_TexUL.x;
	}

	Vector2D ul, lr;
	float flScale = m_SpriteInfo.m_flScale.GetFloat();
	Vector2DMultiply( dict.m_UL, flScale, ul );
	Vector2DMultiply( dict.m_LR, flScale, lr );

	// sort the sides relative to the view origin
	Vector viewOffset = bShadowOnly ? vec3_origin : CurrentViewOrigin() - m_Origin;

	// three sides, A, B, C, counter-clockwise from A is the unrotated side
	bool bOutsideA = DotProduct( m_pAdvInfo->m_vecAnglesForward[0], viewOffset ) > 0;
	bool bOutsideB = DotProduct( m_pAdvInfo->m_vecAnglesForward[1], viewOffset ) > 0;
	bool bOutsideC = DotProduct( m_pAdvInfo->m_vecAnglesForward[2], viewOffset ) > 0;

	int iBranch = 0;
	if ( bOutsideA && !bOutsideB )
		iBranch = 1;
	else if ( bOutsideB && !bOutsideC )
		iBranch = 2;

	float flHeight, flWidth;
	flHeight = (lr.y - ul.y);
	flWidth = (lr.x - ul.x);

	Vector vecOrigin;
	Vector vecHeight, vecWidth;

	Vector vecSwayYaw = vec3_origin;
	float flSwayAmplitude = 0;
	if ( !bShadowOnly )
	{
		UpdatePlayerAvoid();
		vecSwayYaw = UTIL_YawToVector( m_pAdvInfo->m_flSwayYaw );
		flSwayAmplitude = m_pAdvInfo->m_flSwayAmount * cl_detail_max_sway.GetFloat();
	}

	int iDrawn = 0;
	while( iDrawn < 3 )
	{
		vecHeight = m_pAdvInfo->m_vecAnglesUp[iBranch] * flHeight;
		vecWidth = m_pAdvInfo->m_vecAnglesRight[iBranch] * flWidth;

		VectorMA( m_Origin, ul.x, m_pAdvInfo->m_vecAnglesRight[iBranch], vecOrigin );
		VectorMA( vecOrigin, ul.y, m_pAdvInfo->m_vecAnglesUp[iBranch], vecOrigin );
		VectorMA( vecOrigin, m_pAdvInfo->m_flShapeSize*flWidth, m_pAdvInfo->m_vecAnglesForward[iBranch], vecOrigin );

		Vector vecSway = vec3_origin;
		if ( !bShadowOnly )
		{
			// Receiver sway varies per side; shadow-only geometry stays fixed.
			vecSway = m_pAdvInfo->m_vecCurrentAvoid * flWidth +
				vecSwayYaw * sin(gpGlobals->curtime+m_Origin.x+iBranch) * flSwayAmplitude;
		}

		DrawSwayingQuad( meshBuilder, vecOrigin, vecSway, texul, texlr, color, vecWidth, vecHeight, footprint );
		
		iDrawn++;
		iBranch++;
		if ( iBranch > 2 )
			iBranch = 0;
	}	
}
#endif

//-----------------------------------------------------------------------------
// checks for nearby players and pushes the detail to the side
//-----------------------------------------------------------------------------
#ifdef USE_DETAIL_SHAPES
void CDetailModel::UpdatePlayerAvoid( void )
{
	float flForce = cl_detail_avoid_force.GetFloat();

	if ( flForce < 0.1 )
		return;

	if ( m_pAdvInfo == NULL )
		return;

	// get players in a radius
	float flRadius = cl_detail_avoid_radius.GetFloat();
	float flRecoverSpeed = cl_detail_avoid_recover_speed.GetFloat();

	Vector vecAvoid;
	C_BaseEntity *pEnt;

	float flMaxForce = 0;
	Vector vecMaxAvoid(0,0,0);

	CPlayerEnumerator avoid( flRadius, m_Origin );
	partition->EnumerateElementsInSphere( PARTITION_CLIENT_SOLID_EDICTS, m_Origin, flRadius, false, &avoid );

	// Okay, decide how to avoid if there's anything close by
	int c = avoid.GetObjectCount();
	for ( int i=0; i<c+1; i++ )	// +1 for the local player we tack on the end
	{
		if ( i == c )
		{
			pEnt = C_BasePlayer::GetLocalPlayer();
			if ( !pEnt ) continue;
		}
		else
			pEnt = avoid.GetObject( i );
		
		vecAvoid = m_Origin - pEnt->GetAbsOrigin();
		vecAvoid.z = 0;

		float flDist = vecAvoid.Length2D();

		if ( flDist > flRadius )
			continue;

		float flForceScale = RemapValClamped( flDist, 0, flRadius, flForce, 0.0 );

		if ( flForceScale > flMaxForce )
		{
			flMaxForce = flForceScale;
			vecAvoid.NormalizeInPlace();
			vecAvoid *= flMaxForce;
			vecMaxAvoid = vecAvoid;
		}
	}

	// if we are being moved, move fast. Else we recover at a slow rate
	if ( vecMaxAvoid.Length2D() > m_pAdvInfo->m_vecCurrentAvoid.Length2D() )
		flRecoverSpeed = 10;	// fast approach

	m_pAdvInfo->m_vecCurrentAvoid[0] = Approach( vecMaxAvoid[0], m_pAdvInfo->m_vecCurrentAvoid[0], flRecoverSpeed );
	m_pAdvInfo->m_vecCurrentAvoid[1] = Approach( vecMaxAvoid[1], m_pAdvInfo->m_vecCurrentAvoid[1], flRecoverSpeed );
	m_pAdvInfo->m_vecCurrentAvoid[2] = Approach( vecMaxAvoid[2], m_pAdvInfo->m_vecCurrentAvoid[2], flRecoverSpeed );
}
#endif

//-----------------------------------------------------------------------------
// draws a quad that sways on the top two vertices
// pass vecOrigin as the top left vertex position
//-----------------------------------------------------------------------------
#ifdef USE_DETAIL_SHAPES
void CDetailModel::DrawSwayingQuad( CMeshBuilder &meshBuilder, Vector vecOrigin, Vector vecSway, Vector2D texul, Vector2D texlr, unsigned char *color,
								   Vector width, Vector height, ShadowMapDepthFootprint_t *footprint )
{
	Vector quad[4];
	quad[0] = vecOrigin + vecSway;
	meshBuilder.Position3fv( quad[0].Base() );
	meshBuilder.TexCoord2fv( 0, texul.Base() );
	meshBuilder.Color4ubv( color );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();

	vecOrigin += height;
	quad[1] = vecOrigin;
	meshBuilder.Position3fv( quad[1].Base() );
	meshBuilder.TexCoord2f( 0, texul.x, texlr.y );
	meshBuilder.Color4ubv( color );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();

	vecOrigin += width;
	quad[2] = vecOrigin;
	meshBuilder.Position3fv( quad[2].Base() );
	meshBuilder.TexCoord2fv( 0, texlr.Base() );
	meshBuilder.Color4ubv( color );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();

	vecOrigin -= height;
	quad[3] = vecOrigin + vecSway;
	meshBuilder.Position3fv( quad[3].Base() );
	meshBuilder.TexCoord2f( 0, texlr.x, texul.y );
	meshBuilder.Color4ubv( color );
	ShadowTexCoords( meshBuilder );
	meshBuilder.AdvanceVertex();
	if ( footprint )
		footprint->AddQuad( quad );
}
#endif

//-----------------------------------------------------------------------------
// constructor, destructor
//-----------------------------------------------------------------------------
CDetailObjectSystem::CDetailObjectSystem() : m_DetailSpriteDict( 0, 32 ), m_DetailObjectDict( 0, 32 ), m_DetailSpriteDictFlipped( 0, 32 )
{
	m_pFastSpriteData = NULL;
	m_pSortInfo = NULL;
	m_pFastSortInfo = NULL;
	m_pBuildoutBuffer = NULL;
	m_nFastSpriteBlocks = 0;
	memset( &m_ShadowOrientation, 0, sizeof( m_ShadowOrientation ) );
	m_nShadowOrientationCount = m_nNextShadowOrientation = 0;
	m_nLastShadowOrientationGeneration = 0;
	m_bShadowCasterBounds = false;
	memset( &m_ShadowReport, 0, sizeof( m_ShadowReport ) );
}

void CDetailObjectSystem::FreeSortBuffers( void )
{
	if ( m_pSortInfo )
	{
		MemAlloc_FreeAligned(  m_pSortInfo );
		m_pSortInfo = NULL;
	}
	if ( m_pFastSortInfo )
	{
		MemAlloc_FreeAligned(  m_pFastSortInfo );
		m_pFastSortInfo = NULL;
	}
	if ( m_pBuildoutBuffer )
	{
		MemAlloc_FreeAligned(  m_pBuildoutBuffer );
		m_pBuildoutBuffer = NULL;
	}
}

CDetailObjectSystem::~CDetailObjectSystem()
{
	if ( m_pFastSpriteData )
	{
		MemAlloc_FreeAligned( m_pFastSpriteData );
		m_pFastSpriteData = NULL;
	}
	FreeSortBuffers();

}

	   
//-----------------------------------------------------------------------------
// Level init, shutdown
//-----------------------------------------------------------------------------
void CDetailObjectSystem::LevelInitPreEntity()
{
	if ( m_pFastSpriteData )
	{
		MemAlloc_FreeAligned( m_pFastSpriteData );
		m_pFastSpriteData = NULL;
	}
	FreeSortBuffers();

	// Prepare the translucent detail sprite material; we only have 1!
	const char *pDetailSpriteMaterial = DETAIL_SPRITE_MATERIAL;
	C_World *pWorld = GetClientWorldEntity();
	if ( pWorld && pWorld->GetDetailSpriteMaterial() && *(pWorld->GetDetailSpriteMaterial()) )
	{
		pDetailSpriteMaterial = pWorld->GetDetailSpriteMaterial(); 
	}

	m_DetailSpriteMaterial.Init( pDetailSpriteMaterial, TEXTURE_GROUP_OTHER );
	m_DetailWireframeMaterial.Init( "debug/debugspritewireframe", TEXTURE_GROUP_OTHER );

	// Version check
	if (engine->GameLumpVersion( GAMELUMP_DETAIL_PROPS ) < 4)
	{
		Warning("Map uses old detail prop file format.. ignoring detail props\n");
		return;
	}

	MEM_ALLOC_CREDIT();

	// Unserialize
	int size = engine->GameLumpSize( GAMELUMP_DETAIL_PROPS );
	CUtlMemory<unsigned char> fileMemory;
	fileMemory.EnsureCapacity( size );
	if (engine->LoadGameLump( GAMELUMP_DETAIL_PROPS, fileMemory.Base(), size ))
	{
		CUtlBuffer buf( fileMemory.Base(), size, CUtlBuffer::READ_ONLY );
		UnserializeModelDict( buf );

		switch (engine->GameLumpVersion( GAMELUMP_DETAIL_PROPS ) )
		{
		case 4:
			UnserializeDetailSprites( buf );
			UnserializeModels( buf );
			CacheShadowCasterBounds();
			break;
		}
	}

	if ( m_DetailObjects.Count() || m_DetailSpriteDict.Count() )
	{
		// There are detail objects in the level, so precache the material
		PrecacheMaterial( DETAIL_SPRITE_MATERIAL );
		IMaterial *pMat = m_DetailSpriteMaterial;
		// adjust for non-square textures (cropped)
		float flRatio = pMat->GetMappingWidth() / pMat->GetMappingHeight();
		if ( flRatio > 1.0 )
		{
			for( int i = 0; i<m_DetailSpriteDict.Count(); i++ )
			{
				m_DetailSpriteDict[i].m_TexUL.y *= flRatio;
				m_DetailSpriteDict[i].m_TexLR.y *= flRatio;
				m_DetailSpriteDictFlipped[i].m_TexUL.y *= flRatio;
				m_DetailSpriteDictFlipped[i].m_TexLR.y *= flRatio;
			}
		}
	}

	int detailPropLightingLump;
	if( g_pMaterialSystemHardwareConfig->GetHDRType() != HDR_TYPE_NONE )
	{
		detailPropLightingLump = GAMELUMP_DETAIL_PROP_LIGHTING_HDR;
	}
	else
	{
		detailPropLightingLump = GAMELUMP_DETAIL_PROP_LIGHTING;
	}
	size = engine->GameLumpSize( detailPropLightingLump );

	fileMemory.EnsureCapacity( size );
	if (engine->LoadGameLump( detailPropLightingLump, fileMemory.Base(), size ))
	{
		CUtlBuffer buf( fileMemory.Base(), size, CUtlBuffer::READ_ONLY );
		UnserializeModelLighting( buf );
	}
}


void CDetailObjectSystem::UpdateDetailFadeValues()
{
	m_flDetailFadeEnd = cl_detaildist.GetInt();
	m_flDetailFadeStart = m_flDetailFadeEnd - cl_detailfade.GetInt();
	if ( m_flDetailFadeStart < 0 )
	{
		m_flDetailFadeStart = 0;
	}

	if ( GetDetailController() )
	{
		m_flDetailFadeStart = MIN( m_flDetailFadeStart, GetDetailController()->m_flFadeStartDist );
		m_flDetailFadeEnd = MIN( m_flDetailFadeEnd, GetDetailController()->m_flFadeEndDist );
	}
}

void CDetailObjectSystem::LevelInitPostEntity()
{
	const char *pDetailSpriteMaterial = DETAIL_SPRITE_MATERIAL;
	C_World *pWorld = GetClientWorldEntity();
	if ( pWorld && pWorld->GetDetailSpriteMaterial() && *(pWorld->GetDetailSpriteMaterial()) )
	{
		pDetailSpriteMaterial = pWorld->GetDetailSpriteMaterial(); 
	}
	m_DetailSpriteMaterial.Init( pDetailSpriteMaterial, TEXTURE_GROUP_OTHER );
	InitShadowSpriteMaterials();
	UpdateDetailFadeValues();
	if ( m_bGpuSprites )
		BuildGpuCards();
}

void CDetailObjectSystem::BuildGpuCards()
{
	const auto unorm = []( float value )
	{
		return uint16( RoundFloatToInt( clamp( value, 0.0f, 1.0f ) * 65535 ) );
	};
	for ( auto &card : m_GpuSources )
	{
		const auto &def = ( card.rect[1] ? m_DetailSpriteDict : m_DetailSpriteDictFlipped )[card.rect[0]];
		card.rect[0] = unorm( def.m_TexUL.x );
		card.rect[1] = unorm( def.m_TexUL.y );
		card.rect[2] = unorm( def.m_TexLR.x );
		card.rect[3] = unorm( def.m_TexLR.y );
	}

	const uint32 count = m_GpuSources.Count();
	for ( auto &caster : m_GpuCasters )
		caster.set.leaves.EnsureCapacity( count );
	m_pDepthEye = m_GpuDepth->FindVar( "$detaileye", nullptr );
	m_pDepthMotion = m_GpuDepth->FindVar( "$detailmotion", nullptr );
	m_pDepthPush = m_GpuDepth->FindVar( "$detailpush", nullptr );
	m_pDepthField = m_GpuDepth->FindVar( "$detailpushtexture", nullptr );
	m_nGpuDensity = 0;
	m_pGpuUpload = static_cast<IMatSceneUploadDX12 *>( materials->QueryInterface( MATSCENEUPLOAD_DX12_INTERFACE_VERSION ) );
	const auto structured = ComputeBufferKindDX12::Structured;
	m_pGpuSources = m_pGpuUpload->CreateBuffer( { count, sizeof( DetailCard_t ), structured } );
	m_pGpuArgs = m_pGpuUpload->CreateBuffer( { 30, 4, ComputeBufferKindDX12::Raw } );
	m_pGpuPages = m_pGpuUpload->CreateUploadBuffer( 65535, sizeof( uint32 ) );
	m_bGpuDirty = true;
	materials->AddRestoreFunc( RestoreGpuCards );

	CMatRenderContextPtr context( materials );
	m_pGpuCorners = context->CreateStaticVertexBuffer( VERTEX_POSITION, 4, TEXTURE_GROUP_OTHER );
	m_pGpuIndices = context->CreateStaticIndexBuffer( MATERIAL_INDEX_FORMAT_16BIT, 6, TEXTURE_GROUP_OTHER );
	const float corners[4][3] = { { 1, 0, 0 }, { 1, 1, 0 }, { -1, 1, 0 }, { -1, 0, 0 } };
	const uint16 indices[] = { 0, 1, 2, 0, 2, 3 };
	VertexDesc_t vd;
	m_pGpuCorners->Lock( 4, false, vd );
	for ( int i = 0; i < 4; ++i )
		memcpy( reinterpret_cast<byte *>( vd.m_pPosition ) + vd.m_VertexSize_Position * i, corners[i], sizeof( corners[i] ) );
	m_pGpuCorners->Unlock( 4, vd );
	IndexDesc_t id;
	m_pGpuIndices->Lock( 6, false, id );
	memcpy( id.m_pIndices, indices, sizeof( indices ) );
	m_pGpuIndices->Unlock( 6, id );

	m_GpuCull.Init( "dx12/detail_cull", new KeyValues( "DX12_DetailCull" ) );
	m_GpuScatter.Init( "dx12/detail_scatter", new KeyValues( "DX12_DetailScatter" ) );
	for ( int i = 0; i < FRUSTUM_NUMPLANES; ++i )
		m_pCullPlanes[i] = m_GpuCull->FindVar( VarArgs( "$cullplane%d", i ), nullptr );
	m_pCullEye = m_GpuCull->FindVar( "$culleye", nullptr );
	m_pCullFade = m_GpuCull->FindVar( "$cullfade", nullptr );
	m_pCullCounts = m_GpuCull->FindVar( "$cullcounts", nullptr );
	m_pCardEye = m_GpuMaterial->FindVar( "$detaileye", nullptr );
	m_pCardFade = m_GpuMaterial->FindVar( "$detailfade", nullptr );
	m_pCardDither = m_GpuMaterial->FindVar( "$alphatestdither", nullptr );
	m_pCardMotion = m_GpuMaterial->FindVar( "$detailmotion", nullptr );
	m_pCardPush = m_GpuMaterial->FindVar( "$detailpush", nullptr );
	m_pCardField = m_GpuMaterial->FindVar( "$detailpushtexture", nullptr );
	m_GpuPush.Init( "dx12/detail_push", new KeyValues( "DX12_DetailPush" ) );
	m_pPushPrevious = m_GpuPush->FindVar( "$previous", nullptr );
	m_pPushOutput = m_GpuPush->FindVar( "$output", nullptr );
	m_pPushWindow = m_GpuPush->FindVar( "$window", nullptr );
	m_pPushHistory = m_GpuPush->FindVar( "$history", nullptr );
	m_pPushers = m_pGpuUpload->CreateUploadBuffer( 32, 32 );
	m_nPushFrame = -1;
	m_nGrassFrame = -1;
	m_MotionMaterial.Init( "dx12/detail_motion", new KeyValues( "DX12_DetailMotion" ) );
	m_pMotionEye = m_MotionMaterial->FindVar( "$detaileye", nullptr );
	m_pMotionJitter = m_MotionMaterial->FindVar( "$detailfade", nullptr );
	m_pMotionWind = m_MotionMaterial->FindVar( "$detailmotion", nullptr );
	m_pMotionPush = m_MotionMaterial->FindVar( "$detailpush", nullptr );
	m_pMotionField = m_MotionMaterial->FindVar( "$detailpushtexture", nullptr );
	m_pPreviousPush = m_MotionMaterial->FindVar( "$previouspush", nullptr );
	m_pPreviousField = m_MotionMaterial->FindVar( "$previousfield", nullptr );
	m_pPreviousClip = m_MotionMaterial->FindVar( "$previousclip", nullptr );
	m_GpuWindow.Init();
	auto *system = static_cast<IMaterialSystemDX12 *>( materials->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
	materials->ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly();
	materials->BeginRenderTargetAllocation();
	for ( int i = 0; i < 2; ++i )
	{
		m_PushField[i].Init( system->CreateRenderTarget( { VarArgs( "_rt_DetailPush%d", i ), 128, 128,
		    RT_SIZE_LITERAL, IMAGE_FORMAT_RGBA16161616F, MATERIAL_RT_DEPTH_NONE,
		    TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_VERTEXTEXTURE, 0, RenderTargetDescDX12::AllowUAV } ) );
	}
	materials->EndRenderTargetAllocation();
	materials->FinishRenderTargetAllocation();
}

void CDetailObjectSystem::ReleaseGpuCards()
{
	materials->RemoveRestoreFunc( RestoreGpuCards );
	CMatRenderContextPtr context( materials );
	auto *native = SceneDX12_Context( context );
	native->SetSceneBuffer( MakeStringToken( "DetailPages" ), {} );
	native->SetSceneBuffer( MakeStringToken( "DetailSources" ), {} );
	native->SetSceneBuffer( MakeStringToken( "DetailVisible" ), {} );
	native->SetSceneBuffer( MakeStringToken( "DetailPushers" ), {} );
	m_pPushers->Release();
	m_GpuPush.Shutdown();
	for ( auto &field : m_PushField )
		field.Shutdown();
	native->SetSceneBuffer( MakeStringToken( "DetailArgs" ), {} );
	native->SetSceneBuffer( MakeStringToken( "DetailClones" ), {} );
	context->DestroyVertexBuffer( m_pGpuCorners );
	context->DestroyIndexBuffer( m_pGpuIndices );
	m_pGpuSources->Release();
	if ( m_nGpuDensity )
	{
		m_pGpuVisible->Release();
		m_pGpuClones->Release();
	}
	m_pGpuArgs->Release();
	m_pGpuPages->Release();
	m_GpuMaterial.Shutdown();
	m_GpuDepth.Shutdown();
	m_MotionMaterial.Shutdown();
	m_nGpuCasters = 0;
	for ( auto &caster : m_GpuCasters )
	{
		caster.set.valid = false;
		caster.set.leaves.Purge();
	}
	m_GpuCull.Shutdown();
	m_GpuScatter.Shutdown();
	m_nGpuDensity = 0;
	m_GpuPages.Purge();
	m_GpuPageSeen.Purge();
	m_GpuSources.Purge();
	m_bGpuSprites = false;
	m_nGpuView = -1;
}

void CDetailObjectSystem::RestoreGpuCards( int )
{
	s_DetailObjectSystem.m_bGpuDirty = true;
	s_DetailObjectSystem.m_nPushFrame = -1;
	s_DetailObjectSystem.m_nGrassFrame = -1;
}

void CDetailObjectSystem::ReportGpuCards() const
{
	if ( !m_nGpuDensity )
	{
		Msg( "GPU grass inactive\n" );
		return;
	}
	const int sources = m_GpuSources.Count();
	const auto &last = m_GpuViews[5];
	const uint32 bytes = ( sources + last.first + last.capacity ) * sizeof( DetailCard_t ) +
	    MAX( 1, sources * ( m_nGpuDensity - 1 ) ) * 8 + 30 * 4 + 65535 * 4;
	Msg( "Grass: sources %d density %d slots %d ground triangles %d buffer bytes %u\n", sources, m_nGpuDensity,
	    sources * m_nGpuDensity, m_nGroundTriangles, bytes );
	Msg( "Grass pushers %d (NextBots %d)\n", m_nPushers, m_nBots );
	for ( int i = 0; i < ARRAYSIZE( m_GpuViews ); ++i )
	{
		const auto &region = m_GpuViews[i];
		Msg( "Grass view %d: pages %u candidates %u K %u capacity %u\n", i, region.pages, region.pages * 64,
		    region.layers, region.capacity );
	}
}

namespace
{
struct DetailCell_t
{
	uint32 first, count;
};

struct DetailTriangle_t
{
	Vector points[3];
	uint32 blend;
};

static_assert( sizeof( DetailTriangle_t ) == 40, "detail_scatter_cs51 ground triangle layout" );

// Only index the extent a clone can reach. Two passes produce contiguous spans with no allocation per cell.
struct DetailGrid_t
{
	int x, y, width, height;
	CUtlVector<DetailCell_t> cells;
	CUtlVector<uint32> indices;

	static int Cell( float value ) { return Floor2Int( value / 128.0f ); }

	void Build( const CUtlVector<WorldTriangle_t> &tris )
	{
		cells.SetCount( width * height );
		memset( cells.Base(), 0, cells.Count() * sizeof( DetailCell_t ) );
		for ( int pass = 0; pass < 2; ++pass )
		{
			for ( int i = 0; i < tris.Count(); ++i )
			{
				const Vector *p = tris[i].m_vecPos;
				const Vector a = p[1] - p[0], b = p[2] - p[0];
				if ( fabsf( a.x * b.y - a.y * b.x ) < 1e-6f )
					continue;
				const int x0 = MAX( 0, Cell( MIN( p[0].x, MIN( p[1].x, p[2].x ) ) ) - x );
				const int x1 = MIN( width - 1, Cell( MAX( p[0].x, MAX( p[1].x, p[2].x ) ) ) - x );
				const int y0 = MAX( 0, Cell( MIN( p[0].y, MIN( p[1].y, p[2].y ) ) ) - y );
				const int y1 = MIN( height - 1, Cell( MAX( p[0].y, MAX( p[1].y, p[2].y ) ) ) - y );
				for ( int row = y0; row <= y1; ++row )
					for ( int col = x0; col <= x1; ++col )
					{
						auto &cell = cells[row * width + col];
						if ( pass )
							indices[cell.first + cell.count] = i;
						++cell.count;
					}
			}
			if ( !pass )
			{
				uint32 total = 0;
				for ( auto &cell : cells )
				{
					cell.first = total;
					total += cell.count;
					cell.count = 0;
				}
				indices.SetCount( total );
			}
		}
	}

	IMaterial *Ground( const CUtlVector<WorldTriangle_t> &tris, const Vector &base, uint32 &word ) const
	{
		const auto &cell = cells[( Cell( base.y ) - y ) * width + Cell( base.x ) - x];
		IMaterial *material = nullptr;
		float nearest = 2.0f;
		word = 0;
		for ( uint32 j = 0; j < cell.count; ++j )
		{
			const auto &tri = tris[indices[cell.first + j]];
			const Vector *p = tri.m_vecPos;
			const Vector a = p[1] - p[0], b = p[2] - p[0], d = base - p[0];
			Vector n = CrossProduct( a, b );
			const float u = ( d.x * b.y - d.y * b.x ) / n.z;
			const float v = ( a.x * d.y - a.y * d.x ) / n.z;
			if ( u < 0 || v < 0 || u + v > 1 )
				continue;
			const float distance = fabsf( d.z - a.z * u - b.z * v );
			if ( distance > nearest )
				continue;
			nearest = distance;
			VectorNormalize( n );
			if ( n.z < 0 )
				n = -n;
			const uint8 *alpha = tri.m_nAlpha;
			const int blend = RoundFloatToInt( ( 1 - u - v ) * alpha[0] + u * alpha[1] + v * alpha[2] );
			word = uint8( RoundFloatToInt( n.x * 127 ) ) | ( uint8( RoundFloatToInt( n.y * 127 ) ) << 8 ) | ( blend << 16 );
			material = tri.m_pMaterial;
		}
		return material;
	}
};
} // namespace

void CDetailObjectSystem::RebuildGpuCards( IMatRenderContextDX12 &native, int density )
{
	const uint32 count = m_GpuSources.Count();
	const uint32 clones = count * ( density - 1 );
	if ( m_nGpuDensity != density )
	{
		if ( m_nGpuDensity )
		{
			m_pGpuVisible->Release();
			m_pGpuClones->Release();
		}
		m_nGpuDensity = density;
		const uint32 pages = ( count * density + 63 ) / 64;
		m_GpuPages.SetCount( pages );
		m_GpuPageSeen.SetCount( pages );
		uint32 total = 0;
		for ( int i = 0; i < ARRAYSIZE( m_GpuViews ); ++i )
		{
			auto &region = m_GpuViews[i];
			region.first = total;
			const uint32 divisor = i == 0 ? 1 : ( i < kFirstAuxView ? 8 : 4 );
			region.capacity = ( ( MIN( pages, 4096u ) + divisor - 1 ) / divisor ) * 64;
			total += region.capacity;
		}
		m_pGpuVisible = m_pGpuUpload->CreateBuffer( { total, sizeof( DetailCard_t ), ComputeBufferKindDX12::Structured } );
		m_pGpuClones = m_pGpuUpload->CreateBuffer( { MAX( clones, 1u ), 8, ComputeBufferKindDX12::Structured } );
	}

	CUtlVector<WorldTriangle_t> world;
	static auto *const geometry = static_cast<IEngineWorldTriangles *>(
	    Sys_GetFactory( "engine" )( ENGINE_WORLD_TRIANGLES_INTERFACE_VERSION, nullptr ) );
	geometry->GetWorldTriangles( world );
	Vector mins, maxs;
	ClearBounds( mins, maxs );
	for ( const auto &card : m_GpuSources )
		AddPointToBounds( card.base, mins, maxs );
	DetailGrid_t grid;
	grid.x = DetailGrid_t::Cell( mins.x - 40 );
	grid.y = DetailGrid_t::Cell( mins.y - 40 );
	grid.width = DetailGrid_t::Cell( maxs.x + 40 ) - grid.x + 1;
	grid.height = DetailGrid_t::Cell( maxs.y + 40 ) - grid.y + 1;
	grid.Build( world );
	CUtlVector<IMaterial *> ground;
	for ( auto &card : m_GpuSources )
	{
		IMaterial *material = grid.Ground( world, card.base, card.ground );
		if ( !material )
			continue;
		int index = ground.Find( material );
		if ( index < 0 && ground.Count() < 255 )
			index = ground.AddToTail( material );
		card.ground |= uint32( index + 1 ) << 24;
	}
	m_pGpuUpload->UpdateBuffer( m_pGpuSources, m_GpuSources.Base(), count );
	m_pGpuUpload->ClearBuffer( m_pGpuClones );
	m_nGroundTriangles = 0;
	if ( !clones || ground.IsEmpty() )
		return;

	// Compact both the triangle array and the spans in place; GPU indices refer only to detail ground.
	CUtlVector<int> remap;
	remap.SetCount( world.Count() );
	CUtlVector<DetailTriangle_t> tris;
	for ( int i = 0; i < world.Count(); ++i )
	{
		const auto &src = world[i];
		const int material = ground.Find( src.m_pMaterial );
		remap[i] = -1;
		if ( material < 0 )
			continue;
		remap[i] = tris.AddToTail();
		auto &tri = tris[remap[i]];
		memcpy( tri.points, src.m_vecPos, sizeof( tri.points ) );
		tri.blend = src.m_nAlpha[0] | ( src.m_nAlpha[1] << 8 ) | ( src.m_nAlpha[2] << 16 ) | ( uint32( material + 1 ) << 24 );
	}
	m_nGroundTriangles = tris.Count();
	uint32 used = 0;
	for ( auto &cell : grid.cells )
	{
		const uint32 first = used;
		for ( uint32 i = 0; i < cell.count; ++i )
		{
			const int index = remap[grid.indices[cell.first + i]];
			if ( index >= 0 )
				grid.indices[used++] = index;
		}
		cell = { first, used - first };
	}
	const auto upload = [&]( CUtlStringToken name, const void *data, uint32 elements, uint32 stride )
	{
		auto *buffer = m_pGpuUpload->CreateBuffer( { elements, stride, ComputeBufferKindDX12::Structured } );
		m_pGpuUpload->UpdateBuffer( buffer, data, elements );
		native.SetSceneBuffer( name, buffer->View() );
		buffer->Release();
	};
	upload( MakeStringToken( "DetailTris" ), tris.Base(), tris.Count(), sizeof( DetailTriangle_t ) );
	upload( MakeStringToken( "DetailCells" ), grid.cells.Base(), grid.cells.Count(), sizeof( DetailCell_t ) );
	upload( MakeStringToken( "DetailCellTris" ), grid.indices.Base(), used, sizeof( uint32 ) );
	m_GpuScatter->FindVar( "$grid", nullptr )->SetVecValue( float( grid.x ), float( grid.y ), float( grid.width ), float( grid.height ) );
	m_GpuScatter->FindVar( "$settings", nullptr )->SetVecValue( float( clones ), float( density - 1 ), 0, 0 );
	native.SetSceneBuffer( MakeStringToken( "DetailSources" ), m_pGpuSources->View() );
	native.SetSceneBuffer( MakeStringToken( "DetailClones" ), m_pGpuClones->View() );
	native.Dispatch( m_GpuScatter, ( clones + 63 ) / 64, 1, 1 );
	native.SetSceneBuffer( MakeStringToken( "DetailTris" ), {} );
	native.SetSceneBuffer( MakeStringToken( "DetailCells" ), {} );
	native.SetSceneBuffer( MakeStringToken( "DetailCellTris" ), {} );
}

namespace
{
// Keep the nearest 32 without allocating or sorting all partition candidates.
class CDetailPushers final : public IPartitionEnumerator
{
public:
	struct Actor_t
	{
		Vector origin;
		float radius;
		Vector velocity;
		float distance;
	};

	static_assert( sizeof( Actor_t ) == 32, "detail_push_cs51 actor layout" );
	Actor_t m_Actors[32];
	int m_Count = 0, m_Bots = 0;
	const Vector &m_Eye;
	C_BasePlayer *m_Local = C_BasePlayer::GetLocalPlayer();

	explicit CDetailPushers( const Vector &eye ) : m_Eye( eye )
	{
		if ( m_Local )
			AddCharacter( m_Local );
	}

	IterationRetval_t EnumElement( IHandleEntity *handle ) override
	{
		auto *entity = ClientEntityList().GetBaseEntityFromHandle( handle->GetRefEHandle() );
		if ( !entity || entity == m_Local )
			return ITERATION_CONTINUE;

		if ( entity->IsPlayer() || entity->IsNPC() || entity->IsNextBot() )
			AddCharacter( entity );
		// MOVETYPE_VPHYSICS also describes invisible collision volumes, not just physical props.
		else if ( entity->GetMoveType() == MOVETYPE_VPHYSICS && dynamic_cast<C_BreakableProp *>( entity ) &&
		    entity->GetModel() && !entity->IsEffectActive( EF_NODRAW ) )
		{
			// Center the contact on the prop, not its pivot. The long axis must not widen the contact.
			const auto *bounds = entity->CollisionProp();
			const Vector size = bounds->OBBSize();
			Add( entity, bounds->WorldSpaceCenter(), 0.5f * MIN( size.x, size.y ) );
		}
		return ITERATION_CONTINUE;
	}

	void AddCharacter( C_BaseEntity *entity )
	{
		if ( !entity->IsAlive() )
			return;
		if ( entity->IsNextBot() )
			++m_Bots;
		Add( entity, entity->GetAbsOrigin(), 1.5f * entity->CollisionProp()->BoundingRadius2D() );
	}

	void Add( C_BaseEntity *entity, const Vector &origin, float radius )
	{
		const float distance = ( origin - m_Eye ).LengthSqr();
		int slot = m_Count;
		if ( m_Count == ARRAYSIZE( m_Actors ) )
		{
			slot = 0;
			for ( int i = 1; i < m_Count; ++i )
				if ( m_Actors[i].distance > m_Actors[slot].distance )
					slot = i;
			if ( distance >= m_Actors[slot].distance )
				return;
		}
		else
			++m_Count;
		m_Actors[slot] = { origin, radius, entity->GetAbsVelocity(), distance };
	}
};
} // namespace

void CDetailObjectSystem::UpdatePushField( IMatRenderContextDX12 &native )
{
	if ( !r_detail_push.GetBool() )
	{
		m_GpuWindow.w = 0;
		m_nPushFrame = -1;
		m_nPushers = m_nBots = 0;
		return;
	}
	if ( m_nPushFrame == gpGlobals->framecount )
		return;
	CMatRenderContextPtr context( materials );
	PIXEVENT( context, "Detail push" );
	const Vector &eye = view->GetPlayerViewSetup()->origin;
	CDetailPushers actors( eye );
	partition->EnumerateElementsInSphere( PARTITION_CLIENT_SOLID_EDICTS, eye, 362, false, &actors );
	m_nPushers = actors.m_Count;
	m_nBots = actors.m_Bots;
	// A structured SRV needs at least one element even when the active actor count is zero.
	if ( !m_nPushers )
		actors.m_Actors[0] = {};
	const uint32 rows = MAX( m_nPushers, 1 );
	m_pGpuUpload->UpdateUploadBuffer( m_pPushers, actors.m_Actors, rows );
	native.SetSceneBuffer( MakeStringToken( "DetailPushers" ), m_pPushers->View( 0, rows ) );
	const float x = floorf( eye.x / 4 ) * 4 - 256;
	const float y = floorf( eye.y / 4 ) * 4 - 256;
	const bool valid = m_nPushFrame >= 0 && m_nPushFrame + 1 == gpGlobals->framecount;
	m_pPushWindow->SetVecValue( x, y, MIN( gpGlobals->frametime, 1.0f / 30 ), float( m_nPushers ) );
	if ( !valid )
	{
		// Clear the history image. The integration overwrites every texel of the other one from rest.
		m_pPushHistory->SetVecValue( 0, 0, 0, 1 );
		m_pPushPrevious->SetTextureValue( m_PushField[m_nPushIndex ^ 1] );
		m_pPushOutput->SetTextureValue( m_PushField[m_nPushIndex] );
		native.Dispatch( m_GpuPush, 16, 16, 1 );
	}
	m_pPushHistory->SetVecValue( ( x - m_GpuWindow.x ) / 4, ( y - m_GpuWindow.y ) / 4, valid ? 1 : 0, 0 );
	m_pPushPrevious->SetTextureValue( m_PushField[m_nPushIndex] );
	m_nPushIndex ^= 1;
	m_pPushOutput->SetTextureValue( m_PushField[m_nPushIndex] );
	native.Dispatch( m_GpuPush, 16, 16, 1 );
	m_GpuWindow.Init( x, y, 1.0f / 512, 1 );
	m_nPushFrame = gpGlobals->framecount;
}

void CDetailObjectSystem::UpdateGpuFrame()
{
	if ( !m_bGpuSprites )
		return;
	CMatRenderContextPtr context( materials );
	auto *native = SceneDX12_Context( context );
	int density = 1;
	while ( density * 2 <= r_detail_density.GetInt() && m_GpuSources.Count() * density * 2 <= 65535 * 64 )
		density *= 2;
	if ( m_bGpuDirty || density != m_nGpuDensity )
	{
		RebuildGpuCards( *native, density );
		m_bGpuDirty = false;
		++m_nGrassGeneration;
	}
	// One draw record per view. Each cull increments only its own instance count.
	static const uint32 args[6][5] = { { 6 }, { 6 }, { 6 }, { 6 }, { 6 }, { 6 } };
	m_pGpuUpload->UpdateBuffer( m_pGpuArgs, args, 30 );
	for ( auto &region : m_GpuViews )
		region.pages = region.layers = 0;
	native->SetSceneBuffer( MakeStringToken( "DetailClones" ), m_pGpuClones->View() );
	native->SetSceneBuffer( MakeStringToken( "DetailSources" ), m_pGpuSources->View() );
	native->SetSceneBuffer( MakeStringToken( "DetailArgs" ), m_pGpuArgs->View() );
	if ( m_nGrassFrame != gpGlobals->framecount )
	{
		const bool history = m_nGrassFrame >= 0 && m_nGrassFrame + 1 == gpGlobals->framecount;
		m_PreviousWindow = m_GpuWindow;
		m_nPreviousIndex = m_nPushIndex;
		UpdatePushField( *native );
		if ( !history )
		{
			m_PreviousWindow = m_GpuWindow;
			m_nPreviousIndex = m_nPushIndex;
		}
		m_nGrassFrame = gpGlobals->framecount;
		m_GpuMotion.Init( gpGlobals->curtime, r_detail_sway.GetFloat() * 0.12f,
		    float( m_nGrassFrame & 65535 ), history ? 1.0f : 0.0f );
	}
	m_pCardMotion->SetVecValue( m_GpuMotion.Base(), 4 );
	m_pCardPush->SetVecValue( m_GpuWindow.Base(), 4 );
	m_pCardField->SetTextureValue( m_PushField[m_nPushIndex] );
	m_nGpuCasters = 0;
	const bool animate = m_GpuMotion.y > 0 || m_GpuWindow.w > 0;
	if ( animate || m_bGrassAnimated )
		++m_nGrassGeneration;
	m_bGrassAnimated = animate;
	m_nNextGpuView = kFirstAuxView;
	m_nGpuView = -1;
}

int CDetailObjectSystem::PrepareGpuView( bool main, const WorldListLeafData_t *leaves, int count, int build,
    const DistanceFadeInfo_t &fade, const Vector &eye, const VPlane *planes )
{
	const int previous = m_nGpuView;
	m_nGpuView = -1;
	if ( !m_bGpuSprites || !count || !r_DrawDetailProps.GetBool() || ( !main && m_nNextGpuView >= ARRAYSIZE( m_GpuViews ) ) )
		return previous;
	VPROF_BUDGET( "PrepareGpuView", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );
	const int slot = main ? 0 : m_nNextGpuView;
	if ( CullGpuPages( slot, leaves, count, build, fade, eye, planes ) )
	{
		if ( !main )
			++m_nNextGpuView;
		m_nGpuView = slot;
	}
	return previous;
}

static constexpr float kGpuCasterReach = 320.0f;

uint32 CDetailObjectSystem::AddGpuCasterVolume( const ShadowCasterVolume_t &volume, const Vector &eye )
{
	if ( !m_nGpuDensity || !r_DrawDetailProps.GetBool() || !GetClientMode()->ShouldDrawDetailObjects() )
		return 0;
	// The corresponding indirect draw records end at kFirstAuxView. An extra receiver must
	// never index past the caster list or overwrite a reflection/refraction draw record.
	static_assert( 1 + ARRAYSIZE( m_GpuCasters ) == kFirstAuxView );
	if ( m_nGpuCasters >= ARRAYSIZE( m_GpuCasters ) )
	{
		AssertMsg( false, "Too many grass shadow volumes in one frame" );
		return 0;
	}
	const Vector reach( kGpuCasterReach, kGpuCasterReach, kGpuCasterReach );
	Vector mins, maxs;
	VectorMax( volume.m_vecMins, eye - reach, mins );
	VectorMin( volume.m_vecMaxs, eye + reach, maxs );
	if ( mins.x > maxs.x || mins.y > maxs.y || mins.z > maxs.z )
		return 0;
	auto &caster = m_GpuCasters[m_nGpuCasters];
	auto &set = caster.set;
	if ( !set.valid || set.mins != mins || set.maxs != maxs )
	{
		set.leaves.RemoveAll();
		set.mins = mins;
		set.maxs = maxs;
		engine->GetBSPTreeQuery()->EnumerateLeavesInBox( mins, maxs, &set, 0 );
		set.valid = true;
	}
	DistanceFadeInfo_t fade;
	if ( !set.leaves.Count() || ComputeDetailFadeInfo( &fade ) <= 0 )
		return 0;
	ClearBounds( caster.mins, caster.maxs );
	if ( !CullGpuPages( 1 + m_nGpuCasters, nullptr, set.leaves.Count(), 0, fade, eye, volume.m_Planes ) )
		return 0;
	caster.volumeMins = volume.m_vecMins;
	caster.volumeMaxs = volume.m_vecMaxs;
	++m_nGpuCasters;
	return m_nGrassGeneration;
}

bool CDetailObjectSystem::CullGpuPages( int slot, const WorldListLeafData_t *leaves, int count, int build,
    const DistanceFadeInfo_t &fade, const Vector &eye, const VPlane *planes )
{
	GpuCaster_t *caster = leaves ? nullptr : &m_GpuCasters[slot - 1];
	auto &region = m_GpuViews[slot];
	// World-list order need not match BSP order. Even non-adjacent leaves can share a boundary page.
	memset( m_GpuPageSeen.Base(), 0, m_GpuPageSeen.Count() );
	uint32 pages = 0;
	const uint32 limit = region.capacity * m_nGpuDensity / 64;
	for ( int i = 0; i < count && pages < limit; ++i )
	{
		const int leaf = caster ? caster->set.leaves[i] : leaves[i].leafIndex;
		if ( !caster && !ClientLeafSystem()->ShouldDrawDetailObjectsInLeaf( leaf, build ) )
			continue;
		auto *data = static_cast<CFastDetailLeafSpriteList *>(
		    ClientLeafSystem()->GetSubSystemDataInLeaf( leaf, CLSUBSYSTEM_DETAILOBJECTS ) );
		if ( !data )
			continue;
		if ( caster )
		{
			if ( !IsBoxIntersectingBox( data->m_GpuMins, data->m_GpuMaxs, caster->set.mins, caster->set.maxs ) )
				continue;
			VectorMin( caster->mins, data->m_GpuMins, caster->mins );
			VectorMax( caster->maxs, data->m_GpuMaxs, caster->maxs );
		}
		const int end = ( ( data->m_nGpuFirst + data->m_nGpuCount ) * m_nGpuDensity + 63 ) / 64;
		for ( int p = data->m_nGpuFirst * m_nGpuDensity / 64; p < end && pages < limit; ++p )
		{
			if ( m_GpuPageSeen[p] )
				continue;
			m_GpuPageSeen[p] = 1;
			m_GpuPages[pages++] = p;
		}
	}
	if ( !pages )
		return false;
	CMatRenderContextPtr context( materials );
	auto *native = SceneDX12_Context( context );
	PIXEVENT( context, "Detail cull" );
	m_pGpuUpload->UpdateUploadBuffer( m_pGpuPages, m_GpuPages.Base(), pages );
	native->SetSceneBuffer( MakeStringToken( "DetailPages" ), m_pGpuPages->View( 0, pages ) );
	native->SetSceneBuffer( MakeStringToken( "DetailVisible" ), m_pGpuVisible->View( region.first, region.capacity ) );
	for ( int i = 0; i < FRUSTUM_NUMPLANES; ++i )
	{
		const Vector &n = planes[i].m_Normal;
		m_pCullPlanes[i]->SetVecValue( n.x, n.y, n.z, planes[i].m_Dist );
	}
	m_pCullEye->SetVecValue( eye.x, eye.y, eye.z, caster ? kGpuCasterReach : 0 );
	// A page owns 64 / density whole sources, each contributing at most K layers.
	region.pages = pages;
	region.layers = MIN( uint32( m_nGpuDensity ), limit / pages );
	const float inverseEnd = 1.0f / sqrtf( fade.m_flMaxDistSqr );
	m_pCullFade->SetVecValue( fade.m_flMinDistSqr, fade.m_flFalloffFactor, inverseEnd, 0 );
	m_pCullCounts->SetVecValue( float( m_GpuSources.Count() ), float( slot * kDrawBytes ),
	    float( m_nGpuDensity ), float( region.layers ) );
	native->Dispatch( m_GpuCull, pages, 1, 1 );
	const bool temporal = slot == 0 && native->GetSceneTargets().sampleCount == 1 && MotionVectorsDX12_Enabled();
	region.eye = eye;
	region.fade[0] = inverseEnd;
	region.fade[1] = 1.0f;
	region.fade[2] = temporal ? float( gpGlobals->framecount & 63 ) : 0;
	region.fade[3] = 0;
	region.dither = temporal ? 0.35f : 0;
	return true;
}

void CDetailObjectSystem::DrawGpuSprites()
{
	if ( m_nGpuView < 0 || !r_DrawDetailProps.GetBool() )
		return;
	VPROF_BUDGET( "DrawGpuSprites", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );
	const auto &region = m_GpuViews[m_nGpuView];
	m_pCardEye->SetVecValue( region.eye.Base(), 3 );
	m_pCardFade->SetVecValue( region.fade, 4 );
	m_pCardDither->SetFloatValue( region.dither );
	DrawGpuRegion( m_nGpuView, m_GpuMaterial );
}

bool CDetailObjectSystem::DrawGpuSpriteMotion( const VMatrix &previousClip )
{
	if ( m_nGpuView != 0 )
		return false;
	// Direct draws to the motion target bypass the scene jitter epilogue. Match its pixel-to-clip conversion
	// for the current raster position only; both velocity endpoints stay unjittered.
	CMatRenderContextPtr context( materials );
	int x, y, width, height;
	context->GetViewport( x, y, width, height );
	float jitterX, jitterY;
	UpscalerDX12_RasterJitter( jitterX, jitterY );
	m_pMotionJitter->SetVecValue( 2 * jitterX / width, -2 * jitterY / height, 0, 0 );
	m_pMotionEye->SetVecValue( m_GpuViews[0].eye.Base(), 3 );
	m_pMotionWind->SetVecValue( m_GpuMotion.Base(), 4 );
	m_pMotionPush->SetVecValue( m_GpuWindow.Base(), 4 );
	m_pMotionField->SetTextureValue( m_PushField[m_nPushIndex] );
	m_pPreviousPush->SetVecValue( m_PreviousWindow.Base(), 4 );
	m_pPreviousField->SetTextureValue( m_PushField[m_nPreviousIndex] );
	m_pPreviousClip->SetMatrixValue( previousClip );
	DrawGpuRegion( 0, m_MotionMaterial );
	return m_bGrassAnimated;
}

void CDetailObjectSystem::DrawGpuRegion( int slot, IMaterial *material )
{
	CMatRenderContextPtr context( materials );
	auto *native = SceneDX12_Context( context );
	PIXEVENT( context, material == m_GpuDepth ? "Detail sun" : material == m_MotionMaterial ? "Detail motion" :
	        native->GetPassState().pass == RenderPassDX12::DepthOnly                        ? "Detail prepass" :
	                                                                                          "Detail cards" );
	const auto &region = m_GpuViews[slot];
	context->Bind( material );
	context->BindVertexBuffer( 0, m_pGpuCorners, 0, 0, 4, VERTEX_POSITION, 1 );
	context->BindIndexBuffer( m_pGpuIndices, 0 );
	native->DrawIndexedIndirect( m_pGpuArgs, slot * kDrawBytes,
	    m_pGpuVisible->View( region.first, region.capacity ) );
}

void CDetailObjectSystem::LevelShutdownPreEntity()
{
	if ( m_bGpuSprites )
		ReleaseGpuCards();
	m_DetailObjects.Purge();
	m_DetailObjectDict.Purge();
	m_DetailSpriteDict.Purge();
	m_DetailSpriteDictFlipped.Purge();
	m_DetailLighting.Purge();
	m_DetailSpriteMaterial.Shutdown();
	m_DetailShadowLitMaterial.Shutdown();
	m_DetailShadowDepthMaterial.Shutdown();
	m_nFastSpriteBlocks = 0;
	m_bShadowCasterBounds = false;
	m_ShadowBoundsTree.Purge();
	for ( ShadowLeafEnumerator_t &set : m_ShadowLeafSets )
	{
		set.valid = false;
		set.leaves.Purge();
	}
	memset( &m_ShadowOrientation, 0, sizeof( m_ShadowOrientation ) );
	m_nShadowOrientationCount = m_nNextShadowOrientation = 0;
	m_nLastShadowOrientationGeneration = 0;
	memset( &m_ShadowReport, 0, sizeof( m_ShadowReport ) );

}

void CDetailObjectSystem::LevelShutdownPostEntity()
{
	m_DetailWireframeMaterial.Shutdown();
}


//-----------------------------------------------------------------------------
// Computes distance fade
//-----------------------------------------------------------------------------
inline uint8 CDetailObjectSystem::ComputeDistanceFade( float *pDistSqr, const DistanceFadeInfo_t &info, const Vector &vecViewOrigin, const Vector &vecRenderOrigin ) const
{
	float flDistSq = vecViewOrigin.DistToSqr( vecRenderOrigin );
	*pDistSqr = flDistSq;
	if ( flDistSq >= info.m_flMaxDistSqr )
		return 0;

	uint8 nAlpha = 255;
	if ( flDistSq > info.m_flMinDistSqr ) 
	{
		nAlpha = 255.0f * info.m_flFalloffFactor * ( info.m_flMaxDistSqr - flDistSq );
	}
	return nAlpha;
}


//-----------------------------------------------------------------------------
// Before each view, blat out the stored detail sprite state
//-----------------------------------------------------------------------------
void CDetailObjectSystem::BeginTranslucentDetailRendering( )
{
	m_nSortedLeaf = -1;
	m_bFirstLeaf = true;
	m_nSpriteCount = m_nFirstSprite = 0;
}


//-----------------------------------------------------------------------------
// Gets a particular detail object
//-----------------------------------------------------------------------------
IClientRenderable* CDetailObjectSystem::GetDetailModel( int idx )
{
	// FIXME: This is necessary because we have intermixed models + sprites
	// in a single list (m_DetailObjects)
	if (m_DetailObjects[idx].GetType() != DETAIL_PROP_TYPE_MODEL)
		return NULL;
	
	return &m_DetailObjects[idx];
}


// How many detail models (as opposed to sprites) are there in the level?
int CDetailObjectSystem::GetDetailModelCount() const
{
	return m_DetailObjects.Count();
}


//-----------------------------------------------------------------------------
// Unserialization
//-----------------------------------------------------------------------------
void CDetailObjectSystem::UnserializeModelDict( CUtlBuffer& buf )
{
	int count = buf.GetInt();
	m_DetailObjectDict.EnsureCapacity( count );
	while ( --count >= 0 )
	{
		DetailObjectDictLump_t lump;
		buf.Get( &lump, sizeof(DetailObjectDictLump_t) );
		
		DetailModelDict_t dict;
		dict.m_pModel = (model_t *)engine->LoadModel( lump.m_Name, true );

		// Don't allow vertex-lit models
		if (modelinfo->IsModelVertexLit(dict.m_pModel))
		{
			Warning("Detail prop model %s is using vertex-lit materials!\nIt must use unlit materials!\n", lump.m_Name );
			dict.m_pModel = (model_t *)engine->LoadModel( "models/error.mdl" );
		}

		m_DetailObjectDict.AddToTail( dict );
	}
}

void CDetailObjectSystem::UnserializeDetailSprites( CUtlBuffer& buf )
{
	int count = buf.GetInt();
	m_DetailSpriteDict.EnsureCapacity( count );
	m_DetailSpriteDictFlipped.EnsureCapacity( count );
	while ( --count >= 0 )
	{
		int i = m_DetailSpriteDict.AddToTail();
		buf.Get( &m_DetailSpriteDict[i], sizeof(DetailSpriteDictLump_t) );
		int flipi = m_DetailSpriteDictFlipped.AddToTail();
		m_DetailSpriteDictFlipped[flipi] = m_DetailSpriteDict[i];
		V_swap( m_DetailSpriteDictFlipped[flipi].m_TexUL.x, m_DetailSpriteDictFlipped[flipi].m_TexLR.x );
	}
}


void CDetailObjectSystem::UnserializeModelLighting( CUtlBuffer& buf )
{
	int count = buf.GetInt();
	m_DetailLighting.EnsureCapacity( count );
	while ( --count >= 0 )
	{
		int i = m_DetailLighting.AddToTail();
		buf.Get( &m_DetailLighting[i], sizeof(DetailPropLightstylesLump_t) );
	}
}


ConVar cl_detail_multiplier( "cl_detail_multiplier", "1", FCVAR_CHEAT, "extra details to create" );

#define SPRITE_MULTIPLIER  ( cl_detail_multiplier.GetInt() )

ConVar cl_fastdetailsprites( "cl_fastdetailsprites", "1", FCVAR_CHEAT, "whether to use new detail sprite system");

static bool DetailObjectIsFastSprite( DetailObjectLump_t const & lump )
{
	return (
		( cl_fastdetailsprites.GetInt() ) &&
		( lump.m_Type == DETAIL_PROP_TYPE_SPRITE ) &&
		//FIXME - lightstyles were kicking detail props out of fastpath
		//need to determine why they're having this set and fastpath lightstyles or remove from detail props
		//( lump.m_LightStyleCount == 0 ) &&  
		( lump.m_Orientation == 2 ) &&
		( lump.m_ShapeAngle == 0 ) &&
		( lump.m_ShapeSize == 0 ) &&
		( lump.m_SwayAmount == 0 ) );
}

int CDetailObjectSystem::ScanForCounts( CUtlBuffer &buf,
    int *pNumOldStyleObjects,
    int *pNumFastSpritesToAllocate,
    int *nMaxNumOldSpritesInLeaf,
    int *nMaxNumFastSpritesInLeaf ) const
{
	int oldpos = buf.TellGet();								// we need to seek back
	int count = buf.GetInt();

	int nOld = 0;
	int nFast = 0;
	int sources = 0;
	int detailObjectLeaf = -1;

	int nNumOldInLeaf = 0;
	int nNumFastInLeaf = 0;
	int nMaxOld = 0;
	int nMaxFast = 0;
	while ( --count >= 0 )
	{
		DetailObjectLump_t lump;
		buf.Get( &lump, sizeof(DetailObjectLump_t) );
		
		// We rely on the fact that details objects are sorted by leaf in the
		// bsp file for this
		if ( detailObjectLeaf != lump.m_Leaf )
		{
			// need to pad nfast to next sse boundary
			nFast += ( 0 - nFast ) & 3;
			nMaxFast = MAX( nMaxFast, nNumFastInLeaf );
			nMaxOld = MAX( nMaxOld, nNumOldInLeaf );
			nNumOldInLeaf = 0;
			nNumFastInLeaf = 0;
			detailObjectLeaf = lump.m_Leaf;

		}

		if ( DetailObjectIsFastSprite( lump ) )
		{
			++sources;
			nFast += SPRITE_MULTIPLIER;
			nNumFastInLeaf += SPRITE_MULTIPLIER;
		}
		else
		{
			nOld += SPRITE_MULTIPLIER;
			nNumOldInLeaf += SPRITE_MULTIPLIER;
		}
	}

	// need to pad nfast to next sse boundary
	nFast += ( 0 - nFast ) & 3;
	nMaxFast = MAX( nMaxFast, nNumFastInLeaf );
	nMaxOld = MAX( nMaxOld, nNumOldInLeaf );

	buf.SeekGet( CUtlBuffer::SEEK_HEAD, oldpos );
	*pNumFastSpritesToAllocate = nFast;
	*pNumOldStyleObjects = nOld;
	nMaxFast = ( 3 + nMaxFast ) & ~3;
	*nMaxNumOldSpritesInLeaf = nMaxOld;
	*nMaxNumFastSpritesInLeaf = nMaxFast;
	return sources;
}

static void DetailBakedColor( const ColorRGBExp32 &rgb, uint8 *out )
{
	float color[4] = { TexLightToLinear( rgb.r, rgb.exponent ), TexLightToLinear( rgb.g, rgb.exponent ),
	    TexLightToLinear( rgb.b, rgb.exponent ), 255 };
	engine->LinearToGamma( color, color );
	for ( int i = 0; i < 3; ++i )
		out[i] = uint8( 255.0 * color[i] );
}

//-----------------------------------------------------------------------------
// Unserialize all models
//-----------------------------------------------------------------------------
void CDetailObjectSystem::UnserializeModels( CUtlBuffer& buf )
{
	int firstDetailObject = 0;
	int detailObjectCount = 0;
	int detailObjectLeaf = -1;

	int nNumOldStyleObjects;
	int nNumFastSpritesToAllocate;
	int nMaxOldInLeaf;
	int nMaxFastInLeaf;
	const int sources = ScanForCounts( buf, &nNumOldStyleObjects, &nNumFastSpritesToAllocate, &nMaxOldInLeaf, &nMaxFastInLeaf );
	m_bGpuSprites = sources > 0 && UsesShadowLitSprites();
	if ( m_bGpuSprites && sources > 262144 )
	{
		Warning( "Too many detail sprites for GPU placement (%d), keeping CPU rendering\n", sources );
		m_bGpuSprites = false;
	}
	if ( m_bGpuSprites )
	{
		m_GpuSources.EnsureCapacity( sources );
		nNumFastSpritesToAllocate = nMaxFastInLeaf = 0;
	}
	m_nFastSpriteBlocks = nNumFastSpritesToAllocate >> 2;

	FreeSortBuffers();

	if ( nMaxOldInLeaf )
	{
		m_pSortInfo = reinterpret_cast<SortInfo_t *> (
			MemAlloc_AllocAligned( (3 + nMaxOldInLeaf ) * sizeof( SortInfo_t ), sizeof( fltx4 ) ) );
		Assert( m_pSortInfo );
	}
	if ( nMaxFastInLeaf )
	{
		m_pFastSortInfo = reinterpret_cast<SortInfo_t *> (
			MemAlloc_AllocAligned( (3 + nMaxFastInLeaf ) * sizeof( SortInfo_t ), sizeof( fltx4 ) ) );
		Assert( m_pFastSortInfo );

		m_pBuildoutBuffer = reinterpret_cast<FastSpriteQuadBuildoutBufferX4_t *> (
			MemAlloc_AllocAligned( 
				( 1 + nMaxFastInLeaf / 4 ) * sizeof( FastSpriteQuadBuildoutBufferX4_t ),
				sizeof( fltx4 ) ) );
		Assert( m_pBuildoutBuffer );
	}

	if ( nNumFastSpritesToAllocate )
	{
		Assert( ( nNumFastSpritesToAllocate & 3 ) == 0 );
		Assert( ! m_pFastSpriteData );						// wtf? didn't free?
		m_pFastSpriteData = reinterpret_cast<FastSpriteX4_t *> (
			MemAlloc_AllocAligned( 
				( nNumFastSpritesToAllocate >> 2 ) * sizeof( FastSpriteX4_t ),
				sizeof( fltx4 ) ) );
		Assert( m_pFastSpriteData );
	}

	if ( nNumOldStyleObjects >= 1 << 24 )
	{
		Assert( 0 );
		Warning( "*** CDetailObjectSystem::UnserializeModels: Error! Too many detail objects!\n" );
	}

	m_DetailObjects.EnsureCapacity( nNumOldStyleObjects );

	int count = buf.GetInt();
	
	int nCurFastObject = 0;
	int nNumFastObjectsInCurLeaf = 0;
	FastSpriteX4_t *pCurFastSpriteOut = m_pFastSpriteData;
	CFastDetailLeafSpriteList *gpuLeaf = nullptr;

	bool bFlipped = true;
	while ( --count >= 0 )
	{
		bFlipped = !bFlipped;
		DetailObjectLump_t lump;
		buf.Get( &lump, sizeof(DetailObjectLump_t) );
		
		// We rely on the fact that details objects are sorted by leaf in the
		// bsp file for this
		if ( detailObjectLeaf != lump.m_Leaf )
		{
			if (detailObjectLeaf != -1)
			{
				if ( nNumFastObjectsInCurLeaf )
				{
					CFastDetailLeafSpriteList *pNew = new CFastDetailLeafSpriteList;
					pNew->m_nNumSprites = nNumFastObjectsInCurLeaf;
					pNew->m_nNumSIMDSprites = ( 3 + nNumFastObjectsInCurLeaf ) >> 2;
					pNew->m_pSprites = pCurFastSpriteOut;
					pCurFastSpriteOut += pNew->m_nNumSIMDSprites;
					ClientLeafSystem()->SetSubSystemDataInLeaf( 
						detailObjectLeaf, CLSUBSYSTEM_DETAILOBJECTS, pNew );
					engine->SetLeafFlag( detailObjectLeaf, LEAF_FLAGS_CONTAINS_DETAILOBJECTS );	// for fast searches
					// round to see boundary
					nCurFastObject += ( 0 - nCurFastObject ) & 3;
					nNumFastObjectsInCurLeaf = 0;
				}
				ClientLeafSystem()->SetDetailObjectsInLeaf( detailObjectLeaf, 
					firstDetailObject, detailObjectCount );
			}

			detailObjectLeaf = lump.m_Leaf;
			gpuLeaf = nullptr;
			firstDetailObject = m_DetailObjects.Count();
			detailObjectCount = 0;
		}

		if ( DetailObjectIsFastSprite( lump ) )
		{
			if ( m_bGpuSprites )
			{
				if ( !gpuLeaf )
				{
					gpuLeaf = new CFastDetailLeafSpriteList;
					gpuLeaf->m_nNumSprites = gpuLeaf->m_nNumSIMDSprites = 0;
					gpuLeaf->m_pSprites = nullptr;
					gpuLeaf->m_nGpuFirst = m_GpuSources.Count();
					ClearBounds( gpuLeaf->m_GpuMins, gpuLeaf->m_GpuMaxs );
					ClientLeafSystem()->SetSubSystemDataInLeaf( detailObjectLeaf, CLSUBSYSTEM_DETAILOBJECTS, gpuLeaf );
					engine->SetLeafFlag( detailObjectLeaf, LEAF_FLAGS_CONTAINS_DETAILOBJECTS );
				}
				const int id = m_GpuSources.AddToTail();
				DetailCard_t &card = m_GpuSources[id];
				const auto &def = m_DetailSpriteDict[lump.m_DetailModel];
				card.base = GetSpriteMiddleBottomPosition( lump );
				card.halfWidth = uint16( RoundFloatToInt( 32 * lump.m_flScale * ( def.m_LR.x - def.m_UL.x ) ) );
				card.height = uint16( RoundFloatToInt( 64 * lump.m_flScale * ( def.m_UL.y - def.m_LR.y ) ) );
				// Resolve UVs only after LevelInitPreEntity has corrected the dictionary for a cropped atlas.
				card.rect[0] = lump.m_DetailModel;
				card.rect[1] = bFlipped;
				DetailBakedColor( lump.m_Lighting, card.light );
				card.light[3] = uint8( ( uint32( id ) * 2654435761u ) >> 24 );
				card.ground = 0;
				const float radius = 40.0f + ( card.halfWidth + card.height ) / 64.0f;
				const Vector extent( radius, radius, radius );
				AddPointToBounds( card.base - extent, gpuLeaf->m_GpuMins, gpuLeaf->m_GpuMaxs );
				AddPointToBounds( card.base + extent, gpuLeaf->m_GpuMins, gpuLeaf->m_GpuMaxs );
				++gpuLeaf->m_nGpuCount;
				++m_ShadowReport.m_nFastSprites;
				continue;
			}
			for( int i =0 ; i < SPRITE_MULTIPLIER ; i++)
			{
				FastSpriteX4_t *pSpritex4 = m_pFastSpriteData +  (nCurFastObject >> 2 );
				int nSubField = ( nCurFastObject & 3 );
				Vector pos(0,0,0);
				if ( i ) 
				{
					pos += RandomVector( -50, 50 );
					pos.z = 0;
				}
				UnserializeFastSprite( pSpritex4, nSubField, lump, bFlipped, pos );
				if ( nSubField == 0 )
					pSpritex4->ReplicateFirstEntryToOthers(); // keep bad numbers out to prevent denormals, etc
				nCurFastObject++;
				nNumFastObjectsInCurLeaf++;
			}
		}
		else
		{
			switch( lump.m_Type )
			{
				case DETAIL_PROP_TYPE_MODEL:
				{
					int newObj = m_DetailObjects.AddToTail();
					m_DetailObjects[newObj].Init(
						newObj, lump.m_Origin, lump.m_Angles, 
						m_DetailObjectDict[lump.m_DetailModel].m_pModel, lump.m_Lighting,
						lump.m_LightStyles, lump.m_LightStyleCount, lump.m_Orientation );
					++detailObjectCount;
					++m_ShadowReport.m_nModels;
				}
				break;

				case DETAIL_PROP_TYPE_SPRITE:
				case DETAIL_PROP_TYPE_SHAPE_CROSS:
				case DETAIL_PROP_TYPE_SHAPE_TRI:
				{
					for( int i=0;i<SPRITE_MULTIPLIER;i++)
					{
						Vector pos = lump.m_Origin;
						if ( i != 0)
						{
							pos += RandomVector( -50, 50 );
							pos. z = lump.m_Origin.z;
						}
						int newObj = m_DetailObjects.AddToTail();
						m_DetailObjects[newObj].InitSprite( 
							newObj, bFlipped, pos, lump.m_Angles, 
							lump.m_DetailModel, lump.m_Lighting,
							lump.m_LightStyles, lump.m_LightStyleCount, lump.m_Orientation, lump.m_flScale,
							lump.m_Type, lump.m_ShapeAngle, lump.m_ShapeSize, lump.m_SwayAmount );
						++detailObjectCount;
						++m_ShadowReport.m_nOrdinarySprites;
					}
				}
				break;
			}
		}
	}

	
	if (detailObjectLeaf != -1)
	{
		if ( nNumFastObjectsInCurLeaf )
		{
			CFastDetailLeafSpriteList *pNew = new CFastDetailLeafSpriteList;
			pNew->m_nNumSprites = nNumFastObjectsInCurLeaf;
			pNew->m_nNumSIMDSprites = ( 3 + nNumFastObjectsInCurLeaf ) >> 2;
			pNew->m_pSprites = pCurFastSpriteOut;
			pCurFastSpriteOut += pNew->m_nNumSIMDSprites;
			ClientLeafSystem()->SetSubSystemDataInLeaf( 
				detailObjectLeaf, CLSUBSYSTEM_DETAILOBJECTS, pNew );
			engine->SetLeafFlag( detailObjectLeaf, LEAF_FLAGS_CONTAINS_DETAILOBJECTS );	// for fast searches
		}
		ClientLeafSystem()->SetDetailObjectsInLeaf( detailObjectLeaf, 
													firstDetailObject, detailObjectCount );
	}
	engine->RecalculateBSPLeafFlags();

}


Vector CDetailObjectSystem::GetSpriteMiddleBottomPosition( DetailObjectLump_t const &lump ) const
{
	DetailPropSpriteDict_t &dict = s_DetailObjectSystem.DetailSpriteDict( lump.m_DetailModel );

	Vector vecDir;
	QAngle Angles;

	VectorSubtract( lump.m_Origin + Vector(0,-100,0), lump.m_Origin, vecDir );
	vecDir.z = 0.0f;
	VectorAngles( vecDir, Angles );

	Vector vecOrigin, dx, dy;
	AngleVectors( Angles, NULL, &dx, &dy );

	Vector2D ul, lr;
	float scale = lump.m_flScale;
	Vector2DMultiply( dict.m_UL, scale, ul );
	Vector2DMultiply( dict.m_LR, scale, lr );

	VectorMA( lump.m_Origin, ul.x, dx, vecOrigin );
	VectorMA( vecOrigin, ul.y, dy, vecOrigin );
	dx *= (lr.x - ul.x);
	dy *= (lr.y - ul.y);

	Vector2D texul, texlr;
	texul = dict.m_TexUL;
	texlr = dict.m_TexLR;

	return vecOrigin + dy + 0.5 * dx;
}


void CDetailObjectSystem::UnserializeFastSprite( FastSpriteX4_t *pSpritex4, int nSubField, DetailObjectLump_t const &lump, bool bFlipped, Vector const &posOffset )
{
	++m_ShadowReport.m_nFastSprites;
	Vector pos = lump.m_Origin + posOffset;
	pos = GetSpriteMiddleBottomPosition( lump ) + posOffset;

	pSpritex4->m_Pos.X( nSubField ) = pos.x;
	pSpritex4->m_Pos.Y( nSubField ) = pos.y;
	pSpritex4->m_Pos.Z( nSubField ) = pos.z;
	DetailPropSpriteDict_t *pSDef = &m_DetailSpriteDict[lump.m_DetailModel];
	Vector normal;
	DetailLightingPoint( lump.m_Origin + posOffset, lump.m_Angles, *pSDef, lump.m_flScale,
		lump.m_Type, pSpritex4->m_LightingOrigins[nSubField], normal );
	pSpritex4->m_LightingNormals[nSubField].Init( normal.x, normal.y, normal.z, lump.m_Orientation );

	SubFloat( pSpritex4->m_HalfWidth, nSubField ) = 0.5 * lump.m_flScale * ( pSDef->m_LR.x - pSDef->m_UL.x );
	SubFloat( pSpritex4->m_Height, nSubField ) = lump.m_flScale * ( pSDef->m_LR.y - pSDef->m_UL.y );
	if ( !bFlipped )
	{
		pSDef = &m_DetailSpriteDictFlipped[lump.m_DetailModel];
	}
	DetailBakedColor( lump.m_Lighting, pSpritex4->m_RGBColor[nSubField] );
	pSpritex4->m_RGBColor[nSubField][3] = 255;

	pSpritex4->m_pSpriteDefs[nSubField] = pSDef;
}



//-----------------------------------------------------------------------------
// Count the number of detail sprites in the leaf list
//-----------------------------------------------------------------------------
int CDetailObjectSystem::CountSpritesInLeafList( int nLeafCount, LeafIndex_t *pLeafList ) const
{
	VPROF_BUDGET( "CDetailObjectSystem::CountSpritesInLeafList", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );
	int nPropCount = 0;
	int nFirstDetailObject, nDetailObjectCount;
	for ( int i = 0; i < nLeafCount; ++i )
	{
		// FIXME: This actually counts *everything* in the leaf, which is ok for now
		// given how we're using it
		ClientLeafSystem()->GetDetailObjectsInLeaf( pLeafList[i], nFirstDetailObject, nDetailObjectCount );
		nPropCount += nDetailObjectCount;
	}

	return nPropCount;
}

//-----------------------------------------------------------------------------
// Count the number of fast sprites in the leaf list
//-----------------------------------------------------------------------------
int CDetailObjectSystem::CountFastSpritesInLeafList( int nLeafCount, LeafIndex_t const *pLeafList,
													 int *nMaxFoundInLeaf ) const
{
	VPROF_BUDGET( "CDetailObjectSystem::CountSpritesInLeafList", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );
	int nCount = 0;
	int nMax = 0;
	for ( int i = 0; i < nLeafCount; ++i )
	{
		CFastDetailLeafSpriteList *pData = reinterpret_cast< CFastDetailLeafSpriteList *> (
			ClientLeafSystem()->GetSubSystemDataInLeaf( pLeafList[i], CLSUBSYSTEM_DETAILOBJECTS ) );
		if ( pData )
		{
			nCount += pData->m_nNumSprites;
			nMax = MAX( nMax, pData->m_nNumSprites );
		}
	}
	*nMaxFoundInLeaf = ( nMax + 3 ) & ~3;					// round up
	return nCount;
}


//-----------------------------------------------------------------------------
// Count the number of detail sprite quads in the leaf list
//-----------------------------------------------------------------------------
int CDetailObjectSystem::CountSpriteQuadsInLeafList( int nLeafCount, LeafIndex_t *pLeafList ) const
{
#ifdef USE_DETAIL_SHAPES
	VPROF_BUDGET( "CDetailObjectSystem::CountSpritesInLeafList", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );
	int nQuadCount = 0;
	int nFirstDetailObject, nDetailObjectCount;
	for ( int i = 0; i < nLeafCount; ++i )
	{
		// FIXME: This actually counts *everything* in the leaf, which is ok for now
		// given how we're using it
		ClientLeafSystem()->GetDetailObjectsInLeaf( pLeafList[i], nFirstDetailObject, nDetailObjectCount );
		for ( int j = 0; j < nDetailObjectCount; ++j )
		{
			nQuadCount += m_DetailObjects[j + nFirstDetailObject].QuadsToDraw();
		}
	}

	return nQuadCount;
#else
	return CountSpritesInLeafList( nLeafCount, pLeafList );
#endif
}


#define TREATASINT(x) ( *(  ( (int32 const *)( &(x) ) ) ) )

//-----------------------------------------------------------------------------
// Sorts sprites in back-to-front order
//-----------------------------------------------------------------------------
inline bool CDetailObjectSystem::SortLessFunc( const CDetailObjectSystem::SortInfo_t &left, const CDetailObjectSystem::SortInfo_t &right )
{
	return TREATASINT( left.m_flDistance ) > TREATASINT( right.m_flDistance );
}


int CDetailObjectSystem::SortSpritesBackToFront( int nLeaf, const Vector &viewOrigin, const DistanceFadeInfo_t &fadeInfo, SortInfo_t *pSortInfo )
{
	VPROF_BUDGET( "CDetailObjectSystem::SortSpritesBackToFront", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );
	int nFirstDetailObject, nDetailObjectCount;
	ClientLeafSystem()->GetDetailObjectsInLeaf( nLeaf, nFirstDetailObject, nDetailObjectCount );

	Vector vecDelta;
	int nCount = 0;
	nDetailObjectCount += nFirstDetailObject;
	for ( int j = nFirstDetailObject; j < nDetailObjectCount; ++j )
	{
		CDetailModel &model = m_DetailObjects[j];
		if ( model.GetType() == DETAIL_PROP_TYPE_MODEL )
			continue;

		float flSqDist;
		uint8 nAlpha = ComputeDistanceFade( &flSqDist, fadeInfo, viewOrigin, model.GetRenderOrigin() );
		if ( nAlpha == 0 )
			continue;

		// Perform screen alignment if necessary.
		model.ComputeAngles();
		SortInfo_t *pSortInfoCurrent = &pSortInfo[nCount];

		pSortInfoCurrent->m_nIndex = j;
		pSortInfoCurrent->m_nAlpha = nAlpha;

		// Compute distance from the camera to each object
		pSortInfoCurrent->m_flDistance = flSqDist;
		++nCount;
	}

	if ( nCount )
	{
		VPROF( "CDetailObjectSystem::SortSpritesBackToFront -- Sort" );
		std::make_heap( pSortInfo, pSortInfo + nCount, SortLessFunc ); 
		std::sort_heap( pSortInfo, pSortInfo + nCount, SortLessFunc ); 
	}

	return nCount;
}


#define MAGIC_NUMBER (1<<23)
#ifdef PLAT_BIG_ENDIAN
#define MANTISSA_LSB_OFFSET 3
#else
#define MANTISSA_LSB_OFFSET 0
#endif

static fltx4 Four_MagicNumbers={ MAGIC_NUMBER, MAGIC_NUMBER, MAGIC_NUMBER, MAGIC_NUMBER };
static fltx4 Four_255s={ 255.0, 255.0, 255.0, 255.0 };

static ALIGN16 int32 And255Mask[4]= {0xff,0xff,0xff,0xff};
#define PIXMASK ( * ( reinterpret_cast< fltx4 *>( &And255Mask ) ) )

int CDetailObjectSystem::BuildOutSortedSprites( CFastDetailLeafSpriteList *pData,
											    const DistanceFadeInfo_t &info,
												Vector const &viewOrigin,
												Vector const &viewForward,
												Vector const &viewRight,
												Vector const &viewUp )
{
	// part 1 - do all vertex math, fading, etc into a buffer, using as much simd as we can
	int nSIMDSprites = pData->m_nNumSIMDSprites;
	FastSpriteX4_t const *pSprites = pData->m_pSprites;
	SortInfo_t *pOut = m_pFastSortInfo;
	pOut[0].m_nIndex = 1;

	FastSpriteQuadBuildoutBufferX4_t *pQuadBufferOut = m_pBuildoutBuffer;
	pQuadBufferOut->m_Coords[0].x = Four_Zeros;
	int curidx = 0;
	int nLastBfMask = 0;

	Vector4D vNormal( -viewForward.x, -viewForward.y, -viewForward.z, 0.0 );

	FourVectors vecViewPos;
	vecViewPos.DuplicateVector( viewOrigin );
	fltx4 maxsqdist = ReplicateX4( info.m_flMaxDistSqr );

	fltx4 falloffFactor = ReplicateX4( 1.0/ ( info.m_flMaxDistSqr - info.m_flMinDistSqr ) );
	fltx4 startFade = ReplicateX4( info.m_flMinDistSqr );

	FourVectors vecUp;
	vecUp.DuplicateVector(Vector(0,0,1) );
	FourVectors vecFwd;
	vecFwd.DuplicateVector( viewForward );

	do
	{
		// calculate alpha
		FourVectors ofs = pSprites->m_Pos;
		ofs -= vecViewPos;
		fltx4 ofsDotFwd = ofs * vecFwd;
		fltx4 distanceSquared = ofs * ofs;
		nLastBfMask = TestSignSIMD( OrSIMD( ofsDotFwd, CmpGtSIMD( distanceSquared, maxsqdist ) ) );		//  cull
		if ( nLastBfMask != 0xf )
		{
			FourVectors dx1;
			dx1.x = fnegate( ofs.y );
			dx1.y = ( ofs.x );
			dx1.z = Four_Zeros;
			dx1.VectorNormalizeFast();
				
			FourVectors vecDx = dx1;
			FourVectors vecDy = vecUp;

			FourVectors vecPos0 = pSprites->m_Pos;

			vecDx *= pSprites->m_HalfWidth;
			vecDy *= pSprites->m_Height;
			fltx4 alpha = MulSIMD( falloffFactor, SubSIMD( distanceSquared, startFade ) );
			alpha = SubSIMD( Four_Ones, MinSIMD( MaxSIMD( alpha, Four_Zeros), Four_Ones ) );

			pQuadBufferOut->m_Alpha = AddSIMD( Four_MagicNumbers, 
											   MulSIMD( Four_255s,alpha ) );

			vecPos0 += vecDx;
			pQuadBufferOut->m_Coords[0] = vecPos0;
			vecPos0 -= vecDy;
			pQuadBufferOut->m_Coords[1] = vecPos0;
			vecPos0 -= vecDx;
			vecPos0 -= vecDx;
			pQuadBufferOut->m_Coords[2] = vecPos0;
			vecPos0 += vecDy;
			pQuadBufferOut->m_Coords[3] = vecPos0;

			memcpy( pQuadBufferOut->m_pSpriteDefs, pSprites->m_pSpriteDefs, sizeof( pSprites->m_pSpriteDefs ) );

			fltx4 fetch4 = *( ( fltx4 *) ( &pSprites->m_RGBColor[0][0] ) );
			*( (fltx4 *) ( & ( pQuadBufferOut->m_RGBColor[0][0] ) ) ) = fetch4;
			if ( UsesShadowLitSprites() )
			{
				for ( int k = 0; k < 4; ++k )
				{
					pQuadBufferOut->m_LightingOrigins[k] = pSprites->m_LightingOrigins[k];
					pQuadBufferOut->m_LightingNormals[k] = pSprites->m_LightingNormals[k];
				}
			}

			//!! bug!! store distance
			// !! speed!! simd?
			pOut[0].m_nIndex = curidx;
			pOut[0].m_flDistance = SubFloat( distanceSquared, 0 );
			pOut[1].m_nIndex = curidx+1;
			pOut[1].m_flDistance = SubFloat( distanceSquared, 1 );
			pOut[2].m_nIndex = curidx+2;
			pOut[2].m_flDistance = SubFloat( distanceSquared, 2 );
			pOut[3].m_nIndex = curidx+3;
			pOut[3].m_flDistance = SubFloat( distanceSquared, 3 );
			pQuadBufferOut->m_Normal = vNormal;
			curidx += 4;
			pOut += 4;
			pQuadBufferOut++;
		}
		pSprites++;
	} while( --nSIMDSprites );

	// adjust count for tail
	int nCount = pOut - m_pFastSortInfo;
	if ( nLastBfMask != 0xf )						// if last not skipped
		nCount -= ( 0 - pData->m_nNumSprites ) & 3;

	// part 2 - sort
	if ( nCount )
	{
		VPROF( "CDetailObjectSystem::SortSpritesBackToFront -- Sort" );
		std::make_heap( m_pFastSortInfo, m_pFastSortInfo + nCount, SortLessFunc ); 
		std::sort_heap( m_pFastSortInfo, m_pFastSortInfo + nCount, SortLessFunc ); 
	}
	return nCount;
}


static void s_RenderFastSpriteGuts( CDetailObjectSystem *pThis, DistanceFadeInfo_t info, Vector viewOrigin, Vector viewForward, Vector viewRight, Vector viewUp, int nNumLeafs, CUtlEnvelope<LeafIndex_t> const &leaflist )
{
	pThis->RenderFastSprites( info, viewOrigin, viewForward, viewRight, viewUp, nNumLeafs, leaflist );

}

void CDetailObjectSystem::RenderFastSprites( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeafCount, LeafIndex_t const * pLeafList )
{
	// Here, we must draw all detail objects back-to-front
	// FIXME: Cache off a sorted list so we don't have to re-sort every frame

	// Count the total # of detail quads we possibly could render
	int nMaxInLeaf;

	int nQuadCount = CountFastSpritesInLeafList( nLeafCount, pLeafList, &nMaxInLeaf );
	if ( nQuadCount == 0 )
		return;
	if  ( r_DrawDetailProps.GetInt() == 0 )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	const bool bShadowLit = UsesShadowLitSprites();
	IMaterial *pMaterial = bShadowLit ? m_DetailShadowLitMaterial : m_DetailSpriteMaterial;
	if ( ShouldDrawInWireFrameMode() || r_DrawDetailProps.GetInt() == 2 )
	{
		pMaterial = m_DetailWireframeMaterial;
	}

	CMeshBuilder meshBuilder;
	DetailPropFlashlightMode_t flashlightMode = DetailPropFlashlightMode();
	IMesh *pMesh = pRenderContext->GetDynamicMesh( flashlightMode != DPFM_MULTIPASS, NULL, NULL, pMaterial );

	
	int nMaxVerts, nMaxIndices;
	pRenderContext->GetMaxToRender( pMesh, false, &nMaxVerts, &nMaxIndices );
	int nMaxQuadsToDraw = nMaxIndices / 6;
	if ( nMaxQuadsToDraw > nMaxVerts / 4 ) 
	{
		nMaxQuadsToDraw = nMaxVerts / 4;
	}

	int nQuadsToDraw = MIN( nQuadCount, nMaxQuadsToDraw );
	int nQuadsRemaining = nQuadsToDraw;

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );



	// Sort detail sprites in each leaf independently; then render them
	for ( int i = 0; i < nLeafCount; ++i )
	{
		int nLeaf = pLeafList[i];

		CFastDetailLeafSpriteList *pData = reinterpret_cast<CFastDetailLeafSpriteList *> (
			ClientLeafSystem()->GetSubSystemDataInLeaf( nLeaf, CLSUBSYSTEM_DETAILOBJECTS ) );

		if ( pData && pData->m_nNumSprites )
		{
			int nCount = BuildOutSortedSprites( pData, info, viewOrigin, viewForward, viewRight, viewUp );

			// part 3 - stuff the sorted sprites into the vb
			SortInfo_t const *pDraw = m_pFastSortInfo;
			FastSpriteQuadBuildoutBufferNonSIMDView_t const *pQuadBuffer =
				( FastSpriteQuadBuildoutBufferNonSIMDView_t const *) m_pBuildoutBuffer;

			COMPILE_TIME_ASSERT( sizeof( FastSpriteQuadBuildoutBufferNonSIMDView_t ) ==
								 sizeof( FastSpriteQuadBuildoutBufferX4_t ) );

			while( nCount )
			{
				if ( ! nQuadsRemaining )					// no room left?
				{
					meshBuilder.End();
					pMesh->Draw();
					if( flashlightMode == DPFM_MULTIPASS )
						shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );
					nQuadsRemaining = nQuadsToDraw;
					meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );
				}
				int nToDraw = MIN( nCount, nQuadsRemaining );
				nCount -= nToDraw;
				nQuadsRemaining -= nToDraw;
				while( nToDraw-- )
				{
					// draw the sucker
					int nSIMDIdx = pDraw->m_nIndex >> 2;
					int nSubIdx = pDraw->m_nIndex & 3;

					FastSpriteQuadBuildoutBufferNonSIMDView_t const *pquad = pQuadBuffer+nSIMDIdx;
					const Vector4D &vNormal = pquad->m_Normal;
					const Vector &vLightOrigin = pquad->m_LightingOrigins[nSubIdx];
					const Vector4D &vLightNormal = pquad->m_LightingNormals[nSubIdx];
					DetailPropSpriteDict_t *pDict = pquad->m_pSpriteDefs[nSubIdx];

					// voodoo - since every 4-byte field is in 4s, offset structure pointer by a couple of floats to handle sub-index
					pquad = (FastSpriteQuadBuildoutBufferNonSIMDView_t const *) ( ( (intp) ( pquad ) )+ ( nSubIdx << 2 ) );
					uint8 const *pColorsCasted = reinterpret_cast<uint8 const *> ( pquad->m_Alpha );

					uint8 color[4];
					color[0] = pquad->m_RGBColor[0][0];
					color[1] = pquad->m_RGBColor[0][1];
					color[2] = pquad->m_RGBColor[0][2];
					color[3] = pColorsCasted[MANTISSA_LSB_OFFSET];
					meshBuilder.Position3f( pquad->m_flX0[0], pquad->m_flY0[0], pquad->m_flZ0[0] );
					meshBuilder.Color4ubv( color );
					meshBuilder.TexCoord2f( 0, pDict->m_TexLR.x, pDict->m_TexLR.y );
					meshBuilder.Normal3fv( vNormal.Base() );
					AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );

					meshBuilder.Position3f( pquad->m_flX1[0], pquad->m_flY1[0], pquad->m_flZ1[0] );
					meshBuilder.Color4ubv( color );
					meshBuilder.TexCoord2f( 0, pDict->m_TexLR.x, pDict->m_TexUL.y );
					meshBuilder.Normal3fv( vNormal.Base() );
					AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );

					meshBuilder.Position3f( pquad->m_flX2[0], pquad->m_flY2[0], pquad->m_flZ2[0] );
					meshBuilder.Color4ubv( color );
					meshBuilder.TexCoord2f( 0, pDict->m_TexUL.x, pDict->m_TexUL.y );
					meshBuilder.Normal3fv( vNormal.Base() );
					AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );

					meshBuilder.Position3f( pquad->m_flX3[0], pquad->m_flY3[0], pquad->m_flZ3[0] );
					meshBuilder.Color4ubv( color );
					meshBuilder.TexCoord2f( 0, pDict->m_TexUL.x, pDict->m_TexLR.y );
					meshBuilder.Normal3fv( vNormal.Base() );
					AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );
					pDraw++;
				}
			}
		}
	}
	meshBuilder.End();
	pMesh->Draw();
	if( flashlightMode == DPFM_MULTIPASS )
		shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );

	pRenderContext->PopMatrix();
}

static void PushSinglePassFlashLightState( DetailPropFlashlightMode_t nMode )
{
//#ifndef _X360
	shadowmgr->PushSinglePassFlashlightStateEnabled( nMode == DPFM_SINGLEPASS );
//#endif
}
static void PopSinglePassFlashLightState( void )
{
//#ifndef _X360
	shadowmgr->PopSinglePassFlashlightStateEnabled();
//#endif
}
//-----------------------------------------------------------------------------
// Renders all translucent detail objects in a particular set of leaves
//-----------------------------------------------------------------------------
void CDetailObjectSystem::RenderTranslucentDetailObjects( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeafCount, LeafIndex_t *pLeafList )
{
	VPROF_BUDGET( "CDetailObjectSystem::RenderTranslucentDetailObjects", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );
	if ( !nLeafCount || ( m_bGpuSprites && !m_DetailObjects.Count() ) )
		return;

	// We better not have any partially drawn leaf of detail sprites!
	Assert( m_nSpriteCount == m_nFirstSprite );

	DetailPropFlashlightMode_t flashlightMode = DetailPropFlashlightMode();
	CMatRenderContextPtr pRenderContext( materials );
	if ( m_pFastSortInfo )
	{
		PushSinglePassFlashLightState( flashlightMode );
		ICallQueue *pQueue = pRenderContext->GetCallQueue();
		if ( pQueue && r_ThreadedDetailProps.GetInt() )
		{
			pQueue->QueueCall( s_RenderFastSpriteGuts, this, info, viewOrigin, viewForward, viewRight, viewUp,
			    nLeafCount, CUtlEnvelope<LeafIndex_t>( pLeafList, nLeafCount ) );
		}
		else
			RenderFastSprites( info, viewOrigin, viewForward, viewRight, viewUp, nLeafCount, pLeafList );
		PopSinglePassFlashLightState();
	}

	// FIXME: Cache off a sorted list so we don't have to re-sort every frame

	// Count the total # of detail quads we possibly could render
	int nQuadCount = CountSpriteQuadsInLeafList( nLeafCount, pLeafList );
	if ( nQuadCount == 0 )
		return;

	PushSinglePassFlashLightState( flashlightMode );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	IMaterial *pMaterial = UsesShadowLitSprites() ? m_DetailShadowLitMaterial : m_DetailSpriteMaterial;
	if ( ShouldDrawInWireFrameMode() || r_DrawDetailProps.GetInt() == 2 )
	{
		pMaterial = m_DetailWireframeMaterial;
	}

	CMeshBuilder meshBuilder;
	IMesh *pMesh = pRenderContext->GetDynamicMesh( flashlightMode != DPFM_MULTIPASS, NULL, NULL, pMaterial );

	int nMaxVerts, nMaxIndices;
	pRenderContext->GetMaxToRender( pMesh, false, &nMaxVerts, &nMaxIndices );
	int nMaxQuadsToDraw = nMaxIndices / 6;
	if ( nMaxQuadsToDraw > nMaxVerts / 4 ) 
	{
		nMaxQuadsToDraw = nMaxVerts / 4;
	}

	int nQuadsToDraw = nQuadCount;
	if ( nQuadsToDraw > nMaxQuadsToDraw )
	{
		nQuadsToDraw = nMaxQuadsToDraw;
	}

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );

	int nQuadsDrawn = 0;
	for ( int i = 0; i < nLeafCount; ++i )
	{
		int nLeaf = pLeafList[i];

		int nFirstDetailObject, nDetailObjectCount;
		ClientLeafSystem()->GetDetailObjectsInLeaf( nLeaf, nFirstDetailObject, nDetailObjectCount );

		// Sort detail sprites in each leaf independently; then render them
		SortInfo_t *pSortInfo = m_pSortInfo;
		int nCount = SortSpritesBackToFront( nLeaf, viewOrigin, info, pSortInfo );

		for ( int j = 0; j < nCount; ++j )
		{
			CDetailModel &model = m_DetailObjects[ pSortInfo[j].m_nIndex ];
			int nQuadsInModel = model.QuadsToDraw();

			// Prevent the batches from getting too large
			if ( nQuadsDrawn + nQuadsInModel > nQuadsToDraw )
			{
				meshBuilder.End();
				pMesh->Draw();
				if( flashlightMode == DPFM_MULTIPASS )
					shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );

				nQuadCount -= nQuadsDrawn;
				nQuadsToDraw = nQuadCount;
				if (nQuadsToDraw > nMaxQuadsToDraw)
				{
					nQuadsToDraw = nMaxQuadsToDraw;
				}

				meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );
				nQuadsDrawn = 0;
			}

			model.DrawSprite( meshBuilder, pSortInfo[j].m_nAlpha );

			nQuadsDrawn += nQuadsInModel;
		}
	}

	meshBuilder.End();
	pMesh->Draw();
	if( flashlightMode == DPFM_MULTIPASS )
		shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );
	PopSinglePassFlashLightState();

	pRenderContext->PopMatrix();
}


void CDetailObjectSystem::RenderFastTranslucentDetailObjectsInLeaf( CFastDetailLeafSpriteList *pData, const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeaf, const Vector &vecClosestPoint, bool bFirstCallThisFrame )
{

	if ( bFirstCallThisFrame || ( m_nSortedFastLeaf != nLeaf ) )
	{
		m_nSortedFastLeaf = nLeaf;
		pData->m_nNumPendingSprites = BuildOutSortedSprites( pData, info, viewOrigin, viewForward, viewRight, viewUp );
		pData->m_nStartSpriteIndex = 0;
	}
	if ( pData->m_nNumPendingSprites == 0 )
	{
		return;
	}

	Vector vecDelta;
	VectorSubtract( vecClosestPoint, viewOrigin, vecDelta );
	float flMinDistance = vecDelta.LengthSqr();
		
	// we're not supposed to render sprites < flmindistance
	if ( m_pFastSortInfo[pData->m_nStartSpriteIndex].m_flDistance < flMinDistance )
	{
		return;
	}


	int nCount = pData->m_nNumPendingSprites;


	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();
		
	const bool bShadowLit = UsesShadowLitSprites();
	IMaterial *pMaterial = bShadowLit ? m_DetailShadowLitMaterial : m_DetailSpriteMaterial;
	if ( ShouldDrawInWireFrameMode() || r_DrawDetailProps.GetInt() == 2 )
	{
		pMaterial = m_DetailWireframeMaterial;
	}
		
	CMeshBuilder meshBuilder;
	DetailPropFlashlightMode_t flashlightMode = DetailPropFlashlightMode();
	IMesh *pMesh = pRenderContext->GetDynamicMesh( false /*flashlightMode != DPFM_MULTIPASS*/, NULL, NULL, pMaterial );



	int nMaxVerts, nMaxIndices;
	pRenderContext->GetMaxToRender( pMesh, false, &nMaxVerts, &nMaxIndices );
	int nMaxQuadsToDraw = nMaxIndices / 6;
	if ( nMaxQuadsToDraw > nMaxVerts / 4 ) 
	{
		nMaxQuadsToDraw = nMaxVerts / 4;
	}
		
	int nQuadsToDraw = MIN( nCount, nMaxQuadsToDraw );
	int nQuadsRemaining = nQuadsToDraw;
		
	meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );

	SortInfo_t const *pDraw = m_pFastSortInfo + pData->m_nStartSpriteIndex;

	FastSpriteQuadBuildoutBufferNonSIMDView_t const *pQuadBuffer =
		( FastSpriteQuadBuildoutBufferNonSIMDView_t const *) m_pBuildoutBuffer;
	
	while( nCount && ( pDraw->m_flDistance >= flMinDistance ) )
	{
		if ( ! nQuadsRemaining )					// no room left?
		{
			meshBuilder.End();
			pMesh->Draw();
			if( flashlightMode == DPFM_MULTIPASS )
				shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );
			nQuadsRemaining = nQuadsToDraw;
			meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );
		}
		int nToDraw = MIN( nCount, nQuadsRemaining );
		nCount -= nToDraw;
		nQuadsRemaining -= nToDraw;
		while( nToDraw-- )
		{
			// draw the sucker
			int nSIMDIdx = pDraw->m_nIndex >> 2;
			int nSubIdx = pDraw->m_nIndex & 3;

			FastSpriteQuadBuildoutBufferNonSIMDView_t const *pquad = pQuadBuffer+nSIMDIdx;

			const Vector4D &vNormal = pquad->m_Normal;
			const Vector &vLightOrigin = pquad->m_LightingOrigins[nSubIdx];
			const Vector4D &vLightNormal = pquad->m_LightingNormals[nSubIdx];
			DetailPropSpriteDict_t *pDict = pquad->m_pSpriteDefs[nSubIdx];

			// voodoo - since every 4-byte field is in 4s, offset structure pointer by a couple of floats to handle sub-index
			pquad = (FastSpriteQuadBuildoutBufferNonSIMDView_t const *) ( ( (intp) ( pquad ) )+ ( nSubIdx << 2 ) );
			uint8 const *pColorsCasted = reinterpret_cast<uint8 const *> ( pquad->m_Alpha );

			uint8 color[4];
			color[0] = pquad->m_RGBColor[0][0];
			color[1] = pquad->m_RGBColor[0][1];
			color[2] = pquad->m_RGBColor[0][2];
			color[3] = pColorsCasted[MANTISSA_LSB_OFFSET];
			meshBuilder.Position3f( pquad->m_flX0[0], pquad->m_flY0[0], pquad->m_flZ0[0] );
			meshBuilder.Color4ubv( color );
			meshBuilder.TexCoord2f( 0, pDict->m_TexLR.x, pDict->m_TexLR.y );
			meshBuilder.Normal3fv( vNormal.Base() );
			AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );

			meshBuilder.Position3f( pquad->m_flX1[0], pquad->m_flY1[0], pquad->m_flZ1[0] );
			meshBuilder.Color4ubv( color );
			meshBuilder.TexCoord2f( 0, pDict->m_TexLR.x, pDict->m_TexUL.y );
			meshBuilder.Normal3fv( vNormal.Base() );
			AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );

			meshBuilder.Position3f( pquad->m_flX2[0], pquad->m_flY2[0], pquad->m_flZ2[0] );
			meshBuilder.Color4ubv( color );
			meshBuilder.TexCoord2f( 0, pDict->m_TexUL.x, pDict->m_TexUL.y );
			meshBuilder.Normal3fv( vNormal.Base() );
			AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );

			meshBuilder.Position3f( pquad->m_flX3[0], pquad->m_flY3[0], pquad->m_flZ3[0] );
			meshBuilder.Color4ubv( color );
			meshBuilder.TexCoord2f( 0, pDict->m_TexUL.x, pDict->m_TexLR.y );
			meshBuilder.Normal3fv( vNormal.Base() );
			AdvanceFastSpriteVertex( meshBuilder, bShadowLit, vLightOrigin, vLightNormal );
			pDraw++;
		}
	}
	pData->m_nNumPendingSprites = nCount;
	pData->m_nStartSpriteIndex = pDraw - m_pFastSortInfo;

	meshBuilder.End();
	pMesh->Draw();
	if( flashlightMode == DPFM_MULTIPASS )
		shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );


	pRenderContext->PopMatrix();

}

//-----------------------------------------------------------------------------
// Renders a subset of the detail objects in a particular leaf (for interleaving with other translucent entities)
//-----------------------------------------------------------------------------
void CDetailObjectSystem::RenderTranslucentDetailObjectsInLeaf( const DistanceFadeInfo_t &info, const Vector &viewOrigin, const Vector &viewForward, const Vector &viewRight, const Vector &viewUp, int nLeaf, const Vector *pVecClosestPoint )
{
	VPROF_BUDGET( "CDetailObjectSystem::RenderTranslucentDetailObjectsInLeaf", VPROF_BUDGETGROUP_DETAILPROP_RENDERING );

	if ( !r_DrawDetailProps.GetBool() || ( m_bGpuSprites && !m_DetailObjects.Count() ) )
		return;

	DetailPropFlashlightMode_t flashlightMode = DetailPropFlashlightMode();
	CFastDetailLeafSpriteList *pData = reinterpret_cast< CFastDetailLeafSpriteList *> (
		ClientLeafSystem()->GetSubSystemDataInLeaf( nLeaf, CLSUBSYSTEM_DETAILOBJECTS ) );
	if ( pData && pData->m_nNumSprites )
	{
		shadowmgr->PushSinglePassFlashlightStateEnabled( flashlightMode == DPFM_SINGLEPASS );
		CMatRenderContextPtr pRenderContext( materials );
		Assert( m_pFastSortInfo );
		ICallQueue *pQueue = pRenderContext->GetCallQueue();
		Vector cpnt = viewOrigin;
		if ( pVecClosestPoint )
		{
			cpnt = *pVecClosestPoint;
		}
		if ( pQueue && r_ThreadedDetailProps.GetInt() )
		{
			pQueue->QueueCall( this, &CDetailObjectSystem::RenderFastTranslucentDetailObjectsInLeaf,
							   pData, RefToVal( info ), viewOrigin, viewForward, viewRight, viewUp, 
							   nLeaf, cpnt, m_bFirstLeaf );
		}
		else
		{
			RenderFastTranslucentDetailObjectsInLeaf( pData, info, viewOrigin, viewForward, viewRight, viewUp, 
													  nLeaf, cpnt, m_bFirstLeaf );
		}

		m_bFirstLeaf = false;
		shadowmgr->PopSinglePassFlashlightStateEnabled();
	}

	// We may have already sorted this leaf. If not, sort the leaf.
	if ( m_nSortedLeaf != nLeaf )
	{
		m_nSortedLeaf = nLeaf;
		m_nSpriteCount = 0;
		m_nFirstSprite = 0;

		// Count the total # of detail sprites we possibly could render
		LeafIndex_t nLeafIndex = nLeaf;
		int nSpriteCount = CountSpritesInLeafList( 1, &nLeafIndex );
		if (nSpriteCount == 0)
			return;

		// Sort detail sprites in each leaf independently; then render them
		m_nSpriteCount = SortSpritesBackToFront( nLeaf, viewOrigin, info, m_pSortInfo );
		Assert( m_nSpriteCount <= nSpriteCount );
	}

	// No more to draw? Bye!
	if ( m_nSpriteCount == m_nFirstSprite )
		return;

	float flMinDistance = 0.0f;
	if ( pVecClosestPoint )
	{
		Vector vecDelta;
		VectorSubtract( *pVecClosestPoint, viewOrigin, vecDelta );
		flMinDistance = vecDelta.LengthSqr();
	}

	if ( m_pSortInfo[m_nFirstSprite].m_flDistance < flMinDistance )
		return;

	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();

	IMaterial *pMaterial = UsesShadowLitSprites() ? m_DetailShadowLitMaterial : m_DetailSpriteMaterial;
	if ( ShouldDrawInWireFrameMode() || r_DrawDetailProps.GetInt() == 2 )
	{
		pMaterial = m_DetailWireframeMaterial;
	}

	CMeshBuilder meshBuilder;
	IMesh *pMesh = pRenderContext->GetDynamicMesh( flashlightMode != DPFM_MULTIPASS, NULL, NULL, pMaterial );

	shadowmgr->PushSinglePassFlashlightStateEnabled( flashlightMode == DPFM_SINGLEPASS );

	int nMaxVerts, nMaxIndices;
	pRenderContext->GetMaxToRender( pMesh, false, &nMaxVerts, &nMaxIndices );

	// needs to be * 4 since there are a max of 4 quads per detail object
	int nQuadCount = ( m_nSpriteCount - m_nFirstSprite ) * 4;
	int nMaxQuadsToDraw = nMaxIndices/6;
	if ( nMaxQuadsToDraw > nMaxVerts / 4 )
	{
		nMaxQuadsToDraw = nMaxVerts / 4;
	}
	int nQuadsToDraw = nQuadCount;
	if ( nQuadsToDraw > nMaxQuadsToDraw )
	{
		nQuadsToDraw = nMaxQuadsToDraw;
	}

	meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );

	int nQuadsDrawn = 0;
	while ( m_nFirstSprite < m_nSpriteCount && m_pSortInfo[m_nFirstSprite].m_flDistance >= flMinDistance )
	{
		CDetailModel &model = m_DetailObjects[m_pSortInfo[m_nFirstSprite].m_nIndex];
		int nQuadsInModel = model.QuadsToDraw();
		if ( nQuadsDrawn + nQuadsInModel > nQuadsToDraw )
		{
			meshBuilder.End();
			pMesh->Draw();
			if( flashlightMode == DPFM_MULTIPASS )
				shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );

			nQuadCount = ( m_nSpriteCount - m_nFirstSprite ) * 4;
			nQuadsToDraw = nQuadCount;
			if (nQuadsToDraw > nMaxQuadsToDraw)
			{
				nQuadsToDraw = nMaxQuadsToDraw;
			}

			meshBuilder.Begin( pMesh, MATERIAL_QUADS, nQuadsToDraw );
			nQuadsDrawn = 0;
		}

		model.DrawSprite( meshBuilder, m_pSortInfo[m_nFirstSprite].m_nAlpha );
		++m_nFirstSprite;
		nQuadsDrawn += nQuadsInModel;
	}
	meshBuilder.End();
	pMesh->Draw();
	if( flashlightMode == DPFM_MULTIPASS )
		shadowmgr->FlashlightDrawCallback( DrawMeshCallback, pMesh );

	shadowmgr->PopSinglePassFlashlightStateEnabled();
 	pRenderContext->PopMatrix();
}


//-----------------------------------------------------------------------------
// Computes a distance fade factor (returns fade distance)
//-----------------------------------------------------------------------------
float CDetailObjectSystem::ComputeDetailFadeInfo( DistanceFadeInfo_t *pInfo )
{
	C_BasePlayer *pLocal = C_BasePlayer::GetLocalPlayer();
	float flFactor = pLocal ? pLocal->GetFOVDistanceAdjustFactor() : 1.0f;
	float flDetailDist = m_flDetailFadeEnd / flFactor;
	pInfo->m_flMaxDistSqr = flDetailDist * flDetailDist;
	pInfo->m_flMinDistSqr = m_flDetailFadeStart / flFactor;
	pInfo->m_flMinDistSqr *= pInfo->m_flMinDistSqr;
	pInfo->m_flMinDistSqr = MIN( pInfo->m_flMinDistSqr, pInfo->m_flMaxDistSqr - 1  );
	pInfo->m_flFalloffFactor = 1.0f / ( pInfo->m_flMaxDistSqr - pInfo->m_flMinDistSqr );

	return flDetailDist;
}


//-----------------------------------------------------------------------------
// Builds a list of renderable info for all detail objects to render
//-----------------------------------------------------------------------------
void CDetailObjectSystem::BuildRenderingData( DetailRenderableList_t &list, const SetupRenderInfo_t &info, float flDetailDist, const DistanceFadeInfo_t &fadeInfo )
{
	// Don't bother if we turned off detail props
	if ( !GetClientMode()->ShouldDrawDetailObjects() || ( r_DrawDetailProps.GetInt() == 0 ) )
		return;

	// First, build the list of leaves which are within the appropriate range of detail dist
	// [box/sphere tests of leaf bounds + sphere]
	ISpatialQuery* pQuery = engine->GetBSPTreeQuery();

	int nLeafCount = info.m_pWorldListInfo->m_LeafCount;
	const WorldListLeafData_t *pLeafData = info.m_pWorldListInfo->m_pLeafDataList;
	int *pValidLeafIndex = (int*)stackalloc( nLeafCount * sizeof(int) );
	int nValidLeafs = pQuery->ListLeavesInSphereWithFlagSet(
		pValidLeafIndex, info.m_vecRenderOrigin, flDetailDist, nLeafCount, 
		(const uint16*)pLeafData, sizeof(WorldListLeafData_t), LEAF_FLAGS_CONTAINS_DETAILOBJECTS );

	if ( nValidLeafs == 0 )
		return;

	// FIXME: This loop is necessary to deal with marking leaves as needing detail
	// props. Won't fly in multicore
	int nFirstDetailObject, nDetailObjectCount;
	for ( int i = 0; i < nValidLeafs; ++i )
	{
		int nListLeafIndex = pValidLeafIndex[ i ];
		int nLeaf = pLeafData[ nListLeafIndex ].leafIndex;

		// FIXME: Inherently not threadsafe ( use of nBuildWorldListNumber )
		g_pClientLeafSystem->DrawDetailObjectsInLeaf( nLeaf, info.m_nDetailBuildFrame, 
			nFirstDetailObject, nDetailObjectCount );
	}

	// No detail objects? No work remaining.
	if ( m_DetailObjects.Count() == 0 )
		return;

	// Then, for each leaf within range, compute alpha factor
	float flDistSqr;
	const Vector &vViewOrigin = info.m_vecRenderOrigin;
	for ( int i = 0; i < nValidLeafs; ++i )
	{
		int nListLeafIndex = pValidLeafIndex[ i ];
		int nLeaf = pLeafData[ nListLeafIndex ].leafIndex;

		// FIXME: Inherently not threadsafe ( use of nBuildWorldListNumber )
		g_pClientLeafSystem->GetDetailObjectsInLeaf( nLeaf, nFirstDetailObject, nDetailObjectCount );

		// Compute the translucency. Need to do it now cause we need to
		// know that when we're rendering (opaque stuff is rendered first)
		for ( int j = 0; j < nDetailObjectCount; ++j)
		{
			// Calculate distance (badly)
			CDetailModel& model = m_DetailObjects[ nFirstDetailObject + j ];
			if ( model.GetType() != DETAIL_PROP_TYPE_MODEL )
				continue;

			uint8 nAlpha = ComputeDistanceFade( &flDistSqr, fadeInfo, vViewOrigin, model.GetRenderOrigin() );
			if ( nAlpha == 0 )
				continue;

			// FIXME: Should we return a center + radius so culling can happen?
			// right now, detail objects are not even frustum culled
			int d = list.AddToTail();
			DetailRenderableInfo_t &info = list[d];
			info.m_pRenderable = &model;
			info.m_InstanceData.m_nAlpha = nAlpha;
			info.m_nRenderGroup = ( ( nAlpha != 255 ) || model.IsTranslucent() ) ? RENDER_GROUP_TRANSLUCENT : RENDER_GROUP_OPAQUE;
			info.m_nLeafIndex = nListLeafIndex;

			// FIXME: Inherently not threadsafe, not to mention not easily SIMDable
			// move this to happen in DrawModel()

			// Perform screen alignment if necessary.
			model.ComputeAngles();
		}
	}
}


//-----------------------------------------------------------------------------
// Runtime shadow maps: detail props as shadow casters
//-----------------------------------------------------------------------------
bool CDetailObjectSystem::UsesShadowLitSprites() const
{
	return ShadowMapsDX12_MapState().runtimeActive;
}

void CDetailObjectSystem::GetShadowReport( ShadowReport_t &report ) const
{
	VPROF_BUDGET( "CDetailObjectSystem::GetShadowReport", "Shadowmaps" );
	report = m_ShadowReport;
	report.m_bShadowLitSprites = UsesShadowLitSprites();
	report.m_nOrientationGeneration = m_ShadowOrientation.m_nGeneration;
}

const ShadowMapDetailOrientation_t &CDetailObjectSystem::SnapshotShadowOrientation(
	const Vector &origin, const Vector &forward, const Vector &right, const Vector &up )
{
	VPROF_BUDGET( "CDetailObjectSystem::SnapshotShadowOrientation", "Shadowmaps" );
	const float epsilonSquared = 1.0e-8f;
	// Generation names an immutable receiver tuple, not an active-view switch. Fixed history avoids allocation and
	// preserves main/monitor identities across nested receiver restoration.
	for ( int i = 0; i < m_nShadowOrientationCount; ++i )
	{
		const ShadowMapDetailOrientation_t &snapshot = m_ShadowOrientationHistory[i];
		if ( ( origin - snapshot.m_vecViewOrigin ).LengthSqr() <= epsilonSquared &&
			( forward - snapshot.m_vecViewForward ).LengthSqr() <= epsilonSquared &&
			( right - snapshot.m_vecViewRight ).LengthSqr() <= epsilonSquared &&
			( up - snapshot.m_vecViewUp ).LengthSqr() <= epsilonSquared )
		{
			m_ShadowOrientation = snapshot;
			return m_ShadowOrientation;
		}
	}
	if ( ++m_nLastShadowOrientationGeneration == 0 )
		++m_nLastShadowOrientationGeneration;
	m_ShadowOrientation.m_nGeneration = m_nLastShadowOrientationGeneration;
	m_ShadowOrientation.m_vecViewOrigin = origin;
	m_ShadowOrientation.m_vecViewForward = forward;
	m_ShadowOrientation.m_vecViewRight = right;
	m_ShadowOrientation.m_nShadowSkyRegion = -1;
	m_ShadowOrientation.m_vecViewUp = up;
	m_ShadowOrientationHistory[m_nNextShadowOrientation] = m_ShadowOrientation;
	m_nNextShadowOrientation = ( m_nNextShadowOrientation + 1 ) % SHADOW_ORIENTATION_HISTORY;
	if ( m_nShadowOrientationCount < SHADOW_ORIENTATION_HISTORY )
		++m_nShadowOrientationCount;
	return m_ShadowOrientation;
}

// The feature-lit sprite material and its shadow-depth twin are built from the map's detail sprite material.
void CDetailObjectSystem::InitShadowSpriteMaterials()
{
	if ( !UsesShadowLitSprites() )
		return;
	IMaterial *source = m_DetailSpriteMaterial;
	// FindVar only parses the VMT; the shader converts $basetexture into a texture var during Precache(),
	// which public getters such as GetMappingWidth() force. Before that the var still holds the texture name.
	source->GetMappingWidth();
	bool found = false;
	IMaterialVar *base = source->FindVar( "$basetexture", &found, false );
	const char *pszBaseTexture = NULL;
	if ( found && base->IsTexture() && base->GetTextureValue() )
		pszBaseTexture = base->GetTextureValue()->GetName();
	else if ( found && base->GetType() == MATERIAL_VAR_TYPE_STRING && base->GetStringValue()[0] )
		pszBaseTexture = base->GetStringValue();
	if ( !pszBaseTexture )
		Error( "Runtime shadow maps: detail sprite material %s has no base texture\n", source->GetName() );
	bool referenceFound = false;
	IMaterialVar *reference = source->FindVar( "$alphatestreference", &referenceFound, false );
	const float referenceValue = referenceFound ? reference->GetFloatValue() : 0.5f;
	CMaterialReference *targets[] = { &m_DetailShadowLitMaterial, &m_DetailShadowDepthMaterial, &m_GpuMaterial, &m_GpuDepth };
	for ( int pass = 0; pass < ( m_bGpuSprites ? 4 : 2 ); ++pass )
	{
		const bool gpu = pass >= 2;
		KeyValues *kv = new KeyValues( pass == 2 ? "DX12_DetailPBR" : "DX12_DetailShadowLit" );
		kv->SetString( "$basetexture", pszBaseTexture );
		kv->SetInt( "$alphatest", gpu || source->IsAlphaTested() );
		kv->SetFloat( "$alphatestreference", gpu && !source->IsAlphaTested() ? 0.4f : referenceValue );
		if ( pass == 3 )
		{
			kv->SetInt( "$shadowdepth", 1 );
			kv->SetInt( "$gpucards", 1 );
		}
		else if ( gpu )
		{
			kv->SetInt( "$allowalphatocoverage", 1 );
			kv->SetInt( "$vertexcolor", 1 );
			kv->SetFloat( "$roughness", 0.95f );
			kv->SetFloat( "$metalness", 0 );
			kv->SetFloat( "$backlight", 0.3f );
			kv->SetFloat( "$thickness", 0 );
		}
		else
		{
			kv->SetInt( "$shadowdepth", pass );
			kv->SetInt( "$translucent", source->IsTranslucent() );
			kv->SetInt( "$additive", source->GetMaterialVarFlag( MATERIAL_VAR_ADDITIVE ) );
		}
		bool alphaFound = false, colorFound = false;
		IMaterialVar *alpha = source->FindVar( "$alpha", &alphaFound, false );
		IMaterialVar *color = source->FindVar( "$color", &colorFound, false );
		if ( alphaFound )
			kv->SetFloat( "$alpha", alpha->GetFloatValue() );
		if ( colorFound )
		{
			float tint[3];
			color->GetVecValue( tint, 3 );
			char value[96];
			V_snprintf( value, sizeof( value ), "[%g %g %g]", tint[0], tint[1], tint[2] );
			kv->SetString( "$color", value );
		}
		kv->SetInt( "$nocull", 1 );
		char name[96];
		V_snprintf( name, sizeof( name ), "dx12/detailshadow_%u_%d", ShadowMapsDX12_MapState().mapGeneration, pass );
		targets[pass]->Init( name, kv );
	}
}

static void DetailUnionBounds( const Vector &mins, const Vector &maxs, Vector &outMins, Vector &outMaxs, bool &valid )
{
	if ( !valid )
	{
		outMins = mins;
		outMaxs = maxs;
		valid = true;
		return;
	}
	VectorMin( outMins, mins, outMins );
	VectorMax( outMaxs, maxs, outMaxs );
}

void CDetailObjectSystem::CacheShadowCasterBounds()
{
	m_bShadowCasterBounds = false;
	m_ShadowBoundsTree.RemoveAll();
	CUtlVector< ShadowBoundsNode_t > entries;
	entries.EnsureCapacity( m_DetailObjects.Count() + m_nFastSpriteBlocks * 4 );
	IMaterial *source = m_DetailSpriteMaterial;
	const bool cardsCast = UsesShadowLitSprites() && !( source->IsTranslucent() && !source->IsAlphaTested() );
	for ( int i = 0; i < m_DetailObjects.Count(); ++i )
	{
		CDetailModel &model = m_DetailObjects[i];
		if ( model.GetType() != DETAIL_PROP_TYPE_MODEL && !cardsCast )
			continue;
		Vector mins, maxs;
		if ( model.GetType() == DETAIL_PROP_TYPE_MODEL )
		{
			if ( model.ShadowOrientationDependent() )
			{
				model.GetRenderBounds( mins, maxs );
				Vector extent( MAX( fabsf( mins.x ), fabsf( maxs.x ) ), MAX( fabsf( mins.y ), fabsf( maxs.y ) ), MAX( fabsf( mins.z ), fabsf( maxs.z ) ) );
				float radius = extent.Length();
				extent.Init( radius, radius, radius );
				mins = model.m_Origin - extent;
				maxs = model.m_Origin + extent;
			}
			else
			{
				model.GetRenderBoundsWorldspace( mins, maxs );
			}
		}
		else
		{
			const DetailPropSpriteDict_t &dict = m_DetailSpriteDict[model.m_SpriteInfo.m_nSpriteIndex];
			float radius = MAX( dict.m_UL.Length(), dict.m_LR.Length() ) * fabsf( model.m_SpriteInfo.m_flScale.GetFloat() );
#ifdef USE_DETAIL_SHAPES
			if ( model.m_pAdvInfo )
				radius += radius * ( 1 + model.m_pAdvInfo->m_flShapeSize ) + cl_detail_max_sway.GetFloat();
#endif
			Vector extent( radius, radius, radius );
			mins = model.m_Origin - extent;
			maxs = model.m_Origin + extent;
		}
		DetailUnionBounds( mins, maxs, m_ShadowCasterMins, m_ShadowCasterMaxs, m_bShadowCasterBounds );
		ShadowBoundsNode_t entry;
		entry.mins = mins;
		entry.maxs = maxs;
		entry.kinds = model.ShadowOrientationDependent() ? 2 : 1;
		entries.AddToTail( entry );
	}
	for ( int i = 0; cardsCast && i < m_nFastSpriteBlocks; ++i )
	{
		// Padded SIMD lanes replicate the first real card in the block; their duplicate bounds do not enlarge the union.
		FastSpriteX4_t &sprite = m_pFastSpriteData[i];
		for ( int sub = 0; sub < 4; ++sub )
		{
			Vector origin( sprite.m_Pos.X( sub ), sprite.m_Pos.Y( sub ), sprite.m_Pos.Z( sub ) );
			float width = SubFloat( sprite.m_HalfWidth, sub ), height = SubFloat( sprite.m_Height, sub );
			float radius = sqrtf( width * width + height * height );
			Vector extent( radius, radius, radius );
			DetailUnionBounds( origin - extent, origin + extent, m_ShadowCasterMins, m_ShadowCasterMaxs, m_bShadowCasterBounds );
			ShadowBoundsNode_t entry;
			entry.mins = origin - extent;
			entry.maxs = origin + extent;
			entry.kinds = 2;
			entries.AddToTail( entry );
		}
	}
	if ( entries.Count() )
	{
		m_ShadowBoundsTree.EnsureCapacity( entries.Count() * 2 - 1 );
		BuildShadowBoundsTree( entries, 0, entries.Count() );
	}
}

bool CDetailObjectSystem::GetShadowCasterBounds( Vector &mins, Vector &maxs )
{
	VPROF_BUDGET( "CDetailObjectSystem::GetShadowCasterBounds", "Shadowmaps" );
	if ( !m_bShadowCasterBounds )
		return false;
	mins = m_ShadowCasterMins;
	maxs = m_ShadowCasterMaxs;
	return true;
}

int CDetailObjectSystem::BuildShadowBoundsTree( CUtlVector< ShadowBoundsNode_t > &entries, int first, int count )
{
	const int index = m_ShadowBoundsTree.AddToTail();
	ShadowBoundsNode_t &node = m_ShadowBoundsTree[index];
	node = entries[first];
	for ( int i = first + 1; i < first + count; ++i )
	{
		VectorMin( node.mins, entries[i].mins, node.mins );
		VectorMax( node.maxs, entries[i].maxs, node.maxs );
		node.kinds |= entries[i].kinds;
	}
	if ( count > 1 )
	{
		Vector extent = node.maxs - node.mins;
		ShadowBoundsCompare_t compare;
		compare.axis = extent.x > extent.y ? 0 : 1;
		if ( extent.z > extent[compare.axis] )
			compare.axis = 2;
		const int half = count / 2;
		std::nth_element( entries.Base() + first, entries.Base() + first + half, entries.Base() + first + count, compare );
		// The tree was reserved for every node: node stays valid across the recursive appends.
		node.left = BuildShadowBoundsTree( entries, first, half );
		node.right = BuildShadowBoundsTree( entries, first + half, count - half );
	}
	return index;
}

bool CDetailObjectSystem::QueryShadowBoundsTree( int index, const ShadowMapInfluenceVolume_t &volume, unsigned char kind ) const
{
	const ShadowBoundsNode_t &node = m_ShadowBoundsTree[index];
	if ( !( node.kinds & kind ) || !ShadowMapScene_VolumeIntersectsBox( volume, node.mins, node.maxs ) )
		return false;
	return node.left < 0 || QueryShadowBoundsTree( node.left, volume, kind ) || QueryShadowBoundsTree( node.right, volume, kind );
}

bool CDetailObjectSystem::HasShadowCasters( const ShadowCasterVolume_t &volume, bool orientationDependent ) const
{
	VPROF_BUDGET( "CDetailObjectSystem::HasShadowCasters", "Shadowmaps" );
	if ( !m_ShadowBoundsTree.Count() )
		return false;
	ShadowMapInfluenceVolume_t influence;
	influence.mins = volume.m_vecMins;
	influence.maxs = volume.m_vecMaxs;
	influence.planeCount = volume.m_nPlaneCount;
	memcpy( influence.planes, volume.m_Planes, sizeof( influence.planes ) );
	return QueryShadowBoundsTree( 0, influence, orientationDependent ? 2 : 1 );
}

void CDetailObjectSystem::DrawShadowCasters( const ShadowCasterVolume_t &volume, const ShadowMapDetailOrientation_t &orientation, bool orientationDependent, ShadowMapDepthFootprint_t *footprint )
{
	VPROF_BUDGET( "CDetailObjectSystem::DrawShadowCasters", "Shadowmaps" );
	m_ShadowReport.m_nLastDrawModels = m_ShadowReport.m_nLastDrawCards = 0;
	if ( orientationDependent )
	{
		for ( int i = 0; i < m_nGpuCasters; ++i )
		{
			const auto &caster = m_GpuCasters[i];
			if ( caster.volumeMins != volume.m_vecMins || caster.volumeMaxs != volume.m_vecMaxs )
				continue;
			if ( footprint )
				footprint->AddBounds( caster.mins, caster.maxs );
			m_pDepthEye->SetVecValue( m_GpuViews[i + 1].eye.Base(), 3 );
			m_pDepthMotion->SetVecValue( m_GpuMotion.Base(), 4 );
			m_pDepthPush->SetVecValue( m_GpuWindow.Base(), 4 );
			m_pDepthField->SetTextureValue( m_PushField[m_nPushIndex] );
			DrawGpuRegion( i + 1, m_GpuDepth );
			break;
		}
	}
	if ( m_bGpuSprites && !m_DetailObjects.Count() )
		return;
	ShadowLeafEnumerator_t *set = NULL;
	for ( ShadowLeafEnumerator_t &entry : m_ShadowLeafSets )
	{
		if ( entry.valid && entry.mins == volume.m_vecMins && entry.maxs == volume.m_vecMaxs )
		{
			set = &entry;
			break;
		}
	}
	if ( !set )
	{
		set = &m_ShadowLeafSets[m_NextShadowLeafSet++ % ARRAYSIZE( m_ShadowLeafSets )];
		set->leaves.RemoveAll();
		set->mins = volume.m_vecMins;
		set->maxs = volume.m_vecMaxs;
		engine->GetBSPTreeQuery()->EnumerateLeavesInBox( set->mins, set->maxs, set, 0 );
		set->valid = true;
	}
	for ( int i = 0; i < set->leaves.Count(); ++i )
		DrawShadowLeaf( set->leaves[i], orientation, orientationDependent, footprint );
}

void CDetailObjectSystem::DrawShadowLeaf( int leaf, const ShadowMapDetailOrientation_t &orientation, bool orientationDependent, ShadowMapDepthFootprint_t *footprint )
{
	int first, count;
	ClientLeafSystem()->GetDetailObjectsInLeaf( leaf, first, count );
	int quads = 0;
	RenderableInstance_t opaque;
	opaque.m_nAlpha = 255;
	for ( int i = first; i < first + count; ++i )
	{
		CDetailModel &model = m_DetailObjects[i];
		if ( model.ShadowOrientationDependent() != orientationDependent )
			continue;
		if ( model.GetType() == DETAIL_PROP_TYPE_MODEL )
		{
			const QAngle savedAngles = model.m_Angles;
			model.ComputeShadowAngles( orientation );
			if ( orientation.m_nShadowSkyRegion >= 0 )
				ShadowMapsDX12_SetShadowCasterSkyClipExempt(
					ShadowMapsDX12_IsSkyClipExemptAtPoint( leaf, model.GetRenderOrigin(), orientation.m_nShadowSkyRegion ) );
			model.DrawModel( STUDIO_RENDER | STUDIO_SHADOWDEPTHTEXTURE, opaque );
			if ( footprint )
			{
				const model_t *renderModel = model.GetModel();
				const int modelType = renderModel ? modelinfo->GetModelType( renderModel ) : mod_bad;
				if ( modelType == mod_studio || modelType == mod_brush )
				{
					Vector mins, maxs;
					model.GetRenderBounds( mins, maxs );
					if ( !mins.IsValid() || !maxs.IsValid() || mins.x > maxs.x || mins.y > maxs.y || mins.z > maxs.z )
					{
						footprint->SetFull( !mins.IsValid() || !maxs.IsValid() ? SHADOWMAP_FOOTPRINT_NONFINITE : SHADOWMAP_FOOTPRINT_INVALID_BOUNDS );
					}
					else
					{
						// Use the draw's temporary orientation, not the restored receiver angles.
						matrix3x4_t modelToWorld;
						AngleMatrix( model.GetRenderAngles(), model.GetRenderOrigin(), modelToWorld );
						Vector worldMins, worldMaxs;
						TransformAABB( modelToWorld, mins, maxs, worldMins, worldMaxs );
						footprint->AddBounds( worldMins, worldMaxs );
					}
				}
				else
				{
					footprint->SetFull( SHADOWMAP_FOOTPRINT_CUSTOM_DRAW );
				}
			}
			model.m_Angles = savedAngles;
			++m_ShadowReport.m_nLastDrawModels;
		}
		else
		{
			quads += model.QuadsToDraw();
		}
	}
	IMaterial *source = m_DetailSpriteMaterial;
	// Non-cutout alpha-blended cards intentionally do not cast.
	if ( !UsesShadowLitSprites() || ( source->IsTranslucent() && !source->IsAlphaTested() ) )
		return;
	CFastDetailLeafSpriteList *data = (CFastDetailLeafSpriteList *)ClientLeafSystem()->GetSubSystemDataInLeaf( leaf, CLSUBSYSTEM_DETAILOBJECTS );
	if ( data && orientationDependent )
		quads += data->m_nNumSprites;
	if ( !quads )
		return;
	CMatRenderContextPtr context( materials );
	context->MatrixMode( MATERIAL_MODEL );
	context->PushMatrix();
	context->LoadIdentity();
	IMesh *mesh = context->GetDynamicMesh( true, NULL, NULL, m_DetailShadowDepthMaterial );
	int maxVerts, maxIndices;
	context->GetMaxToRender( mesh, false, &maxVerts, &maxIndices );
	const int capacity = MIN( maxVerts / 4, maxIndices / 6 );
	if ( capacity < 4 )
		Error( "Runtime shadow maps: detail depth mesh cannot hold a shaped card\n" );
	CMeshBuilder builder;
	int batch = MIN( quads, capacity ), written = 0;
	bool batchSkyExempt = false, batchSkyStateSet = false;
	auto flushBatch = [&]()
	{
		builder.End();
		mesh->Draw();
		quads -= written;
		batch = MIN( quads, capacity );
		written = 0;
		builder.Begin( mesh, MATERIAL_QUADS, batch );
	};
	builder.Begin( mesh, MATERIAL_QUADS, batch );
	for ( int i = first; i < first + count; ++i )
	{
		CDetailModel &model = m_DetailObjects[i];
		if ( model.ShadowOrientationDependent() != orientationDependent || model.GetType() == DETAIL_PROP_TYPE_MODEL )
			continue;
		const int n = model.QuadsToDraw();
		const bool skyExempt = orientation.m_nShadowSkyRegion >= 0 &&
			ShadowMapsDX12_IsSkyClipExemptAtPoint( leaf, model.GetRenderOrigin(), orientation.m_nShadowSkyRegion );
		if ( !batchSkyStateSet || ( skyExempt != batchSkyExempt && written ) )
		{
			if ( batchSkyStateSet && written )
				flushBatch();
			batchSkyExempt = skyExempt;
			batchSkyStateSet = true;
			if ( orientation.m_nShadowSkyRegion >= 0 )
				ShadowMapsDX12_SetShadowCasterSkyClipExempt( skyExempt );
		}
		if ( written + n > batch )
			flushBatch();
		QAngle savedAngles = model.m_Angles;
		model.ComputeShadowAngles( orientation );
		model.DrawSprite( builder, 255, true, footprint );
		model.m_Angles = savedAngles;
		written += n;
		m_ShadowReport.m_nLastDrawCards += n;
	}
	for ( int i = 0; orientationDependent && data && i < data->m_nNumSprites; ++i )
	{
		FastSpriteX4_t &sprite = data->m_pSprites[i >> 2];
		const int sub = i & 3;
		Vector origin( sprite.m_Pos.X( sub ), sprite.m_Pos.Y( sub ), sprite.m_Pos.Z( sub ) );
		const bool skyExempt = orientation.m_nShadowSkyRegion >= 0 &&
			ShadowMapsDX12_IsSkyClipExemptAtPoint( leaf, origin, orientation.m_nShadowSkyRegion );
		if ( !batchSkyStateSet || ( skyExempt != batchSkyExempt && written ) )
		{
			if ( batchSkyStateSet && written )
				flushBatch();
			batchSkyExempt = skyExempt;
			batchSkyStateSet = true;
			if ( orientation.m_nShadowSkyRegion >= 0 )
				ShadowMapsDX12_SetShadowCasterSkyClipExempt( skyExempt );
		}
		if ( written == batch )
			flushBatch();
		Vector direction = origin - orientation.m_vecViewOrigin;
		Vector right( -direction.y, direction.x, 0 );
		if ( VectorNormalize( right ) < 1.0e-4f )
		{
			right = orientation.m_vecViewRight;
			right.z = 0;
			VectorNormalize( right );
		}
		right *= SubFloat( sprite.m_HalfWidth, sub );
		Vector height( 0, 0, SubFloat( sprite.m_Height, sub ) );
		Vector vertices[4] = { origin + right, origin + right - height, origin - right - height, origin - right };
		DetailPropSpriteDict_t &dict = *sprite.m_pSpriteDefs[sub];
		Vector2D uv[4] = { dict.m_TexLR, Vector2D( dict.m_TexLR.x, dict.m_TexUL.y ), dict.m_TexUL, Vector2D( dict.m_TexUL.x, dict.m_TexLR.y ) };
		for ( int v = 0; v < 4; ++v )
		{
			builder.Position3fv( vertices[v].Base() );
			builder.Color4ub( 255, 255, 255, 255 );
			builder.TexCoord2fv( 0, uv[v].Base() );
			DetailShadowTexCoords( builder, sprite.m_LightingOrigins[sub], sprite.m_LightingNormals[sub] );
			builder.AdvanceVertex();
		}
		if ( footprint )
			footprint->AddQuad( vertices );
		++written;
		++m_ShadowReport.m_nLastDrawCards;
	}
	builder.End();
	mesh->Draw();
	context->PopMatrix();
}
