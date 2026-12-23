// Included beside ClassifyWorldShadowGroup: only polygons submitted to this exact depth pass may hide props.
namespace
{
struct ShadowOcclusionStats_t
{
	unsigned builds, faces, tested, hidden;
};

// Owned by the synchronous view producer. No worker or queued draw uses the scratch buffer.
class CShadowOcclusion final : public IShadowOcclusion
{
	static constexpr int kResolution = 256;
	static constexpr int kSkyGrid = 16;
	static constexpr int kMaxVertices = 2048;
	static constexpr int kMaxPolygon = 12;
	MaskedOcclusionCulling *m_Buffer = nullptr;
	VMatrix m_Clip;
	Vector4D m_Positions[kMaxVertices];
	unsigned m_Indices[3 * kMaxVertices];
	float m_Sky[kSkyGrid][kSkyGrid];
	float m_Guard;
	int m_VertexCount, m_IndexCount;
	bool m_Ortho, m_HasSky;

	static int Tile( float x )
	{
		return int( clamp( ( x + 1.f ) * ( kSkyGrid * 0.5f ), 0.f, float( kSkyGrid - 1 ) ) );
	}

	// The sky shader discards world fragments before the last sky entry. Bound that MAX depth from above
	// across each triangle's entire footprint. Ignoring the shader's positive bias only loses occluders.
	void BoundSky( const float *p, int vertices )
	{
		memset( m_Sky, 0, sizeof( m_Sky ) );
		for ( int i = 0; i < vertices; i += 3, p += 12 )
		{
			float x0 = MIN( p[0], MIN( p[4], p[8] ) ) - m_Guard;
			float x1 = MAX( p[0], MAX( p[4], p[8] ) ) + m_Guard;
			float y0 = MIN( p[1], MIN( p[5], p[9] ) ) - m_Guard;
			float y1 = MAX( p[1], MAX( p[5], p[9] ) ) + m_Guard;
			if ( x0 > 1 || x1 < -1 || y0 > 1 || y1 < -1 ) continue;
			float z = MAX( p[2], MAX( p[6], p[10] ) );
			for ( int y = Tile( y0 ); y <= Tile( y1 ); ++y )
				for ( int x = Tile( x0 ); x <= Tile( x1 ); ++x )
					m_Sky[y][x] = MAX( m_Sky[y][x], z );
		}
	}

	// MOC compares reciprocal W. Orthographic W is constant, so encode reversed linear depth instead.
	// Both projections use the farthest depth over a whole convex polygon, never an optimistic plane fit.
	float DepthW( const Vector4D &p ) const { return m_Ortho ? 1.f / ( 2.f - p.z ) : p.w; }

	void AddFace( SurfaceHandle_t surface )
	{
		const int n = MSurf_VertCount( surface );
		if ( n < 3 || n > kMaxPolygon || !MSurf_Flags( surface ) || SurfaceHasPrims( surface ) ) return;
		const auto *world = host_state.worldbrush;
		const unsigned *indices = world->vertindices + MSurf_FirstVertIndex( surface );
		Vector2D points[kMaxPolygon], center( 0, 0 ), lo( FLT_MAX, FLT_MAX ), hi( -FLT_MAX, -FLT_MAX );
		float farW = 0, nearZ = 1;
		for ( int i = 0; i < n; ++i )
		{
			Vector4D p;
			Vector4DMultiplyPosition( m_Clip, world->vertexes[indices[i]].position, p );
			if ( !( p.z > 0 && p.z < p.w ) ) return;
			points[i].Init( p.x / p.w, p.y / p.w );
			center += points[i];
			Vector2DMin( lo, points[i], lo );
			Vector2DMax( hi, points[i], hi );
			farW = MAX( farW, DepthW( p ) );
			nearZ = MIN( nearZ, p.z );
		}
		if ( hi.x - lo.x < 4 * m_Guard || hi.y - lo.y < 4 * m_Guard ||
			lo.x > 1 || hi.x < -1 || lo.y > 1 || hi.y < -1 ) return;
		if ( m_HasSky )
		{
			for ( int y = Tile( lo.y ); y <= Tile( hi.y ); ++y )
				for ( int x = Tile( lo.x ); x <= Tile( hi.x ); ++x )
					if ( nearZ <= m_Sky[y][x] + 0.0001f ) return;
		}

		// Contract toward the centroid by at least one software pixel along *every* edge. This keeps
		// subpixel openings open even where two independent brushes meet in the reduced-resolution buffer.
		center *= 1.f / n;
		float shrink = 0, winding = 0;
		for ( int i = 0; i < n; ++i )
		{
			const Vector2D edge = points[( i + 1 ) % n] - points[i], d = center - points[i];
			float cross = edge.x * d.y - edge.y * d.x;
			float margin = m_Guard * ( fabsf( edge.x ) + fabsf( edge.y ) );
			if ( !( fabsf( cross ) > margin ) || ( i && winding * cross <= 0 ) ) return;
			winding = cross;
			shrink = MAX( shrink, margin / fabsf( cross ) );
		}
		for ( int i = 0; i < n; ++i )
		{
			const Vector2D v = points[i] + ( center - points[i] ) * shrink;
			m_Positions[m_VertexCount + i].Init( v.x * farW, v.y * farW, 0, farW );
			if ( i < 2 ) continue;
			m_Indices[m_IndexCount++] = m_VertexCount;
			m_Indices[m_IndexCount++] = m_VertexCount + i - 1;
			m_Indices[m_IndexCount++] = m_VertexCount + i;
		}
		m_VertexCount += n;
		++stats[m_Ortho].faces;
	}

public:
	ShadowOcclusionStats_t stats[2] = {};
	~CShadowOcclusion()
	{
		if ( m_Buffer ) MaskedOcclusionCulling::Destroy( m_Buffer );
	}

