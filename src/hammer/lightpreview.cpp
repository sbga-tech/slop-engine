//===== Copyright (c) Valve Corporation. All Rights Reserved. ======
//
// Purpose: The lit 3D view, see lightpreview.h.
//
//==================================================================
#include "stdafx.h"
#include "lightpreview.h"
#include "camera.h"
#include "hammer.h"
#include "ieditortexture.h"
#include "istudiorender.h"
#include "light_cull_dx12.h"
#include "light_overrides.h"
#include "map_light.h"
#include "mapdisp.h"
#include "mapentity.h"
#include "mapinstance.h"
#include "mapdoc.h"
#include "mapsolid.h"
#include "mapstudiomodel.h"
#include "mapview.h"
#include "mapworld.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "../materialsystem/mod_impl/imatcaster_dx12.h"
#include "../materialsystem/mod_impl/imatgpu_dx12.h"
#include "shadowmap_scene.h"
#include "shadowmaps_csm_dx12.h"
#include "tier1/interface.h"
#include "tier1/KeyValues.h"
#include "worldsize.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

namespace
{
// Hammer has one permanent lighting map: it owns no lights, every view brings its own.
const uint32 kMapGeneration = 1;

// The in-game defaults (shadowmaps_dx12.cpp, High).
const int kLocalAtlasSize = DX12_SHADOW_STATIC_ATLAS_SIZE;
const int kSunSize = 4096, kCascadeSize = 2048;
const float kLocalNear = 16.0f;
const float kSunAngle = 0.27f;
const int kGuard = 2 * DX12_SHADOW_GUARD_TEXELS;

struct PreviewLight_t
{
	DeferredLight_t light;
	dworldlight_t world;
	DX12LightingSelectedLight selected;
	ShadowMapInfluenceVolume_t influence;
	int nFirstSlot;		// into s_Slots; -1 casts no shadow
	bool baked;			// no highlight: the game has this light in the lightmap
};

// Brush and displacement triangles of one depth material, in the space of the map being edited.
struct CasterBatch_t
{
	IMaterial *pDepthMaterial;
	IMesh *pMesh;
};

struct CasterModel_t
{
	CMapStudioModel *pModel;
	matrix3x4_t toWorld;	// of the instance the model is placed in
	Vector vecMins, vecMaxs;
	bool bNoShadow;			// disableshadows: a light's own fixture lets that light through
};

struct CasterVertex_t
{
	Vector vecPosition;
	Vector2D vecTexCoord;
};

struct Chart_t
{
	VMatrix view, projection, clip;
};

IShaderAPIDX12LightingV2 *s_pLighting;
bool s_bMapReady;
uint32 s_nViewGeneration;

// Everything below follows the map, not the camera: gathered again after an edit.
bool s_bDirty = true;
CMapWorld *s_pWorld;
CUtlVector<PreviewLight_t> s_Lights;
CUtlVector<CasterBatch_t> s_Batches;
CUtlVector<CasterModel_t> s_Models;
Vector s_vecCasterMins, s_vecCasterMaxs;
CUtlVector<DX12ShadowSlotV1> s_Slots;		// one per chart in the local atlas, as it was last drawn
CUtlVector<DX12ShadowSlotV1> s_PlacedSlots;	// the same for the lights as they are now
CUtlVector<Chart_t> s_LocalCharts;			// parallel to s_PlacedSlots
CUtlVector<const PreviewLight_t *> s_ChartLights;	// parallel to s_PlacedSlots
Chart_t s_SunChart;							// the static sun chart as it was last drawn
float s_SunDepthRecord[4];
bool s_bSunChartDrawn;
int s_nChartPasses;							// draws of all the map's charts still owed, see DrawMapCharts
int s_nNextChart;							// where the current pass is: an index into s_Slots, then the sun's chart
double s_flChartsDue;						// when it may go on
bool s_bChartsUnusable;						// the charts belong to other lights: finish a pass before showing them

CUtlMap<IMaterial *, IMaterial *, int> s_DepthMaterials( DefLessFunc( IMaterial * ) );	// NULL key: opaque
ITexture *s_pLocalAtlas, *s_pStaticSun, *s_pCascades;

int s_nSuns;								// light_environments seen by GatherLights
Vector s_vecSun;							// where the one that counts is

// The engine's sky box (gl_warp.cpp): 1 = s, 2 = t, 3 = distance, for each world axis.
const struct SkySide_t
{
	const char *pszSuffix;
	int axes[3];
} s_SkySides[6] =
{
	{ "rt", { 3, -1, 2 } },
	{ "lf", { -3, 1, 2 } },
	{ "bk", { 1, 3, 2 } },
	{ "ft", { -1, -3, 2 } },
	{ "up", { -2, -1, 3 } },
	{ "dn", { 2, -1, -3 } },
};
char s_szSky[MAX_PATH];
IMaterial *s_pSky[6];						// all set, or none
IMatCasterDX12 *s_pCasterDraw;
IMaterialSystemDX12 *s_pPassMaterials;

bool MapReady()
{
	if ( s_bMapReady )
		return true;
	if ( !s_pLighting )
	{
		CreateInterfaceFn factory = Sys_GetFactory( "shaderapidx12" );
		s_pLighting = factory ? static_cast<IShaderAPIDX12LightingV2 *>( factory( SHADERAPIDX12_LIGHTING_INTERFACE_VERSION, NULL ) ) : NULL;
		if ( !s_pLighting )
			return false;
	}
	s_pCasterDraw = static_cast<IMatCasterDX12 *>( materials->QueryInterface( MATCASTER_DX12_INTERFACE_VERSION ) );
	s_pPassMaterials = static_cast<IMaterialSystemDX12 *>( materials->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
	if ( !s_pCasterDraw || !s_pPassMaterials )
		return false;

	DX12LightingMapDescV2 map = {};
	map.mapGeneration = kMapGeneration;
	map.mode = SHADOWMAP_MODE_HDR;
	map.shaderAbi = DX12_LIGHTING_SHADER_ABI;
	map.sunLightIndex = -1;
	for ( int i = 0; i < 3; ++i )
	{
		map.worldMins[i] = MIN_COORD_INTEGER;
		map.worldMaxs[i] = MAX_COORD_INTEGER;
	}
	s_pLighting->PrepareMap( map );
	char error[256];
	s_bMapReady = s_pLighting->GetStatus( kMapGeneration, 0, error, sizeof( error ) ) == DX12_LIGHTING_STATUS_READY;
	if ( !s_bMapReady )
	{
		static bool s_bWarned;
		if ( !s_bWarned )
			Warning( "Lighting preview unavailable: %s\n", error );
		s_bWarned = true;
	}
	return s_bMapReady;
}

const Vector *FindTarget( CMapWorld *pWorld, const char *pszName, Vector &vecOrigin )
{
	if ( !pszName || !*pszName )
		return NULL;
	FOR_EACH_OBJ( *pWorld->EntityList_GetList(), i )
	{
		CMapEntity *pEntity = pWorld->EntityList_GetEntity( i );
		const char *pszTargetName = pEntity->GetKeyValue( "targetname" );
		if ( pszTargetName && !V_stricmp( pszTargetName, pszName ) )
		{
			pEntity->GetOrigin( vecOrigin );
			return &vecOrigin;
		}
	}
	return NULL;
}

// The lights of a map and of the instances placed in it, in the space of the map being edited. VBSP appends the entities
// of instances to the map's own, and the bake uses the first light_environment only.
void GatherLights( CMapWorld *pWorld, const matrix3x4_t &toWorld )
{
	CUtlVector<CMapInstance *> instances;
	FOR_EACH_OBJ( *pWorld->EntityList_GetList(), i )
	{
		CMapEntity *pEntity = pWorld->EntityList_GetEntity( i );
		if ( !pEntity->IsVisible() )
			continue;

		Vector vecOrigin;
		pEntity->GetOrigin( vecOrigin );
		if ( CMapInstance *pInstance = pEntity->GetChildOfType( ( CMapInstance * )NULL ) )
		{
			if ( pInstance->GetInstancedMap() && pInstance->IsInstanceVisible() )
				instances.AddToTail( pInstance );
			continue;
		}

		const char *pszClass = pEntity->GetClassName();
		if ( !pszClass || !LightOverrides::IsLight( pszClass ) || LightOverrides::IsBeam( pszClass ) )
			continue;
		if ( !V_stricmp( pszClass, "light_environment" ) )
		{
			if ( s_nSuns++ )
				continue;
			VectorTransform( vecOrigin, toWorld, s_vecSun );
		}

		KeyValues::AutoDelete keys( "light" );
		for ( int k = pEntity->GetFirstKeyValue(); k != pEntity->GetInvalidKeyValue(); k = pEntity->GetNextKeyValue( k ) )
			keys->SetString( pEntity->GetKey( k ), pEntity->GetKeyValue( k ) );
		keys->SetString( "origin", CFmtStr( "%f %f %f", vecOrigin.x, vecOrigin.y, vecOrigin.z ) );

		MapLight::Source source;
		MapLight::Init( source, s_Lights.Count(), pszClass );
		Vector vecTarget;
		MapLight::ReadEntity( keys, FindTarget( pWorld, keys->GetString( "target" ), vecTarget ), source );

		EditorLight_t light = source.original;
		VectorTransform( source.original.origin, toWorld, light.origin );
		Vector vecForward, vecWorldForward;
		AngleVectors( source.original.angles, &vecForward );
		VectorRotate( vecForward, toWorld, vecWorldForward );
		VectorAngles( vecWorldForward, light.angles );

		PreviewLight_t &preview = s_Lights[ s_Lights.AddToTail() ];
		MapLight::ToRuntime( light, source, preview.light );
		preview.nFirstSlot = -1;
		// vrad_restir's rule (SelectShadowLight). Which directional light is not baked depends on the others, see Begin.
		const Vector &vecAttn = preview.light.attenuation;
		preview.baked = vecAttn.x < 0.0f || vecAttn.y < 0.0f || vecAttn.z < 0.0f ||
			( !keys->GetInt( "_shadowmap", light.IsSpot() ) && !keys->GetInt( "style" ) );
		if ( !preview.light.directional )
			MapLight::WriteRecords( preview.light, preview.world, preview.selected );
	}

	FOR_EACH_VEC( instances, i )
	{
		QAngle angles;
		Vector vecOrigin;
		instances[i]->GetAngles( angles );
		instances[i]->GetOrigin( vecOrigin );
		matrix3x4_t local, instanceToWorld;
		AngleMatrix( angles, vecOrigin, local );
		ConcatTransforms( toWorld, local, instanceToWorld );
		GatherLights( instances[i]->GetInstancedMap()->GetMapWorld(), instanceToWorld );
	}
}

IMaterial *DepthMaterial( IMaterial *pSource )
{
	IMaterial *pKey = pSource->IsAlphaTested() ? pSource : NULL;
	int index = s_DepthMaterials.Find( pKey );
	if ( index != s_DepthMaterials.InvalidIndex() )
		return s_DepthMaterials[index];

	KeyValues *pParams = new KeyValues( "DepthWrite" );
	pParams->SetInt( "$no_fullbright", 1 );
	pParams->SetInt( "$nocull", 1 );
	if ( pKey )
	{
		bool bFound;
		IMaterialVar *pTexture = pSource->FindVar( "$basetexture", &bFound, false );
		if ( bFound && pTexture->IsDefined() )
		{
			pParams->SetInt( "$alphatest", 1 );
			pParams->SetString( "$basetexture", pTexture->GetStringValue() );
			IMaterialVar *pReference = pSource->FindVar( "$alphatestreference", &bFound, false );
			if ( bFound && pReference->GetFloatValue() > 0.0f )
				pParams->SetFloat( "$alphatestreference", pReference->GetFloatValue() );
		}
	}
	IMaterial *pMaterial = materials->CreateMaterial( CFmtStr( "__HammerDepth_%d", s_DepthMaterials.Count() ), pParams );
	s_DepthMaterials.Insert( pKey, pMaterial );
	return pMaterial;
}

typedef CUtlMap<IMaterial *, CUtlVector<CasterVertex_t> *, int> CasterTriangles_t;

void AddCasterVertex( CUtlVector<CasterVertex_t> &triangles, const matrix3x4_t &toWorld, const Vector &vecPosition, const Vector2D &vecTexCoord )
{
	CasterVertex_t &vertex = triangles[ triangles.AddToTail() ];
	VectorTransform( vecPosition, toWorld, vertex.vecPosition );
	vertex.vecTexCoord = vecTexCoord;
	AddPointToBounds( vertex.vecPosition, s_vecCasterMins, s_vecCasterMaxs );
}

void GatherSolid( CMapSolid *pSolid, const matrix3x4_t &toWorld, CasterTriangles_t &casters )
{
	// The compiled map keeps only the displaced faces of a displacement brush.
	const bool bHasDisp = pSolid->HasDisp();
	for ( int i = 0; i < pSolid->GetFaceCount(); ++i )
	{
		CMapFace *pFace = pSolid->GetFace( i );
		if ( bHasDisp && !pFace->HasDisp() )
			continue;
		if ( !pFace->DrawsInLightPreview() || pFace->IsSky() || !pFace->GetTexture() )
			continue;
		IMaterial *pMaterial = pFace->GetTexture()->GetMaterial();
		if ( !pMaterial || ( pMaterial->IsTranslucent() && !pMaterial->IsAlphaTested() ) )
			continue;

		IMaterial *pDepth = DepthMaterial( pMaterial );
		int index = casters.Find( pDepth );
		if ( index == casters.InvalidIndex() )
			index = casters.Insert( pDepth, new CUtlVector<CasterVertex_t> );
		CUtlVector<CasterVertex_t> &triangles = *casters[index];

		if ( pFace->HasDisp() )
		{
			CCoreDispInfo *pDisp = EditDispMgr()->GetDisp( pFace->GetDisp() )->GetCoreDispInfo();
			const CoreDispVert_t *pVerts = pDisp->GetDispVertList();
			const unsigned short *pIndices = pDisp->GetRenderIndexList();
			for ( int k = 0; k < pDisp->GetRenderIndexCount(); ++k )
				AddCasterVertex( triangles, toWorld, pVerts[pIndices[k]].m_Vert, pVerts[pIndices[k]].m_TexCoord );
			continue;
		}
		for ( int k = 2; k < pFace->GetPointCount(); ++k )
		{
			const int corners[3] = { 0, k - 1, k };
			for ( int c = 0; c < 3; ++c )
			{
				Vector vecPoint;
				Vector2D vecTexCoord;
				pFace->GetPoint( vecPoint, corners[c] );
				pFace->GetTexCoord( vecTexCoord, corners[c] );
				AddCasterVertex( triangles, toWorld, vecPoint, vecTexCoord );
			}
		}
	}
}

void GatherCasters( CMapClass *pObject, const matrix3x4_t &toWorld, bool bNoShadow, CasterTriangles_t &casters )
{
	if ( !pObject->IsVisible() )
		return;

	if ( pObject->IsMapClass( MAPCLASS_TYPE( CMapEntity ) ) )
	{
		const char *pszValue = static_cast<CMapEntity *>( pObject )->GetKeyValue( "disableshadows" );
		bNoShadow = pszValue && atoi( pszValue ) != 0;
	}
	else if ( pObject->IsMapClass( MAPCLASS_TYPE( CMapSolid ) ) )
	{
		GatherSolid( static_cast<CMapSolid *>( pObject ), toWorld, casters );
	}
	else if ( pObject->IsMapClass( MAPCLASS_TYPE( CMapStudioModel ) ) )
	{
		CMapStudioModel *pModel = static_cast<CMapStudioModel *>( pObject );
		const char *pszName = pModel->GetModelName();
		// Editor helpers (light bulbs, player starts) are not in the game.
		if ( pszName && !V_stristr( pszName, "models/editor" ) && !V_stristr( pszName, "models\\editor" ) )
		{
			CasterModel_t &caster = s_Models[ s_Models.AddToTail() ];
			caster.pModel = pModel;
			caster.toWorld = toWorld;
			caster.bNoShadow = bNoShadow;
			Vector vecMins, vecMaxs;
			pModel->GetCullBox( vecMins, vecMaxs );
			TransformAABB( toWorld, vecMins, vecMaxs, caster.vecMins, caster.vecMaxs );
			AddPointToBounds( caster.vecMins, s_vecCasterMins, s_vecCasterMaxs );
			AddPointToBounds( caster.vecMaxs, s_vecCasterMins, s_vecCasterMaxs );
		}
	}
	else if ( pObject->IsMapClass( MAPCLASS_TYPE( CMapInstance ) ) )
	{
		CMapInstance *pInstance = static_cast<CMapInstance *>( pObject );
		if ( pInstance->GetInstancedMap() && pInstance->IsInstanceVisible() )
		{
			QAngle angles;
			Vector vecOrigin;
			pInstance->GetAngles( angles );
			pInstance->GetOrigin( vecOrigin );
			matrix3x4_t local, instanceToWorld;
			AngleMatrix( angles, vecOrigin, local );
			ConcatTransforms( toWorld, local, instanceToWorld );
			GatherCasters( pInstance->GetInstancedMap()->GetMapWorld(), instanceToWorld, false, casters );
		}
	}

	const CMapObjectList *pChildren = pObject->GetChildren();
	FOR_EACH_OBJ( *pChildren, pos )
		GatherCasters( (CUtlReference< CMapClass >)pChildren->Element( pos ), toWorld, bNoShadow, casters );
}

void ReleaseCasters()
{
	CMatRenderContextPtr pRenderContext( materials );
	FOR_EACH_VEC( s_Batches, i )
		pRenderContext->DestroyStaticMesh( s_Batches[i].pMesh );
	s_Batches.RemoveAll();
	s_Models.RemoveAll();
}

void BuildBatches( CasterTriangles_t &casters )
{
	CMatRenderContextPtr pRenderContext( materials );
	const int kMaxVertices = 65535 / 3 * 3;	// 16-bit indices
	FOR_EACH_MAP_FAST( casters, i )
	{
		const CUtlVector<CasterVertex_t> &triangles = *casters[i];
		for ( int nFirst = 0; nFirst < triangles.Count(); nFirst += kMaxVertices )
		{
			const int nVertices = MIN( triangles.Count() - nFirst, kMaxVertices );
			CasterBatch_t &batch = s_Batches[ s_Batches.AddToTail() ];
			batch.pDepthMaterial = casters.Key( i );
			batch.pMesh = pRenderContext->CreateStaticMesh( batch.pDepthMaterial->GetVertexFormat() & ~VERTEX_FORMAT_COMPRESSED,
				TEXTURE_GROUP_STATIC_VERTEX_BUFFER_WORLD, batch.pDepthMaterial );
			CMeshBuilder meshBuilder;
			meshBuilder.Begin( batch.pMesh, MATERIAL_TRIANGLES, nVertices / 3 );
			for ( int v = 0; v < nVertices; ++v )
			{
				const CasterVertex_t &vertex = triangles[nFirst + v];
				meshBuilder.Position3fv( vertex.vecPosition.Base() );
				meshBuilder.TexCoord2fv( 0, vertex.vecTexCoord.Base() );
				meshBuilder.AdvanceVertex();
				meshBuilder.FastIndex( v );
			}
			meshBuilder.End();
		}
		delete casters[i];
	}
}

// Places a chart for every face of every light that casts shadows. The cell size drops until they all fit.
void PlaceLocalCharts()
{
	s_PlacedSlots.RemoveAll();
	s_LocalCharts.RemoveAll();
	s_ChartLights.RemoveAll();
	int nFaces = 0;
	FOR_EACH_VEC( s_Lights, i )
	{
		PreviewLight_t &preview = s_Lights[i];
		if ( preview.light.directional )
			continue;
		ShadowMapScene_LocalInfluence( preview.world, s_vecCasterMins, s_vecCasterMaxs, preview.influence );
		if ( preview.light.shadow )
			nFaces += preview.influence.cube ? 6 : 1;
	}
	int nCell = 1024;
	while ( nCell > DX12_SHADOW_STATIC_SLOT_MIN && Square( kLocalAtlasSize / nCell ) < nFaces )
		nCell /= 2;
	const int nSide = kLocalAtlasSize / nCell;

	FOR_EACH_VEC( s_Lights, i )
	{
		PreviewLight_t &preview = s_Lights[i];
		if ( preview.light.directional || !preview.light.shadow )
			continue;
		const int nCharts = preview.influence.cube ? 6 : 1;
		if ( s_PlacedSlots.Count() + nCharts > nSide * nSide )
			break;
		// The range of the client's LocalShadowRange.
		float flFar = MIN( preview.influence.zFar, preview.light.radius );
		if ( preview.selected.endFade > preview.selected.startFade )
			flFar = MIN( flFar, preview.selected.endFade );
		flFar = MAX( flFar, preview.influence.zNear + 1.0f );
		const float flNear = MIN( kLocalNear, MAX( preview.influence.zNear, flFar * 0.5f ) );

		preview.nFirstSlot = s_PlacedSlots.Count();
		for ( int nFace = 0; nFace < nCharts; ++nFace )
		{
			const int nSlot = s_PlacedSlots.AddToTail();
			Chart_t &chart = s_LocalCharts[ s_LocalCharts.AddToTail() ];
			s_ChartLights.AddToTail( &preview );
			float flRenderedTan;
			ShadowMapScene_LocalFaceMatrices( preview.world, nFace, flNear, flFar, nCell, nCell - kGuard,
				chart.view, chart.projection, chart.clip, flRenderedTan );
			DX12ShadowSlotV1 &slot = s_PlacedSlots[nSlot];
			memset( &slot, 0, sizeof( slot ) );
			memcpy( slot.worldToClip, chart.clip.Base(), sizeof( slot.worldToClip ) );
			slot.rect[0] = ( nSlot % nSide ) * nCell;
			slot.rect[1] = ( nSlot / nSide ) * nCell;
			slot.rect[2] = nCell;
			slot.depthNear = flNear;
			slot.depthFar = flFar;
			slot.planeToTexel = nCell / ( 2.0f * flRenderedTan );
			slot.weight = 1.0f;
		}
	}
}

void ReleaseSky()
{
	for ( IMaterial *&pMaterial : s_pSky )
	{
		if ( pMaterial )
			pMaterial->DecrementReferenceCount();
		pMaterial = NULL;
	}
}

void LoadSky( const char *pszName )
{
	if ( !pszName )
		pszName = "";
	if ( !V_stricmp( pszName, s_szSky ) )
		return;
	ReleaseSky();
	V_strncpy( s_szSky, pszName, sizeof( s_szSky ) );
	if ( !*pszName )
		return;
	for ( int i = 0; i < ARRAYSIZE( s_pSky ); ++i )
	{
		IMaterial *pMaterial = materials->FindMaterial( CFmtStr( "skybox/%s%s", pszName, s_SkySides[i].pszSuffix ), TEXTURE_GROUP_SKYBOX );
		if ( IsErrorMaterial( pMaterial ) )
		{
			ReleaseSky();
			Warning( "Lighting preview: sky \"%s\" (worldspawn's skyname) is missing.\n", pszName );
			return;
		}
		pMaterial->IncrementReferenceCount();
		s_pSky[i] = pMaterial;
	}
}

// Fills the view: the map is drawn over it, except for its sky faces.
void DrawSky( CCamera *pCamera )
{
	Vector vecEye;
	pCamera->GetViewPoint( vecEye );
	const float flSize = pCamera->GetFarClip() * 0.57735f;	// the corners stay inside the far plane
	CMatRenderContextPtr pRenderContext( materials );
	for ( int i = 0; i < ARRAYSIZE( s_pSky ); ++i )
	{
		pRenderContext->Bind( s_pSky[i] );
		CMeshBuilder meshBuilder;
		IMesh *pMesh = pRenderContext->GetDynamicMesh();
		meshBuilder.Begin( pMesh, MATERIAL_QUADS, 1 );
		for ( int k = 0; k < 4; ++k )
		{
			const float s = k & 2 ? 1.0f : -1.0f, t = k == 1 || k == 2 ? 1.0f : -1.0f;
			const float sides[3] = { s * flSize, t * flSize, flSize };
			Vector vecCorner = vecEye;
			for ( int a = 0; a < 3; ++a )
			{
				const int nAxis = s_SkySides[i].axes[a];
				vecCorner[a] += nAxis < 0 ? -sides[-nAxis - 1] : sides[nAxis - 1];
			}
			meshBuilder.Position3fv( vecCorner.Base() );
			meshBuilder.TexCoord2f( 0, ( s + 1.0f ) * 0.5f, ( 1.0f - t ) * 0.5f );
			meshBuilder.AdvanceVertex();
		}
		meshBuilder.End();
		pMesh->Draw();
	}
}

void UpdateMap( CMapWorld *pWorld )
{
	if ( !s_bDirty && pWorld == s_pWorld )
		return;
	const bool bNewWorld = pWorld != s_pWorld;
	s_bDirty = false;
	s_pWorld = pWorld;

	matrix3x4_t identity;
	SetIdentityMatrix( identity );
	LoadSky( pWorld->GetKeyValue( "skyname" ) );

	s_Lights.RemoveAll();
	const int nWarnedSuns = s_nSuns;
	s_nSuns = 0;
	GatherLights( pWorld, identity );
	if ( s_nSuns > 1 && s_nSuns != nWarnedSuns )
		Warning( "The map has %d light_environments. Only the first one, at %.0f %.0f %.0f, lights it: delete the others.\n",
			s_nSuns, s_vecSun.x, s_vecSun.y, s_vecSun.z );

	ReleaseCasters();
	ClearBounds( s_vecCasterMins, s_vecCasterMaxs );
	CasterTriangles_t casters( DefLessFunc( IMaterial * ) );
	GatherCasters( pWorld, identity, false, casters );
	BuildBatches( casters );
	if ( s_vecCasterMins.x > s_vecCasterMaxs.x )
		s_vecCasterMins = s_vecCasterMaxs = vec3_origin;
	PlaceLocalCharts();

	// Drawing every chart of a large map takes far longer than a frame. The old ones serve until the edits pause.
	const float kEditPause = 0.25f;
	s_nChartPasses = 3;
	s_nNextChart = 0;
	s_bChartsUnusable |= bNewWorld || s_Slots.Count() != s_PlacedSlots.Count() ||
		( s_Slots.Count() && s_Slots[0].rect[2] != s_PlacedSlots[0].rect[2] );
	if ( s_bChartsUnusable )
		s_Slots.CopyArray( s_PlacedSlots.Base(), s_PlacedSlots.Count() );
	s_flChartsDue = Plat_FloatTime() + ( s_bChartsUnusable ? 0.0f : kEditPause );
}

ITexture *DepthTarget( ITexture *&pTarget, const char *pszName, int nSize )
{
	if ( !pTarget )
	{
		pTarget = materials->CreateNamedRenderTargetTextureEx( pszName, nSize, nSize, RT_SIZE_LITERAL,
			IMAGE_FORMAT_R32F, MATERIAL_RT_DEPTH_ONLY, 0, 0 );
		if ( pTarget )
			pTarget->AddRef();
	}
	return pTarget;
}

// The emitter housing rule of the client's ShadowCasterHousesLight.
bool HousesLight( const CasterModel_t &caster, const Vector &vecEmitter )
{
	const float kMargin = 8.0f, kMaxExtent = 64.0f;
	if ( !caster.bNoShadow )
		return false;
	for ( int a = 0; a < 3; ++a )
		if ( caster.vecMaxs[a] - caster.vecMins[a] > kMaxExtent ||
			vecEmitter[a] < caster.vecMins[a] - kMargin || vecEmitter[a] > caster.vecMaxs[a] + kMargin )
			return false;
	return true;
}

// False when the box lies wholly outside one clip plane of the chart.
bool ChartSeesBox( const VMatrix &clip, const Vector &vecMins, const Vector &vecMaxs )
{
	int nOutside[6] = {};
	for ( int i = 0; i < 8; ++i )
	{
		const Vector v( i & 1 ? vecMaxs.x : vecMins.x, i & 2 ? vecMaxs.y : vecMins.y, i & 4 ? vecMaxs.z : vecMins.z );
		float c[4];
		for ( int r = 0; r < 4; ++r )
			c[r] = clip[r][0] * v.x + clip[r][1] * v.y + clip[r][2] * v.z + clip[r][3];
		nOutside[0] += c[0] < -c[3];
		nOutside[1] += c[0] > c[3];
		nOutside[2] += c[1] < -c[3];
		nOutside[3] += c[1] > c[3];
		nOutside[4] += c[2] < 0.0f;
		nOutside[5] += c[2] > c[3];
	}
	for ( int i = 0; i < 6; ++i )
		if ( nOutside[i] == 8 )
			return false;
	return true;
}

void DrawChart( ITexture *pTarget, int x, int y, int nSize, const Chart_t &chart, const Vector *pvecEmitter )
{
	CMatRenderContextPtr pRenderContext( materials );
	IMatRenderContextDX12 *pNative = s_pPassMaterials->QueryRenderContext( pRenderContext, MATRENDERCONTEXT_DX12_INTERFACE_VERSION );
	const RenderPassStateDX12 savedPass = pNative->GetPassState();

	pRenderContext->PushRenderTargetAndViewport( pTarget, pTarget, x, y, nSize, nSize );
	pNative->SetPassState( { RenderPassDX12::DepthOnly, RenderViewDX12::Main, 0 } );
	pNative->ClearDepthRect( { x, y, nSize, nSize }, 1.0f );
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PushMatrix();
	pRenderContext->LoadMatrix( chart.projection );
	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PushMatrix();
	pRenderContext->LoadMatrix( chart.view );
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PushMatrix();
	pRenderContext->LoadIdentity();
	s_pCasterDraw->BeginCasterDepth( NULL, x, y, 0.0f );

	FOR_EACH_VEC( s_Batches, i )
	{
		pRenderContext->Bind( s_Batches[i].pDepthMaterial );
		s_Batches[i].pMesh->Draw();
	}

	// A 2D view leaves its wireframe configuration behind, which skins every vertex on the CPU.
	StudioRenderConfig_t savedConfig;
	g_pStudioRender->GetCurrentConfig( savedConfig );
	StudioRenderConfig_t config = savedConfig;
	config.bSoftwareSkin = config.bWireframe = false;
	g_pStudioRender->UpdateConfig( config );

	g_pStudioRender->ForcedMaterialOverride( NULL, OVERRIDE_DEPTH_WRITE );
	s_pCasterDraw->BeginCasterBatch();
	FOR_EACH_VEC( s_Models, i )
	{
		const CasterModel_t &caster = s_Models[i];
		if ( ChartSeesBox( chart.clip, caster.vecMins, caster.vecMaxs ) && !( pvecEmitter && HousesLight( caster, *pvecEmitter ) ) )
			caster.pModel->DrawDepth( caster.toWorld );
	}
	s_pCasterDraw->EndCasterBatch();
	g_pStudioRender->ForcedMaterialOverride( NULL );
	g_pStudioRender->UpdateConfig( savedConfig );

	s_pCasterDraw->EndCasterDepth();
	pRenderContext->MatrixMode( MATERIAL_MODEL );
	pRenderContext->PopMatrix();
	pRenderContext->MatrixMode( MATERIAL_VIEW );
	pRenderContext->PopMatrix();
	pRenderContext->MatrixMode( MATERIAL_PROJECTION );
	pRenderContext->PopMatrix();
	pNative->SetPassState( savedPass );
	pRenderContext->PopRenderTargetAndViewport();
}

// The charts that do not follow the camera, as many as fit in this frame. Cutout casters need their streamed textures, so
// after an edit all charts are drawn more than once, until the renderer has caught up. Returns whether the sun's is next.
bool DrawMapCharts( bool bComplete )
{
	const double flNow = Plat_FloatTime();
	bComplete |= s_bChartsUnusable;
	if ( !s_nChartPasses || ( !bComplete && flNow < s_flChartsDue ) )
		return false;

	const double kFrameShare = 0.015;
	while ( bComplete || Plat_FloatTime() - flNow < kFrameShare )
	{
		if ( s_nNextChart == s_Slots.Count() )
		{
			s_nNextChart = 0;
			s_bChartsUnusable = false;
			if ( !CMapView::RendererIsSettling() )
				--s_nChartPasses;
			return true;
		}
		const int i = s_nNextChart++;
		s_Slots[i] = s_PlacedSlots[i];
		if ( s_pLocalAtlas )
			DrawChart( s_pLocalAtlas, s_Slots[i].rect[0], s_Slots[i].rect[1], s_Slots[i].rect[2], s_LocalCharts[i],
				&s_ChartLights[i]->light.origin );
	}
	return false;
}

void BuildSunShadows( const DX12LightCullView &view, CCamera *pCamera, bool bDrawStatic, const Vector &vecTravel,
	const Vector &vecBasisX, const Vector &vecBasisY, DX12LightingViewPacketV2 &packet )
{
	DX12LightingViewConstantsV1 &constants = packet.constants;
	constants.cSunRadiance[3] = tanf( DEG2RAD( kSunAngle ) );

	// The whole map in one chart, for everything past the cascades.
	const Vector vecCenter = ( s_vecCasterMins + s_vecCasterMaxs ) * 0.5f;
	float flRadius = 1.0f, flLo = FLT_MAX, flHi = -FLT_MAX;
	for ( int i = 0; i < 8; ++i )
	{
		const Vector vecCorner( i & 1 ? s_vecCasterMaxs.x : s_vecCasterMins.x, i & 2 ? s_vecCasterMaxs.y : s_vecCasterMins.y,
			i & 4 ? s_vecCasterMaxs.z : s_vecCasterMins.z );
		const Vector vecOffset = vecCorner - vecCenter;
		flRadius = MAX( flRadius, MAX( fabsf( DotProduct( vecOffset, vecBasisX ) ), fabsf( DotProduct( vecOffset, vecBasisY ) ) ) );
		flLo = MIN( flLo, DotProduct( vecCorner, vecTravel ) );
		flHi = MAX( flHi, DotProduct( vecCorner, vecTravel ) );
	}
	Chart_t chart;
	if ( DepthTarget( s_pStaticSun, "_rt_hammer_sun", kSunSize ) )
	{
		if ( bDrawStatic || !s_bSunChartDrawn )
		{
			ShadowMapScene_SunChart( flLo, flHi, vecCenter, flRadius, vecTravel, vecBasisX, vecBasisY, kSunSize, kSunSize - kGuard,
				s_SunChart.view, s_SunChart.projection, s_SunChart.clip, s_SunDepthRecord );
			DrawChart( s_pStaticSun, 0, 0, kSunSize, s_SunChart, NULL );
			s_bSunChartDrawn = true;
		}
		memcpy( constants.cStaticSunWorldToClip, s_SunChart.clip.Base(), sizeof( constants.cStaticSunWorldToClip ) );
		memcpy( constants.cShadowDepthRecords[4], s_SunDepthRecord, sizeof( s_SunDepthRecord ) );
		constants.cStaticSunRect[2] = kSunSize;
		constants.cShadowView1[3] |= DX12_SHADOW_VIEW_STATIC_SUN_VALID;
		packet.staticSunTarget = s_pStaticSun;
	}

	ShadowCsmView_t csmView;
	const float flTanX = tanf( DEG2RAD( pCamera->GetFOV() * 0.5f ) ), flTanY = flTanX * view.height / view.width;
	for ( int k = 0; k < 4; ++k )
	{
		csmView.rays[k] = view.forward + view.right * ( k & 1 ? flTanX : -flTanX ) + view.up * ( k & 2 ? flTanY : -flTanY );
		csmView.nearCorners[k] = view.eye + csmView.rays[k] * view.zNear;
	}
	csmView.zNear = view.zNear;
	csmView.zFar = pCamera->GetFarClip();
	csmView.travel = vecTravel;
	csmView.basisX = vecBasisX;
	csmView.basisY = vecBasisY;
	csmView.useful = kCascadeSize - kGuard;
	ShadowCsmFit_t fit;
	if ( !ShadowMapsCSM_Fit( csmView, fit ) || !DepthTarget( s_pCascades, "_rt_hammer_cascades", 2 * kCascadeSize ) )
		return;
	ShadowMapsCSM_WriteConstants( fit, constants );
	for ( int i = 0; i < fit.count; ++i )
	{
		ShadowMapScene_SunChart( fit.depthLo, fit.depthHi, fit.cascades[i].center, fit.cascades[i].halfExtent, vecTravel, vecBasisX, vecBasisY,
			kCascadeSize, kCascadeSize - kGuard, chart.view, chart.projection, chart.clip, constants.cShadowDepthRecords[i] );
		const int x = ( i & 1 ) * kCascadeSize, y = ( i / 2 ) * kCascadeSize;
		DrawChart( s_pCascades, x, y, kCascadeSize, chart, NULL );
		memcpy( constants.cSunWorldToClip[i], chart.clip.Base(), sizeof( constants.cSunWorldToClip[i] ) );
		constants.cCascadeRects[i][0] = x;
		constants.cCascadeRects[i][1] = y;
		constants.cCascadeRects[i][2] = kCascadeSize;
	}
	constants.cShadowView1[3] |= DX12_SHADOW_VIEW_CSM_VALID;
	packet.cascadeAtlasTarget = s_pCascades;
}

// Reports a rejected view once per distinct reason; polling also retires the renderer's record of it.
void PollView( uint32 nView )
{
	static char s_LastError[256];
	char error[256];
	if ( nView && s_pLighting->GetStatus( kMapGeneration, nView, error, sizeof( error ) ) == DX12_LIGHTING_STATUS_FAILED &&
		V_strcmp( error, s_LastError ) )
	{
		V_strncpy( s_LastError, error, sizeof( s_LastError ) );
		Warning( "Lighting preview: %s\n", error );
	}
}
} // namespace


bool LightPreview::Begin( CMapWorld *pWorld, CCamera *pCamera, bool bCompleteShadows )
{
	if ( !pWorld || !MapReady() )
		return false;

	int nWidth, nHeight;
	pCamera->GetViewPort( nWidth, nHeight );
	if ( nWidth <= 0 || nHeight <= 0 )
		return false;

	PollView( s_nViewGeneration );
	if ( !++s_nViewGeneration )
		++s_nViewGeneration;

	UpdateMap( pWorld );

	DX12LightCullView view;
	pCamera->GetViewPoint( view.eye );
	pCamera->GetViewForward( view.forward );
	pCamera->GetViewRight( view.right );
	pCamera->GetViewUp( view.up );
	pCamera->GetViewProjMatrix( view.worldToClip );
	view.width = nWidth;
	view.height = nHeight;
	view.zNear = pCamera->GetNearClip();

	DX12LightingViewPacketV2 packet = {};
	packet.mapGeneration = kMapGeneration;
	packet.viewGeneration = s_nViewGeneration;
	packet.viewportWidth = nWidth;
	packet.viewportHeight = nHeight;
	for ( int i = 0; i < ARRAYSIZE( packet.styles ); ++i )
		packet.styles[i] = 1.0f;

	DX12LightingViewConstantsV1 &constants = packet.constants;
	constants.cShadowView0[0] = kMapGeneration;
	constants.cShadowView0[1] = s_nViewGeneration;
	constants.cShadowView0[2] = DX12_SHADOW_FILTER_PCSS;
	constants.cShadowView1[3] = DX12_SHADOW_VIEW_EDITOR_PREVIEW | DX12_SHADOW_VIEW_LOCAL_SMOOTH;
	constants.cShadowViewport[2] = 1.0f / nWidth;
	constants.cShadowViewport[3] = 1.0f / nHeight;
	view.eye.CopyToArray( constants.cEyePosition );
	constants.cEyePosition[3] = view.zNear;
	view.forward.CopyToArray( constants.cViewForward );
	constants.cViewForward[3] = 1.0f;	// static filter dither: nothing accumulates this view
	constants.cSunIdentity[0] = 0xFFFFFFFFu;

	// The renderer has one shadowed sun. Prefer a light that casts shadows, as the in-game editor does.
	int nSun = -1;
	FOR_EACH_VEC( s_Lights, i )
	{
		const DeferredLight_t &light = s_Lights[i].light;
		if ( light.directional && light.color * light.intensity != vec3_origin &&
			( nSun < 0 || ( light.shadow && !s_Lights[nSun].light.shadow ) ) )
			nSun = i;
	}

	if ( s_Slots.Count() )
		packet.staticAtlasTarget = packet.workPageTarget = DepthTarget( s_pLocalAtlas, "_rt_hammer_local_shadows", kLocalAtlasSize );
	const bool bDrawSunChart = DrawMapCharts( bCompleteShadows );

	DX12LightCullLight *pSources = LightCullDX12::Sources( s_Lights.Count() );
	int nSources = 0;
	FOR_EACH_VEC( s_Lights, i )
	{
		const PreviewLight_t &preview = s_Lights[i];
		const DeferredLight_t &light = preview.light;
		const Vector vecRadiance = light.color * light.intensity;
		if ( vecRadiance == vec3_origin )
			continue;
		if ( !light.directional )
		{
			DX12LightCullLight &source = pSources[nSources++];
			source = LightCullDX12::LocalLight( preview.selected, light.radius );
			source.owner = i;
			if ( preview.baked )
				source.capDist = -source.capDist;
			continue;
		}
		Vector vecTravel;
		AngleVectors( light.angles, &vecTravel );
		if ( i != nSun )
		{
			DX12LightCullLight &source = pSources[nSources++];
			source = LightCullDX12::DirectionalLight( vecTravel, vecRadiance );
			source.capDist = -1.0e22f;	// diffuse only: every directional light but the runtime sun is baked
			continue;
		}
		Vector vecBasisX, vecBasisY;
		ShadowMapScene_SunBasis( vecTravel, vecBasisX, vecBasisY );
		constants.cShadowView1[3] |= DX12_SHADOW_VIEW_HAS_SUN;
		vecRadiance.CopyToArray( constants.cSunRadiance );
		vecTravel.CopyToArray( constants.cSunTravel );
		vecBasisX.CopyToArray( constants.cSunBasisX );
		vecBasisY.CopyToArray( constants.cSunBasisY );
		constants.cSunIdentity[0] = light.id;
		if ( light.shadow )
			BuildSunShadows( view, pCamera, bDrawSunChart, vecTravel, vecBasisX, vecBasisY, packet );
	}
	if ( !packet.staticAtlasTarget && !packet.staticSunTarget && !packet.cascadeAtlasTarget )
		constants.cShadowView1[3] |= DX12_SHADOW_VIEW_UNSHADOWED;

	// Both layers of a light read the same chart: the overlay slot selects the wide filter the game uses near the camera.
	CUtlVector<uint32> lightSlots;
	lightSlots.SetCount( s_Lights.Count() );
	FOR_EACH_VEC( s_Lights, i )
	{
		const int nSlot = packet.staticAtlasTarget ? s_Lights[i].nFirstSlot : -1;
		lightSlots[i] = nSlot < 0 ? DX12_LIGHT_SLOTS( DX12_LIGHT_SLOT_NONE, DX12_LIGHT_SLOT_NONE, 0 ) :
			DX12_LIGHT_SLOTS( nSlot, nSlot, s_Lights[i].influence.cube ? DX12_LIGHT_SLOT_CUBE : 0 );
	}
	DX12ViewShadowSlots slots = {};
	if ( packet.staticAtlasTarget )
	{
		slots.slots = s_Slots.Base();
		slots.slotCount = s_Slots.Count();
	}
	slots.lightSlots = lightSlots.Base();
	slots.lightSlotCount = lightSlots.Count();
	LightCullDX12::Build( view, nSources, &slots );
	LightCullDX12::ApplyToPacket( packet );
	if ( HasSky() )
		DrawSky( pCamera );
	s_pLighting->BeginView( packet );
	return true;
}


bool LightPreview::HasSky()
{
	return s_pSky[0] != NULL;
}


void LightPreview::End()
{
	s_pLighting->EndView();
}


bool LightPreview::NeedsRedraw()
{
	return s_pWorld && s_nChartPasses && Plat_FloatTime() >= s_flChartsDue;
}


void LightPreview::Invalidate()
{
	s_bDirty = true;
}


void LightPreview::Shutdown()
{
	ReleaseCasters();
	ReleaseSky();
	s_szSky[0] = 0;
	FOR_EACH_MAP_FAST( s_DepthMaterials, i )
		s_DepthMaterials[i]->DecrementReferenceCount();
	s_DepthMaterials.RemoveAll();
	for ( ITexture **ppTarget : { &s_pLocalAtlas, &s_pStaticSun, &s_pCascades } )
	{
		if ( *ppTarget )
		{
			( *ppTarget )->Release();
			( *ppTarget )->DeleteIfUnreferenced();
			*ppTarget = NULL;
		}
	}
	s_pWorld = NULL;
	s_bDirty = true;
	s_bSunChartDrawn = false;
	if ( s_bMapReady )
		s_pLighting->UnloadMap( kMapGeneration );
	s_bMapReady = false;
	s_pLighting = NULL;
	s_Lights.Purge();
	LightCullDX12::Shutdown();
}
