//========= Copyright Valve Corporation, All rights reserved. ============//
// Ports: vradstaticprops.cpp:464-554, 921-1104, 1311-1505, 1510-1660,
// 1819-2017, and GenerateLightmapSamplesForMesh:2285-2450.
#include "restir_staticprops.h"
#include "restir_scene.h"
#include "restir_vulkan.h"
#include "bsplib.h"
#include "cmdlib.h"
#include "filesystem.h"
#include "studio.h"
#include "optimize.h"
#include "materialsystem/hardwareverts.h"
#include "bitmap/imageformat.h"
#include "tier1/utldict.h"
#include "bsp_output.h"
#include "ambient_cube.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <limits.h>
#include <stdio.h>

#ifndef ALIGN_TO_POW2
#define ALIGN_TO_POW2( x, y ) ( ( ( x ) + ( y - 1 ) ) & ~( y - 1 ) )
#endif
extern bool g_bHDR;

// Port: utils/vrad/lightmap.cpp:3581-3600 (ConvertLinearToRGBA8888). The engine applies the same
// LinearToVertexLight + ColorClamp sequence, so VHV colors stay consistent with VRAD output.
static void ConvertLinearToRGBA8888( const Vector *pSrcLinear, unsigned char *pDst )
{
	Vector vertexColor;
	vertexColor[0] = LinearToVertexLight( ( *pSrcLinear )[0] );
	vertexColor[1] = LinearToVertexLight( ( *pSrcLinear )[1] );
	vertexColor[2] = LinearToVertexLight( ( *pSrcLinear )[2] );
	ColorClamp( vertexColor );
	pDst[0] = RoundFloatToByte( vertexColor[0] * 255.0f );
	pDst[1] = RoundFloatToByte( vertexColor[1] * 255.0f );
	pDst[2] = RoundFloatToByte( vertexColor[2] * 255.0f );
	pDst[3] = 255;
}

// Port: utils/vrad/lightmap.cpp:3553-3565 (ConvertRGBExp32ToRGBA8888).
static void ConvertRGBExp32ToRGBA8888( const ColorRGBExp32 *pSrc, unsigned char *pDst, Vector *pOptOutLinear = NULL )
{
	Vector linearColor;
	linearColor[0] = TexLightToLinear( pSrc->r, pSrc->exponent );
	linearColor[1] = TexLightToLinear( pSrc->g, pSrc->exponent );
	linearColor[2] = TexLightToLinear( pSrc->b, pSrc->exponent );
	ConvertLinearToRGBA8888( &linearColor, pDst );
	if ( pOptOutLinear )
		*pOptOutLinear = linearColor;
}
#ifndef VERTEX_COLOR
#define VERTEX_COLOR 0x0004
#endif

CUtlVector<char const *> g_NonShadowCastingMaterialStrings;
CReSTIRStaticPropMgr g_ReSTIRStaticPropMgr;
static bool ReadFile( const char *name, CUtlBuffer &buf )
{
	buf.Purge();
	return g_pFullFileSystem && g_pFullFileSystem->ReadFile( name, NULL, buf );
}

bool ReSTIR_LoadStudioModel( const char *name, CUtlBuffer &buf )
{
	// Port: vradstaticprops.cpp:464-503.
	if ( !ReadFile( name, buf ) )
	{
		Warning( "Unable to load model \"%s\"\n", name );
		return false;
	}
	if ( buf.TellPut() < 4 || ( Q_strncmp( (const char *)buf.Base(), "IDST", 4 ) && Q_strncmp( (const char *)buf.Base(), "IDAG", 4 ) ) )
		return false;
	studiohdr_t *hdr = (studiohdr_t *)buf.Base();
	Studio_ConvertStudioHdrToNewVersion( hdr );
	if ( hdr->version != STUDIO_VERSION )
		return false;
	return true;
}
static bool LoadVtx( const char *name, const studiohdr_t *hdr, CUtlBuffer &buf )
{
	char file[MAX_PATH];
	Q_StripExtension( name, file, sizeof( file ) );
	Q_strncat( file, ".dx90.vtx", sizeof( file ), COPY_ALL_CHARACTERS );
	if ( !ReadFile( file, buf ) )
	{
		Q_StripExtension( name, file, sizeof( file ) );
		Q_strncat( file, ".dx80.vtx", sizeof( file ), COPY_ALL_CHARACTERS );
		if ( !ReadFile( file, buf ) )
			return false;
	}
	OptimizedModel::FileHeader_t *v = (OptimizedModel::FileHeader_t *)buf.Base();
	return v->version == OPTIMIZED_MODEL_FILE_VERSION && v->checkSum == hdr->checksum;
}
static bool LoadVvd( const char *name, const studiohdr_t *hdr, void **out )
{
	char file[MAX_PATH];
	Q_StripExtension( name, file, sizeof( file ) );
	Q_strncat( file, ".vvd", sizeof( file ), COPY_ALL_CHARACTERS );
	CUtlBuffer raw;
	if ( !ReadFile( file, raw ) )
		return false;
	vertexFileHeader_t *src = (vertexFileHeader_t *)raw.Base();
	if ( src->id != MODEL_VERTEX_FILE_ID || src->version != MODEL_VERTEX_FILE_VERSION || src->checksum != hdr->checksum )
		return false;
	vertexFileHeader_t *dst = (vertexFileHeader_t *)malloc( raw.TellPut() );
	if ( !dst )
		return false;
	Studio_LoadVertexes( src, dst, 0, true, ( hdr->flags & STUDIOHDR_FLAGS_EXTRA_VERTEX_DATA ) != 0 );
	*out = dst;
	return true;
}
// pModelData is whatever the caller passed to mstudiomodel_t::GetVertexData; this tool always
// passes a CReSTIRStaticPropMgr::Model (see restir_staticprops.h), whose vertexBase is the fixed-up VVD.
const vertexFileHeader_t *mstudiomodel_t::CacheVertexData( void *pModelData )
{
	const CReSTIRStaticPropMgr::Model *m = (const CReSTIRStaticPropMgr::Model *)pModelData;
	return m ? (const vertexFileHeader_t *)m->vertexBase : NULL;
}