	bool Build( IWorldRenderList *list, unsigned long flags, const VMatrix &clip, bool ortho, int size,
		const float *skyPositions, int skyVertices ) override
	{
		if ( !r_csm_fast_path.GetBool() || r_drawworld.GetInt() != 1 || g_bTextMode || g_LostVideoMemory ||
			!( flags & DRAWWORLDLISTS_DRAW_WORLD_GEOMETRY ) || !( flags & DRAWWORLDLISTS_DRAW_SHADOWDEPTH ) )
			return false;
		VPROF_BUDGET( "ShadowMOC::Build", "Shadowmaps" );
		m_Ortho = ortho;
		m_Clip = clip;
		m_Guard = 2.f / kResolution + 3.f / size;
		m_HasSky = skyVertices > 0;
		if ( m_HasSky ) BoundSky( skyPositions, skyVertices );
		m_IndexCount = m_VertexCount = 0;
		const CMSurfaceSortList &sort = assert_cast<CWorldRenderList *>( list )->m_SortList;
		int budget = 4096;
		for ( int g = 0; g < MAX_MAT_SORT_GROUPS && budget; ++g )
		{
			if ( !( flags & ( 1 << g ) ) ) continue;
			MSL_FOREACH_GROUP_BEGIN( sort, s_DrawWorldListsToSortGroup[g], group )
			{
				if ( !budget ) break;
				IMesh *mesh;
				if ( ClassifyWorldShadowGroup( sort, group, mesh ) != WORLD_SHADOW_GROUP_MESH ) continue;
				MSL_FOREACH_SURFACE_IN_GROUP_BEGIN( sort, group, surface )
				{
					if ( !budget ) break;
					AddFace( surface );
					if ( !--budget || m_VertexCount > kMaxVertices - kMaxPolygon )
					{
						budget = 0;
						break;
					}
				}
				MSL_FOREACH_SURFACE_IN_GROUP_END()
			}
			MSL_FOREACH_GROUP_END()
		}
		if ( !m_IndexCount ) return false;
		if ( !m_Buffer )
		{
			m_Buffer = MaskedOcclusionCulling::Create();
			if ( !m_Buffer ) return false;
			m_Buffer->SetResolution( kResolution, kResolution );
		}
		m_Buffer->ClearBuffer();
		m_Buffer->RenderTriangles( m_Positions[0].Base(), m_Indices, m_IndexCount / 3, nullptr,
			MaskedOcclusionCulling::BACKFACE_NONE );
		++stats[m_Ortho].builds;
		return true;
	}

	bool Hidden( const Vector &mins, const Vector &maxs ) override
	{
		++stats[m_Ortho].tested;
		float nearW = FLT_MAX;
		Vector2D lo( FLT_MAX, FLT_MAX ), hi( -FLT_MAX, -FLT_MAX );
		for ( int i = 0; i < 8; ++i )
		{
			Vector v( i & 1 ? maxs.x + 2 : mins.x - 2, i & 2 ? maxs.y + 2 : mins.y - 2,
				i & 4 ? maxs.z + 2 : mins.z - 2 );
			Vector4D p;
			Vector4DMultiplyPosition( m_Clip, v, p );
			if ( !( p.z > 0 && p.z < p.w ) ) return false;
			const Vector2D point( p.x / p.w, p.y / p.w );
			Vector2DMin( lo, point, lo );
			Vector2DMax( hi, point, hi );
			nearW = MIN( nearW, DepthW( p ) );
		}
		if ( lo.x < -1 || hi.x > 1 || lo.y < -1 || hi.y > 1 ) return false;
		if ( m_Buffer->TestRect( lo.x - m_Guard, lo.y - m_Guard, hi.x + m_Guard, hi.y + m_Guard,
			nearW * 0.9999f ) != MaskedOcclusionCulling::OCCLUDED ) return false;
		++stats[m_Ortho].hidden;
		return true;
	}
};

CShadowOcclusion s_ShadowOcclusion;
CON_COMMAND( r_shadowmap_moc_stats, "World-depth occlusion since startup, split by projection" )
{
	for ( int i = 0; i < 2; ++i )
	{
		const auto &s = s_ShadowOcclusion.stats[i];
		Msg( "ShadowMOC %s: builds=%u faces=%u tested=%u hidden=%u\n", i ? "ortho" : "perspective",
			s.builds, s.faces, s.tested, s.hidden );
	}
}
}
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShadowOcclusion, IShadowOcclusion, ENGINE_SHADOW_OCCLUSION_VERSION,
	s_ShadowOcclusion );
