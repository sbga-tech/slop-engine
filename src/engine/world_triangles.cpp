// Expose the rendered world tessellation and original blend values for load-time placement.
#include "render_pch.h"
#include "disp.h"
#include "engine/iworldtriangles.h"
#include "modelloader.h"

class CEngineWorldTriangles final : public IEngineWorldTriangles
{
public:
	void GetWorldTriangles( CUtlVector<WorldTriangle_t> &tris ) override;
};

static CEngineWorldTriangles s_WorldTriangles;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CEngineWorldTriangles, IEngineWorldTriangles,
    ENGINE_WORLD_TRIANGLES_INTERFACE_VERSION, s_WorldTriangles );

void CEngineWorldTriangles::GetWorldTriangles( CUtlVector<WorldTriangle_t> &tris )
{
	const auto &model = host_state.worldmodel->brush;
	auto &world = *host_state.worldbrush;
	for ( int i = 0; i < model.nummodelsurfaces; ++i )
	{
		SurfaceHandle_t surface = SurfaceHandleFromIndex( model.firstmodelsurface + i );
		if ( surface->pDispInfo )
			continue;
		const int first = MSurf_FirstVertIndex( surface );
		const int count = MSurf_VertCount( surface );
		for ( int j = 2; j < count; ++j )
		{
			auto &tri = tris[tris.AddToTail()];
			tri.m_pMaterial = MSurf_TexInfo( surface )->material;
			tri.m_bDisplacement = 0;
			tri.m_nAlpha[0] = tri.m_nAlpha[1] = tri.m_nAlpha[2] = 255;
			tri.m_vecPos[0] = world.vertexes[world.vertindices[first]].position;
			tri.m_vecPos[1] = world.vertexes[world.vertindices[first + j - 1]].position;
			tri.m_vecPos[2] = world.vertexes[world.vertindices[first + j]].position;
		}
	}

	if ( !world.numDispInfos )
		return;
	// The render vertices omit alpha. Walk in lump order, as in DispInfo_CreateFromMap.
	CMapLoadHelper::Init( host_state.worldmodel, host_state.worldmodel->szPathName );
	{
		CMapLoadHelper lump( LUMP_DISP_VERTS );
		const auto *verts = reinterpret_cast<const CDispVert *>( lump.LumpBase() );
		for ( int i = 0; i < world.numDispInfos; ++i )
		{
			auto *disp = static_cast<CDispInfo *>( DispInfo_IndexArray( world.hDispInfos, i ) );
			IMaterial *material = MSurf_TexInfo( disp->GetParent() )->material;
			for ( int j = 0; j < disp->m_nIndices; j += 3 )
			{
				auto &tri = tris[tris.AddToTail()];
				tri.m_pMaterial = material;
				tri.m_bDisplacement = 1;
				for ( int k = 0; k < 3; ++k )
				{
					const int v = disp->m_Indices[j + k] - disp->m_iVertOffset;
					tri.m_vecPos[k] = disp->m_Verts[v].m_vPos;
					tri.m_nAlpha[k] = static_cast<uint8>( RoundFloatToInt( verts[v].m_flAlpha ) );
				}
			}
			verts += disp->NumVerts();
		}
	}
	CMapLoadHelper::Shutdown();
}