bool CReSTIRStaticPropMgr::LoadModel( Model &m, const char *name )
{
	// Some shipped maps store "./models/..." in the dictionary; the engine's model loader normalizes
	// that, the tool filesystem does not.
	char cleanName[MAX_PATH];
	Q_strncpy( cleanName, name, sizeof( cleanName ) );
	Q_RemoveDotSlashes( cleanName );
	name = cleanName;
	m.loadFailure[0] = 0;
	if ( !ReSTIR_LoadStudioModel( name, m.mdl ) )
	{
		Q_strncpy( m.loadFailure, "missing/invalid MDL", sizeof( m.loadFailure ) );
		return false;
	}
	m.header = (studiohdr_t *)m.mdl.Base();
	if ( !( m.header->flags & STUDIOHDR_FLAGS_STATIC_PROP ) )
	{
		Q_strncpy( m.loadFailure, "MDL is not flagged static-prop", sizeof( m.loadFailure ) );
		return false;
	}
	if ( !LoadVtx( name, m.header, m.vtx ) )
	{
		if ( m.vtx.TellPut() >= (int)sizeof( OptimizedModel::FileHeader_t ) )
		{
			const OptimizedModel::FileHeader_t *v = (const OptimizedModel::FileHeader_t *)m.vtx.Base();
			Q_snprintf( m.loadFailure, sizeof( m.loadFailure ),
				"VTX version/checksum mismatch (got %d/%d, expected %d/%d)",
				v->version, v->checkSum, OPTIMIZED_MODEL_FILE_VERSION, m.header->checksum );
		}
		else
		{
			Q_strncpy( m.loadFailure, "missing DX80/DX90 VTX", sizeof( m.loadFailure ) );
		}
		return false;
	}
	if ( !LoadVvd( name, m.header, &m.vertexBase ) )
	{
		Q_strncpy( m.loadFailure, "missing/invalid VVD or checksum/version mismatch", sizeof( m.loadFailure ) );
		return false;
	}
	return true;
}
bool CReSTIRStaticPropMgr::UnserializeModelDict( CUtlBuffer &buf )
{
	int count = buf.GetInt();
	if ( count < 0 || count > 65536 )
	{
		Warning( "VRAD ReSTIR: static prop dictionary count %d is invalid\n", count );
		return false;
	}
	int missingCount = 0;
	int reportedMissing = 0;
	for ( int i = 0; i < count; ++i )
	{
		StaticPropDictLump_t l;
		buf.Get( &l, sizeof( l ) );
		Model *m = new Model;
		if ( !LoadModel( *m, l.m_Name ) )
		{
			if ( reportedMissing < 5 )
			{
				Warning( "VRAD ReSTIR: static prop model %s skipped: %s\n", l.m_Name,
					m->loadFailure[0] ? m->loadFailure : "unknown loader failure" );
				++reportedMissing;
			}
			++missingCount;
			m->header = NULL;
		}
		m_Models.AddToTail( m );
	}
	if ( missingCount )
		Warning( "VRAD ReSTIR: %d static prop models could not be loaded; first %d listed above; their instances are skipped\n",
			missingCount, MIN( missingCount, 5 ) );
	return true;
}
// The engine's 2019 StaticPropLump_t is the v11 record; it loads the older records as their common prefix into it
// (engine/staticpropmgr.cpp:1580-1650) and defaults the fields they do not carry. The baker never rewrites
// GAMELUMP_STATIC_PROPS, so it reads every version the engine reads instead of VRAD's "Re-vbsp the map" error.
static void ReadPropLump( CUtlBuffer &buf, int version, StaticPropLump_t &lump )
{
	Q_memset( &lump, 0, sizeof( lump ) );
	switch ( version )
	{
	case 4:
		buf.Get( &lump, sizeof( StaticPropLumpV4_t ) );
		lump.m_flForcedFadeScale = 1.0f;
		lump.m_DiffuseModulation.r = lump.m_DiffuseModulation.g = lump.m_DiffuseModulation.b = lump.m_DiffuseModulation.a = 255;
		lump.m_flScale = 1.0f;
		break;
	case 5:
		buf.Get( &lump, sizeof( StaticPropLumpV5_t ) );
		lump.m_DiffuseModulation.r = lump.m_DiffuseModulation.g = lump.m_DiffuseModulation.b = lump.m_DiffuseModulation.a = 255;
		lump.m_flScale = 1.0f;
		break;
	case 6:
		buf.Get( &lump, sizeof( StaticPropLumpV6_t ) );
		lump.m_DiffuseModulation.r = lump.m_DiffuseModulation.g = lump.m_DiffuseModulation.b = lump.m_DiffuseModulation.a = 255;
		lump.m_flScale = 1.0f;
		break;
	case 7:
		buf.Get( &lump, sizeof( StaticPropLumpV7_t ) );
		lump.m_flScale = 1.0f;
		break;
	case 8:
		buf.Get( &lump, sizeof( StaticPropLumpV8_t ) );
		lump.m_flScale = 1.0f;
		break;
	case 9:
		buf.Get( &lump, sizeof( StaticPropLumpV9_t ) );
		lump.m_flScale = 1.0f;
		break;
	case 10:
		buf.Get( &lump, sizeof( StaticPropLumpV10_t ) );
		lump.m_flScale = 1.0f;
		break;
	default:
		buf.Get( &lump, sizeof( lump ) );
		break;
	}
}
bool CReSTIRStaticPropMgr::UnserializeModels( CUtlBuffer &buf, int version )
{
	int count = buf.GetInt();
	if ( count < 0 || count > ( 1 << 20 ) )
	{
		Warning( "VRAD ReSTIR: static prop count %d is invalid\n", count );
		return false;
	}
	for ( int i = 0; i < count; ++i )
	{
		Prop *p = new Prop;
		ReadPropLump( buf, version, p->lump );
		if ( p->lump.m_PropType >= m_Models.Count() )
		{
			Warning( "VRAD ReSTIR: static prop %d references model %d of %d\n", i, p->lump.m_PropType, m_Models.Count() );
			delete p;
			return false;
		}
		m_Props.AddToTail( p );
	}
	return true;
}
bool CReSTIRStaticPropMgr::UnserializeStaticProps()
{
	GameLumpHandle_t h = g_GameLumps.GetGameLumpHandle( GAMELUMP_STATIC_PROPS );
	if ( h == g_GameLumps.InvalidGameLump() )
		return true;
	int size = g_GameLumps.GameLumpSize( h );
	if ( !size )
		return true;
	const int version = g_GameLumps.GetGameLumpVersion( h );
	if ( version < 4 || version > GAMELUMP_STATIC_PROPS_VERSION )
	{
		Warning( "VRAD ReSTIR: unsupported static prop lump version %d (expected 4..%d)\n", version, GAMELUMP_STATIC_PROPS_VERSION );
		return false;
	}
	CUtlBuffer b( g_GameLumps.GetGameLump( h ), size, CUtlBuffer::READ_ONLY );
	if ( !UnserializeModelDict( b ) )
		return false;
	int leaf = b.GetInt();
	if ( leaf < 0 || b.TellGet() + leaf * (int)sizeof( StaticPropLeafLump_t ) > size )
	{
		Warning( "VRAD ReSTIR: static prop leaf list is truncated\n" );
		return false;
	}
	b.SeekGet( CUtlBuffer::SEEK_CURRENT, leaf * sizeof( StaticPropLeafLump_t ) );
	return UnserializeModels( b, version );
}
bool CReSTIRStaticPropMgr::Init()
{
	Shutdown();
	m_nVerticesLit = 0;
	m_nVerticesInSolid = 0;
	return UnserializeStaticProps();
}
void CReSTIRStaticPropMgr::Shutdown()
{
	for ( int i = 0; i < m_Models.Count(); ++i )
	{
		Model *m = m_Models[i];
		if ( m->vertexBase )
			free( m->vertexBase );
		delete m;
	}
	m_Models.RemoveAll();
	m_Props.PurgeAndDeleteElements();
}
int CReSTIRStaticPropMgr::Count() const
{
	return m_Props.Count();
}
static void FillTriangle( ReSTIRGpuTriangle &t, const Vector &p0, const Vector &p1, const Vector &p2, const Vector2D &u0, const Vector2D &u1,
						  const Vector2D &u2, int mat, int prop, bool alpha )
{
	t.v0[0] = p0.x;
	t.v0[1] = p0.y;
	t.v0[2] = p0.z;
	t.v0[3] = u0.x;
	t.v1[0] = p1.x;
	t.v1[1] = p1.y;
	t.v1[2] = p1.z;
	t.v1[3] = u0.y;
	t.v2[0] = p2.x;
	t.v2[1] = p2.y;
	t.v2[2] = p2.z;
	t.v2[3] = u1.x;
	t.uv[0] = u1.y;
	t.uv[1] = u2.x;
	t.uv[2] = u2.y;
	t.uv[3] = 0;
	t.hitId = RESTIR_TRACE_ID_STATICPROP | (unsigned int)prop;
	t.material = mat;
	t.flags = RESTIR_TRI_STATICPROP | RESTIR_TRI_SHADOW | RESTIR_TRI_STATIC_SUN | ( alpha ? RESTIR_TRI_NONOPAQUE : 0 );
	t.face = -1;
}

// Port: vradstaticprops.cpp:746-768 (LoadAllTexturesForModel). Returns "<cdmaterials dir><texture>"
// for the first $cdmaterials directory whose VMT exists; falls back to the first directory.
static void ResolvePropMaterialName( const studiohdr_t *pHdr, int textureIndex, char *pOut, int outLen )
{
	const char *pTextureName = pHdr->pTexture( textureIndex )->pszName();
	pOut[0] = 0;
	for ( int j = 0; j < pHdr->numcdtextures; ++j )
	{
		char relative[MAX_PATH];
		Q_strncpy( relative, pHdr->pCdtexture( j ), sizeof( relative ) );
		Q_strncat( relative, pTextureName, sizeof( relative ), COPY_ALL_CHARACTERS );
		Q_FixSlashes( relative, CORRECT_PATH_SEPARATOR );
		if ( j == 0 )
			Q_strncpy( pOut, relative, outLen );
		char vmtPath[MAX_PATH];
		Q_snprintf( vmtPath, sizeof( vmtPath ), "materials/%s.vmt", relative );
		Q_FixSlashes( vmtPath, CORRECT_PATH_SEPARATOR );
		if ( g_pFullFileSystem && g_pFullFileSystem->FileExists( vmtPath ) )
		{
			Q_strncpy( pOut, relative, outLen );
			return;
		}
	}
	if ( !pOut[0] )
		Q_strncpy( pOut, pTextureName, outLen );
}
bool CReSTIRStaticPropMgr::AppendTriangles( ReSTIRScene &scene, bool textureShadows )
{
	// Port: vradstaticprops.cpp:1819-2017. I9 always selects the polygon path.
	for ( int pi = 0; pi < m_Props.Count(); ++pi )
	{
		Prop &p = *m_Props[pi];
		if ( p.lump.m_Flags & STATIC_PROP_NO_SHADOW )
			continue;
		Model &m = *m_Models[p.lump.m_PropType];
		OptimizedModel::FileHeader_t *vh = (OptimizedModel::FileHeader_t *)m.vtx.Base();
		if ( !m.header || !vh )
			continue;
		matrix3x4_t xform;
		AngleMatrix( p.lump.m_Angles, p.lump.m_Origin, xform );
		for ( int body = 0; body < m.header->numbodyparts; ++body )
		{
			mstudiobodyparts_t *bp = m.header->pBodypart( body );
			OptimizedModel::BodyPartHeader_t *vbp = vh->pBodyPart( body );
			for ( int mid = 0; mid < bp->nummodels; ++mid )
			{
				mstudiomodel_t *sm = bp->pModel( mid );
				OptimizedModel::ModelLODHeader_t *lod = vbp->pModel( mid )->pLOD( 0 );
				for ( int meshId = 0; meshId < sm->nummeshes; ++meshId )
				{
					mstudiomesh_t *mesh = sm->pMesh( meshId );
					const int skin = clamp( (int)p.lump.m_Skin, 0, MAX( 0, m.header->numskinfamilies - 1 ) );
					const int textureIndex = m.header->numskinfamilies > 0 ?
						*m.header->pSkinref( skin * m.header->numskinref + mesh->material ) : mesh->material;
					mstudiotexture_t *tx = m.header->pTexture( textureIndex );
					bool skip = false;
					for ( int n = 0; n < g_NonShadowCastingMaterialStrings.Count(); ++n )
						if ( Q_stristr( tx->pszName(), g_NonShadowCastingMaterialStrings[n] ) )
						{
							skip = true;
							break;
						}
					if ( skip )
						continue;
					const mstudio_meshvertexdata_t *vd = mesh->GetVertexData( (void *)&m );
					if ( !vd )
						continue;
					// An alpha-tested material always casts its texture cutout, whatever the model's
					// CAST_TEXTURE_SHADOWS flag: the runtime shadow depth pass draws the same cutout.
					bool alpha = false;
					// vradstaticprops.cpp:746-768 (LoadAllTexturesForModel): the VMT lives under one of the
					// model's $cdmaterials directories; use the first that exists as the material name.
					char materialName[MAX_PATH];
					ResolvePropMaterialName( m.header, textureIndex, materialName, sizeof( materialName ) );
					int mat = ReSTIR_GetPropMaterial( scene, materialName, textureShadows, &alpha );
					OptimizedModel::MeshHeader_t *vm = lod->pMesh( meshId );
					for ( int group = 0; group < vm->numStripGroups; ++group )
					{
						OptimizedModel::StripGroupHeader_t *sg = vm->pStripGroup( group );
						for ( int si = 0; si < sg->numStrips; ++si )
						{
							OptimizedModel::StripHeader_t *strip = sg->pStrip( si );
							if ( !( strip->flags & OptimizedModel::STRIP_IS_TRILIST ) )
							{
								Warning( "VRAD ReSTIR: static prop non-triangle strip skipped (prop %d, model %d, mesh %d, strip %d; stock VRAD ignores it)\n",
									pi, p.lump.m_PropType, meshId, si );
								continue;
							}
							for ( int k = 0; k < strip->numIndices; k += 3 )
							{
								int at = strip->indexOffset + k;
								int a = sg->pVertex( *sg->pIndex( at ) )->origMeshVertID;
								int b = sg->pVertex( *sg->pIndex( at + 1 ) )->origMeshVertID;
								int c = sg->pVertex( *sg->pIndex( at + 2 ) )->origMeshVertID;
								Vector pos[3];
								VectorTransform( *vd->Position( a ), xform, pos[0] );
								VectorTransform( *vd->Position( b ), xform, pos[1] );
								VectorTransform( *vd->Position( c ), xform, pos[2] );
								Vector normal;
								VectorRotate( *vd->Normal( a ) + *vd->Normal( b ) + *vd->Normal( c ), xform, normal );
								if ( DotProduct( CrossProduct( pos[1] - pos[0], pos[2] - pos[0] ), normal ) < 0 )
								{
									V_swap( b, c );
									V_swap( pos[1], pos[2] );
								}
								int tri = scene.triangles.AddToTail();
								FillTriangle( scene.triangles[tri], pos[0], pos[1], pos[2], *vd->Texcoord( a ), *vd->Texcoord( b ), *vd->Texcoord( c ), mat, pi,
											  alpha );
							}
						}
					}
				}
			}
		}
	}
	return true;
}

struct ReSTIRPropEmitter
{
	ReSTIRMaterialEmission emission;
	CUtlVector<ReSTIRGpuEmitterTriangle> triangles;
};

static void AppendPropEmitterTriangle( CUtlVector<ReSTIRGpuEmitterTriangle> &triangles,
	const Vector positions[3], const Vector2D uv[3] )
{
	ReSTIRGpuEmitterTriangle triangle;
	for ( int axis = 0; axis < 3; ++axis )
	{
		triangle.v0[axis] = positions[0][axis];
		triangle.v1[axis] = positions[1][axis];
		triangle.v2[axis] = positions[2][axis];
	}
	triangle.v0[3] = uv[0].x;
	triangle.v1[3] = uv[0].y;
	triangle.v2[3] = uv[1].x;
	triangle.uv[0] = uv[1].y;
	triangle.uv[1] = uv[2].x;
	triangle.uv[2] = uv[2].y;
	triangle.uv[3] = 0.0f;
	triangles.AddToTail( triangle );
}

// Empty (mins > maxs) unless a no-shadow prop of at most RESTIR_FIXTURE_MAX_EXTENT, grown by RESTIR_FIXTURE_MARGIN,
// contains `origin`.
ReSTIRLightFixture CReSTIRStaticPropMgr::FindLightFixture( const Vector &origin ) const
{
	for ( int pi = 0; pi < m_Props.Count(); ++pi )
	{
		const Prop &p = *m_Props[pi];
		const Model &m = *m_Models[p.lump.m_PropType];
		if ( !( p.lump.m_Flags & STATIC_PROP_NO_SHADOW ) || !m.header )
			continue;
		Vector localMins = m.header->hull_min, localMaxs = m.header->hull_max;
		if ( localMins == vec3_origin && localMaxs == vec3_origin )
		{
			localMins = m.header->view_bbmin;
			localMaxs = m.header->view_bbmax;
		}
		matrix3x4_t xform;
		AngleMatrix( p.lump.m_Angles, p.lump.m_Origin, xform );
		ReSTIRLightFixture bounds;
		TransformAABB( xform, localMins, localMaxs, bounds.mins, bounds.maxs );
		const Vector size = bounds.maxs - bounds.mins;
		if ( MAX( size.x, MAX( size.y, size.z ) ) > RESTIR_FIXTURE_MAX_EXTENT )
			continue;
		bounds.mins -= Vector( RESTIR_FIXTURE_MARGIN, RESTIR_FIXTURE_MARGIN, RESTIR_FIXTURE_MARGIN );
		bounds.maxs += Vector( RESTIR_FIXTURE_MARGIN, RESTIR_FIXTURE_MARGIN, RESTIR_FIXTURE_MARGIN );
		if ( bounds.Contains( origin ) )
			return bounds;
	}
	ReSTIRLightFixture none;
	none.mins.Init( 1.0f, 1.0f, 1.0f );
	none.maxs.Init( -1.0f, -1.0f, -1.0f );
	return none;
}

void CReSTIRStaticPropMgr::ResolveLightFixtures( ReSTIRScene &scene ) const
{
	int housed = 0;
	for ( int i = 0; i < scene.lights.Count(); ++i )
	{
		ReSTIRGpuLight &light = scene.lights[i];
		if ( light.type != emit_point && light.type != emit_spotlight )
			continue;
		const Vector origin( light.origin[0], light.origin[1], light.origin[2] );
		const ReSTIRLightFixture fixture = FindLightFixture( origin );
		if ( !fixture.Contains( origin ) )
			continue;
		// Offsets are bounded by the extent limit plus margin, far inside int16 at 1/8 unit.
		for ( int axis = 0; axis < 3; ++axis )
		{
			const int low = (int)floorf( ( fixture.mins[axis] - origin[axis] ) * 8.0f );
			const int high = (int)ceilf( ( fixture.maxs[axis] - origin[axis] ) * 8.0f );
			light.fixture[axis] = ( low & 0xffff ) | ( high << 16 );
		}
		light.lightFlags |= RESTIR_LIGHT_FIXTURE;
		++housed;
	}
	if ( housed )
		Msg( "%d point/spot lights housed by no-shadow static props (surfaces inside the housing unlit by it)\n", housed );
}

bool CReSTIRStaticPropMgr::AppendEmitters( ReSTIRScene &scene, const ReSTIROptions &options )
{
	// Geometry traversal mirrors vradstaticprops.cpp:1819-2017, but NO_SHADOW and the
	// non-shadow-casting material list govern visibility only, never surface emission.
	for ( int pi = 0; pi < m_Props.Count(); ++pi )
	{
		const Prop &p = *m_Props[pi];
		Model &m = *m_Models[p.lump.m_PropType];
		OptimizedModel::FileHeader_t *vh = (OptimizedModel::FileHeader_t *)m.vtx.Base();
		if ( !m.header || !vh )
			continue;
		matrix3x4_t xform;
		AngleMatrix( p.lump.m_Angles, p.lump.m_Origin, xform );
		const int skin = m.header->numskinfamilies > 0 ?
			clamp( (int)p.lump.m_Skin, 0, m.header->numskinfamilies - 1 ) : 0;
		CUtlDict<int, int> materialGroups;
		CUtlVector<ReSTIRPropEmitter *> emitters;
		for ( int body = 0; body < m.header->numbodyparts; ++body )
		{
			mstudiobodyparts_t *bp = m.header->pBodypart( body );
			OptimizedModel::BodyPartHeader_t *vbp = vh->pBodyPart( body );
			for ( int mid = 0; mid < bp->nummodels; ++mid )
			{
				mstudiomodel_t *sm = bp->pModel( mid );
				OptimizedModel::ModelLODHeader_t *lod = vbp->pModel( mid )->pLOD( 0 );
				for ( int meshId = 0; meshId < sm->nummeshes; ++meshId )
				{
					mstudiomesh_t *mesh = sm->pMesh( meshId );
					// studio.h skinref table maps each mesh material through the selected skin family.
					const int textureIndex = m.header->numskinfamilies > 0 ?
						*m.header->pSkinref( skin * m.header->numskinref + mesh->material ) : mesh->material;
					char materialName[MAX_PATH];
					ResolvePropMaterialName( m.header, textureIndex, materialName, sizeof( materialName ) );
					ReSTIRMaterialEmission emission;
					if ( !ReSTIR_GetMaterialEmission( scene, options, materialName, emission ) )
						continue;
					const mstudio_meshvertexdata_t *vd = mesh->GetVertexData( (void *)&m );
					if ( !vd )
						continue;
					int groupIndex = materialGroups.Find( materialName );
					if ( groupIndex == materialGroups.InvalidIndex() )
					{
						ReSTIRPropEmitter *emitter = new ReSTIRPropEmitter;
						emitter->emission = emission;
						groupIndex = materialGroups.Insert( materialName, emitters.AddToTail( emitter ) );
					}
					ReSTIRPropEmitter &emitter = *emitters[materialGroups[groupIndex]];
					OptimizedModel::MeshHeader_t *vm = lod->pMesh( meshId );
					for ( int group = 0; group < vm->numStripGroups; ++group )
					{
						OptimizedModel::StripGroupHeader_t *sg = vm->pStripGroup( group );
						for ( int si = 0; si < sg->numStrips; ++si )
						{
							OptimizedModel::StripHeader_t *strip = sg->pStrip( si );
							if ( !( strip->flags & OptimizedModel::STRIP_IS_TRILIST ) )
							{
								Warning( "VRAD ReSTIR: emissive static prop non-triangle strip skipped (prop %d, model %d, mesh %d, strip %d; stock VRAD ignores it)\n",
									pi, p.lump.m_PropType, meshId, si );
								continue;
							}
							for ( int k = 0; k < strip->numIndices; k += 3 )
							{
								Vector positions[3], normalSum( 0, 0, 0 );
								Vector2D uv[3];
								for ( int corner = 0; corner < 3; ++corner )
								{
									const int at = strip->indexOffset + k + corner;
									const int vertex = sg->pVertex( *sg->pIndex( at ) )->origMeshVertID;
									VectorTransform( *vd->Position( vertex ), xform, positions[corner] );
									Vector normal;
									VectorRotate( *vd->Normal( vertex ), xform, normal );
									normalSum += normal;
									uv[corner] = *vd->Texcoord( vertex );
								}
								Vector geometricNormal;
								CrossProduct( positions[1] - positions[0], positions[2] - positions[0], geometricNormal );
								if ( DotProduct( geometricNormal, normalSum ) < 0.0f )
								{
									V_swap( positions[1], positions[2] );
									V_swap( uv[1], uv[2] );
								}
								AppendPropEmitterTriangle( emitter.triangles, positions, uv );
								if ( emitter.emission.twoSided )
								{
									V_swap( positions[1], positions[2] );
									V_swap( uv[1], uv[2] );
									AppendPropEmitterTriangle( emitter.triangles, positions, uv );
								}
							}
						}
					}
				}
			}
		}
		for ( int i = 0; i < emitters.Count(); ++i )
		{
			const ReSTIRPropEmitter &emitter = *emitters[i];
			if ( emitter.triangles.Count() > 0 )
				ReSTIR_AddSurfaceEmitter( scene, emitter.triangles.Base(), emitter.triangles.Count(),
					emitter.emission.intensity, emitter.emission.texture, RESTIR_LIGHT_MATERIAL );
		}
		emitters.PurgeAndDeleteElements();
	}
	return true;
}

static bool Bary( const Vector2D &p, const Vector2D &a, const Vector2D &b, const Vector2D &c, Vector &v )
{
	float d = ( b.y - c.y ) * ( a.x - c.x ) + ( c.x - b.x ) * ( a.y - c.y );
	if ( fabsf( d ) < 1e-8f )
		return false;
	v.x = ( ( b.y - c.y ) * ( p.x - c.x ) + ( c.x - b.x ) * ( p.y - c.y ) ) / d;
	v.y = ( ( c.y - a.y ) * ( p.x - c.x ) + ( a.x - c.x ) * ( p.y - c.y ) ) / d;
	v.z = 1 - v.x - v.y;
	return v.x >= 0 && v.y >= 0 && v.z >= 0;
}
// Port: vradstaticprops.cpp:1137-1147 (PositionInSolid): CONTENTS_SOLID bit test, not equality.
static bool InSolid( const Vector &p )
{
	int leaf = ReSTIR_PointLeaf( p );
	return leaf >= 0 && ( dleafs[leaf].contents & CONTENTS_SOLID ) != 0;
}
bool CReSTIRStaticPropMgr::ComputeLighting( Prop &prop, int propIndex, const ReSTIRScene &scene, CReSTIRVulkanDevice &device )
{
	// Port: vradstaticprops.cpp:1311-1505 and 2285-2450. Point records are
	// submitted as one fixed batch; style 0 is direct + indirect.
	Model &model = *m_Models[prop.lump.m_PropType];
	studiohdr_t *hdr = model.header;
	OptimizedModel::FileHeader_t *vtx = (OptimizedModel::FileHeader_t *)model.vtx.Base();
	const bool withVertex = !( prop.lump.m_Flags & STATIC_PROP_NO_PER_VERTEX_LIGHTING );
	if ( !hdr || !vtx )
	{
		Warning( "VRAD ReSTIR: prop %d has no loaded model geometry; skipping static-prop lighting\n", propIndex );
		return true;
	}
	if ( !withVertex )
		return true;
	matrix3x4_t matPos, matNormal;
	AngleMatrix( prop.lump.m_Angles, prop.lump.m_Origin, matPos );
	AngleMatrix( prop.lump.m_Angles, matNormal );
	const int styleCount = Max( 1, scene.sceneStyles.Count() );
	const int skip = ( prop.lump.m_Flags & STATIC_PROP_NO_SELF_SHADOWING ) ? propIndex : -1;
	const unsigned int pointFlags =
		( skip >= 0 ? RESTIR_POINT_NO_SELF_SHADOW : 0 ) | ( ( prop.lump.m_Flags & STATIC_PROP_IGNORE_NORMALS ) ? RESTIR_POINT_IGNORE_NORMALS : 0 );
	CUtlVector<ReSTIRGpuPointQuery> queries;
	CUtlVector<int> queryIndex;
	CUtlVector<Vector> vertexColors;
	CUtlVector<Vector> vertexPositions;
	CUtlVector<Vector> vertexNormals;
	CUtlVector<unsigned char> vertexBad;
	CUtlVector<int> modelStarts;
	CUtlVector<int> modelCounts;
	for ( int body = 0; withVertex && body < hdr->numbodyparts; ++body )
	{
		mstudiobodyparts_t *bp = hdr->pBodypart( body );
		for ( int mid = 0; mid < bp->nummodels; ++mid )
		{
			mstudiomodel_t *sm = bp->pModel( mid );
			const mstudio_meshvertexdata_t *vd = sm->nummeshes ? sm->pMesh( 0 )->GetVertexData( (void *)&model ) : NULL;
			modelStarts.AddToTail( vertexPositions.Count() );
			modelCounts.AddToTail( sm->numvertices );
			for ( int vi = 0; vi < sm->numvertices; ++vi )
			{
				Vector p = vec3_origin, n = vec3_origin;
				if ( vd )
				{
					VectorTransform( *vd->Position( vi ), matPos, p );
					VectorTransform( *vd->Normal( vi ), matNormal, n );
					VectorNormalize( n );
				}
				bool bad = !p.IsValid() || InSolid( p );
				vertexPositions.AddToTail( p );
				vertexNormals.AddToTail( n );
				vertexBad.AddToTail( bad ? 1 : 0 );
				if ( withVertex )
				{
					int index = -1;
					if ( !bad )
					{
						ReSTIRGpuPointQuery q = {};
						q.position[0] = p.x;
						q.position[1] = p.y;
						q.position[2] = p.z;
						q.normal[0] = n.x;
						q.normal[1] = n.y;
						q.normal[2] = n.z;
						q.flags = pointFlags;
						q.skipHitId = skip >= 0 ? RESTIR_TRACE_ID_STATICPROP | (unsigned int)skip : 0;
						index = queries.AddToTail( q );
					}
					queryIndex.AddToTail( index );
					vertexColors.AddToTail( vec3_origin );
				}
			}
		}
	}
	if ( withVertex )
	{
		m_nVerticesLit += queries.Count();
		m_nVerticesInSolid += vertexBad.Count() - queries.Count();
	}
	CUtlVector<ReSTIRGpuPointResult> results;
	if ( queries.Count() && !device.LightPoints( queries, results ) )
		return false;
	for ( int i = 0; i < queryIndex.Count(); ++i )
	{
		if ( queryIndex[i] < 0 )
			continue;
		ReSTIRGpuPointResult &r = results[queryIndex[i] * styleCount];
		vertexColors[i] = Vector( r.direct[0] + r.indirect[0], r.direct[1] + r.indirect[1], r.direct[2] + r.indirect[2] );
	}
	CUtlVector<ReSTIRGpuPointQuery> badQueries;
	CUtlVector<int> badVertexIndices;
	for ( int modelIndex = 0; modelIndex < modelStarts.Count(); ++modelIndex )
	{
		int start = modelStarts[modelIndex], count = modelCounts[modelIndex], badCount = 0;
		for ( int i = 0; i < count; ++i )
			badCount += vertexBad[start + i] ? 1 : 0;
		if ( !badCount || ( !( prop.lump.m_Flags & STATIC_PROP_USE_LIGHTING_ORIGIN ) && badCount == count ) )
			continue;
		for ( int i = 0; i < count; ++i )
			if ( vertexBad[start + i] )
			{
				Vector best = prop.lump.m_LightingOrigin;
				if ( !( prop.lump.m_Flags & STATIC_PROP_USE_LIGHTING_ORIGIN ) )
				{
					float closest = FLT_MAX;
					int bestIndex = -1;
					for ( int j = 0; j < count; ++j )
						if ( !vertexBad[start + j] )
						{
							float d = ( vertexPositions[start + j] - vertexPositions[start + i] ).LengthSqr();
							if ( d < closest )
							{
								closest = d;
								bestIndex = j;
							}
						}
					if ( bestIndex < 0 )
						continue;
					best = vertexPositions[start + bestIndex];
				}
				// A solid/invalid lighting origin cannot recover a receiver.
				if ( !best.IsValid() || InSolid( best ) || !vertexPositions[start + i].IsValid() )
					continue;
				Vector mid;
				int iterations = 20;
				while ( --iterations > 0 )
				{
					mid = ( best + vertexPositions[start + i] ) * 0.5f;
					if ( InSolid( mid ) )
						break;
					best = mid;
				}
				ReSTIRGpuPointQuery q;
				memset( &q, 0, sizeof( q ) );
				q.position[0] = best.x;
				q.position[1] = best.y;
				q.position[2] = best.z;
				q.normal[0] = vertexNormals[start + i].x;
				q.normal[1] = vertexNormals[start + i].y;
				q.normal[2] = vertexNormals[start + i].z;
				q.flags = pointFlags;
				q.skipHitId = skip >= 0 ? RESTIR_TRACE_ID_STATICPROP | (unsigned int)skip : 0;
				badVertexIndices.AddToTail( start + i );
				badQueries.AddToTail( q );
			}
	}
	if ( badQueries.Count() )
	{
		CUtlVector<ReSTIRGpuPointResult> badResults;
		if ( !device.LightPoints( badQueries, badResults ) )
			return false;
		for ( int i = 0; i < badVertexIndices.Count(); ++i )
		{
			ReSTIRGpuPointResult &r = badResults[i * styleCount];
			vertexColors[badVertexIndices[i]] = Vector( r.direct[0] + r.indirect[0], r.direct[1] + r.indirect[1], r.direct[2] + r.indirect[2] );
		}
	}
	int base = 0;
	for ( int body = 0; body < hdr->numbodyparts; ++body )
	{
		mstudiobodyparts_t *bp = hdr->pBodypart( body );
		OptimizedModel::BodyPartHeader_t *vbp = vtx->pBodyPart( body );
		for ( int mid = 0; mid < bp->nummodels; ++mid )
		{
			mstudiomodel_t *sm = bp->pModel( mid );
			OptimizedModel::ModelHeader_t *vm = vbp->pModel( mid );
			for ( int lodNo = 0; lodNo < vtx->numLODs; ++lodNo )
			{
				OptimizedModel::ModelLODHeader_t *lod = vm->pLOD( lodNo );
				for ( int meshId = 0; meshId < sm->nummeshes; ++meshId )
				{
					OptimizedModel::MeshHeader_t *mesh = lod->pMesh( meshId );
					for ( int group = 0; group < mesh->numStripGroups; ++group )
					{
						OptimizedModel::StripGroupHeader_t *sg = mesh->pStripGroup( group );
						MeshLighting *out = new MeshLighting;
						out->lod = lodNo;
						const int meshVertexOffset = sm->pMesh( meshId )->vertexoffset;
						CUtlVector<int> sourceIndices;
						sourceIndices.SetCount( sg->numVerts );
						for ( int vi = 0; vi < sg->numVerts; ++vi )
						{
							const int meshVertex = meshVertexOffset + sg->pVertex( vi )->origMeshVertID;
							if ( meshVertex < 0 || meshVertex >= sm->numvertices )
							{
								delete out;
								return false;
							}
							sourceIndices[vi] = base + meshVertex;
						}
						if ( withVertex )
						{
							// vradstaticprops.cpp:1260: origMeshVertID is mesh-relative; add the mesh's vertexoffset.
							out->colors.SetCount( sg->numVerts );
							for ( int vi = 0; vi < sg->numVerts; ++vi )
								out->colors[vi] = vertexColors[sourceIndices[vi]];
						}
						prop.meshes.AddToTail( out );
					}
				}
			}
			base += sm->numvertices;
		}
	}
	return true;
}
static unsigned char *AlignData( unsigned char *p, unsigned char *base )
{
	size_t n = (size_t)( p - base );
	n = ( n + 511 ) & ~(size_t)511;
	return base + n;
}
bool CReSTIRStaticPropMgr::SerializeLighting()
{
	// Port: vradstaticprops.cpp:1510-1660. Win64 fix: offsets use size_t pointer differences.
	int vertexFiles = 0;
	for ( int i = 0; i < m_Props.Count(); ++i )
	{
		Prop &p = *m_Props[i];
		Model &m = *m_Models[p.lump.m_PropType];
		if ( !m.header )
			continue;
		int meshCount = p.meshes.Count();
		if ( !( p.lump.m_Flags & STATIC_PROP_NO_PER_VERTEX_LIGHTING ) )
		{
			int total = 0;
			for ( int j = 0; j < meshCount; ++j )
				total += p.meshes[j]->colors.Count();
			if ( total )
			{
				char name[64];
				V_snprintf( name, sizeof( name ), g_bHDR ? "sp_hdr_%d.vhv" : "sp_%d.vhv", i );
				CUtlBuffer b;
				b.EnsureCapacity( sizeof( HardwareVerts::FileHeader_t ) + meshCount * sizeof( HardwareVerts::MeshHeader_t ) + total * 4 + 1024 );
				Q_memset( b.Base(), 0, b.Size() );
				HardwareVerts::FileHeader_t *h = (HardwareVerts::FileHeader_t *)b.Base();
				h->m_nVersion = VHV_VERSION;
				h->m_nChecksum = m.header->checksum;
				h->m_nVertexFlags = VERTEX_COLOR;
				h->m_nVertexSize = 4;
				h->m_nVertexes = total;
				h->m_nMeshes = meshCount;
				unsigned char *d =
					AlignData( (unsigned char *)b.Base() + sizeof( *h ) + meshCount * sizeof( HardwareVerts::MeshHeader_t ), (unsigned char *)b.Base() );
				for ( int j = 0; j < meshCount; ++j )
				{
					HardwareVerts::MeshHeader_t *mh = h->pMesh( j );
					mh->m_nLod = p.meshes[j]->lod;
					mh->m_nVertexes = p.meshes[j]->colors.Count();
					mh->m_nOffset = (unsigned int)( d - (unsigned char *)b.Base() );
					for ( int k = 0; k < p.meshes[j]->colors.Count(); ++k )
					{
						ColorRGBExp32 c;
						VectorToColorRGBExp32( p.meshes[j]->colors[k], c );
						unsigned char rgba[4];
						ConvertRGBExp32ToRGBA8888( &c, rgba );
						d[0] = rgba[2];
						d[1] = rgba[1];
						d[2] = rgba[0];
						d[3] = rgba[3];
						d += 4;
					}
				}
				d = AlignData( d, (unsigned char *)b.Base() );
				if ( !ReSTIR_StageReceiverPakFile( name, b.Base(), (int)( d - (unsigned char *)b.Base() ) ) )
					return false;
				++vertexFiles;
			}
		}
	}
	// 2019 has no per-texel static-prop lighting: the engine reads the per-vertex sp_*.vhv only, and the static-prop
	// game lump carries no per-prop lightmap resolution to bake a .ppl against.
	Msg( "VRAD ReSTIR: static prop lighting: %d props, %d vertices lit (%d inside solid), %d %s files written to the pak\n",
		m_Props.Count(), m_nVerticesLit + m_nVerticesInSolid, m_nVerticesInSolid, vertexFiles, g_bHDR ? "sp_hdr_*.vhv" : "sp_*.vhv" );
	return true;
}
