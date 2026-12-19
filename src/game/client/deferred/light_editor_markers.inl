// Draws Hammer's light assets directly into the editor camera, without registering renderable entities.

class CStudioLightMarker final : public CDefaultClientRenderable
{
public:
	bool Load( const char *path, const char *texture, const char *materialName )
	{
		if ( !filesystem->FileExists( path, "GAME" ) )
			return false;
		MDLCACHE_CRITICAL_SECTION();
		const model_t *model = modelinfo->FindOrLoadModel( path );
		const studiohdr_t *hdr = model && modelinfo->GetModelType( model ) == mod_studio ?
			modelinfo->GetStudiomodel( model ) : nullptr;
		if ( !hdr || hdr->numbones != 1 )
			return false;

		// Keep Hammer's skin legible in unlit rooms without disabling scene depth testing.
		KeyValues *keys = new KeyValues( "UnlitGeneric" );
		keys->SetString( "$basetexture", texture );
		keys->SetInt( "$model", 1 );
		keys->SetInt( "$nofog", 1 );
		keys->SetInt( "$nodebugoverride", 1 );
		m_Skin.Init( materialName, TEXTURE_GROUP_CLIENT_EFFECTS, keys );
		if ( IsErrorMaterial( m_Skin ) )
		{
			m_Skin.Shutdown();
			return false;
		}

		m_Model = model;
		m_Mins = hdr->hull_min;
		m_Maxs = hdr->hull_max;
		// Both Hammer models use this one-frame idle root. With their inverse binds it puts
		// the spot's -Y lens and the beam helper's +Z arrow on the entity's +X forward axis.
		AngleMatrix( QAngle( 0, 90, 90 ), m_RootPose );
		return true;
	}

	void Draw( const EditorLight_t &light, float scale )
	{
		m_Origin = light.origin;
		m_Angles = light.angles;
		AngleMatrix( m_Angles, m_Origin, m_Transform );
		for ( int row = 0; row < 3; ++row )
			for ( int col = 0; col < 3; ++col )
				m_Transform[row][col] *= scale;

		ModelRenderInfo_t info;
		info.origin = m_Origin;
		info.angles = m_Angles;
		info.scale = scale;
		info.pRenderable = this;
		info.pModel = m_Model;
		info.pModelToWorld = &m_Transform;
		info.flags = STUDIO_RENDER | STUDIO_NOSHADOWS | STUDIO_NOLIGHTING_OR_CUBEMAP | STUDIO_SKIP_DECALS |
			STUDIO_SKIP_FLEXES | STUDIO_DONOTMODIFYSTENCILSTATE;
		info.entity_index = -1;
		info.skin = info.body = info.hitboxset = 0;
		info.instance = MODEL_INSTANCE_INVALID;
		modelrender->DrawModelEx( info );
	}

	const model_t *GetModel() const override { return m_Model; }
	IMaterial *Skin() const { return m_Skin; }
	float Reach() const { return m_Maxs.x; }
	const Vector &GetRenderOrigin() override { return m_Origin; }
	const QAngle &GetRenderAngles() override { return m_Angles; }
	const matrix3x4_t &RenderableToWorldTransform() override { return m_Transform; }
	bool ShouldDraw() override { return true; }
	void GetRenderBounds( Vector &mins, Vector &maxs ) override { mins = m_Mins; maxs = m_Maxs; }
	bool SetupBones( matrix3x4a_t *bones, int, int, float ) override
	{
		if ( bones )
			ConcatTransforms( m_Transform, m_RootPose, bones[0] );
		return true;
	}

private:
	const model_t *m_Model = nullptr;
	CMaterialReference m_Skin;
	Vector m_Mins, m_Maxs, m_Origin;
	QAngle m_Angles;
	matrix3x4_t m_Transform, m_RootPose;
};

void LoadHammerSprite( CMaterialReference &out, const char *vmt, const char *name )
{
	KeyValues::AutoDelete keys( "Sprite" );
	if ( keys->LoadFromFile( filesystem, vmt, "GAME" ) )
	{
		// As in CEngineSprite, select the Sprite shader's alpha-blended mode, which still tests scene Z.
		keys->SetInt( "$spriterendermode", kRenderTransColor );
		out.Init( name, TEXTURE_GROUP_CLIENT_EFFECTS, keys.Detach() );
		if ( !IsErrorMaterial( out ) )
			return;
		out.Shutdown();
	}
	ExecuteOnce( Warning( "Light editor: could not load Hammer sprite %s\n", vmt ) );
}

void DrawHammerSprite( IMatRenderContext &context, IMaterial *material, const Vector &center,
	const Vector &right, const Vector &up, Color tint )
{
	IMesh *mesh = context.GetDynamicMesh( false, nullptr, nullptr, material );
	CMeshBuilder builder;
	builder.Begin( mesh, MATERIAL_QUADS, 1 );
	for ( int i = 0; i < 4; ++i )
	{
		const bool bottom = i >= 2, east = i == 1 || i == 2;
		const Vector pos = center + ( east ? right : -right ) + ( bottom ? -up : up );
		builder.Position3fv( pos.Base() );
		builder.Color4ubv( &tint[0] );
		builder.TexCoord2f( 0, east ? 1.0f : 0.0f, bottom ? 1.0f : 0.0f );
		builder.AdvanceVertex();
	}
	builder.End();
	mesh->Draw();
}

void DrawBeamDirection( IMatRenderContext &context, IMaterial *material, const EditorLight_t &light, float extent )
{
	Vector forward, right;
	AngleVectors( light.angles, &forward, &right, nullptr );
	// Extend beyond the screen-scaled model even when the authored beam is short.
	const float length = MAX( 2.5f * extent, clamp( light.radius, 32.0f, 128.0f ) );
	const Vector end = light.origin + length * forward;
	const Vector neck = end - 0.14f * length * forward;
	const Vector barb = 0.06f * length * right;
	const Color tint = light.enabled ? kAccent : kWarning;
	const Vector vertices[] = { light.origin, end, end, neck + barb, end, neck - barb };
	IMesh *mesh = context.GetDynamicMesh( false, nullptr, nullptr, material );
	CMeshBuilder builder;
	builder.Begin( mesh, MATERIAL_LINES, ARRAYSIZE( vertices ) / 2 );
	for ( const Vector &vertex : vertices )
	{
		builder.Position3fv( vertex.Base() );
		builder.Color4ubv( &tint[0] );
		builder.AdvanceVertex();
	}
	builder.End();
	mesh->Draw();
}

class CLightMarkerAssets
{
public:
	CLightMarkerAssets()
	{
		LoadHammerSprite( m_Bulb, "materials/editor/light.vmt", "deferred/editor_bulb_depth" );
		LoadHammerSprite( m_Sun, "materials/editor/light_env.vmt", "deferred/editor_sun_depth" );
		if ( !m_Models[kSpot].Load( "models/editor/spot.mdl", "models/editor/spot_sheet",
			"deferred/editor_spot_unlit" ) )
			ExecuteOnce( Warning( "Light editor: could not load the Hammer spotlight; using the bulb instead.\n" ) );
		if ( !m_Models[kBeam].Load( "models/editor/cone_helper.mdl", "models/editor/cone_helper",
			"deferred/editor_beam_unlit" ) )
			ExecuteOnce( Warning( "Light editor: could not load the Hammer beam helper; using the bulb instead.\n" ) );
		m_DirectionMaterial.Init( RenderUtil_GetDebugMaterial( kDebugMaterialWireframe ) );
	}

	float ModelReach( const EditorLight_t &light ) const
	{
		const int model = ModelIndex( light );
		return model >= 0 ? m_Models[model].Reach() : 0.0f;
	}

	void Draw( const CViewSetup &camera, const CEditorProjection &projection )
	{
		const auto &lights = LightEditor::Lights();
		if ( lights.IsEmpty() )
			return;
		const int selected = LightEditor::Selected();
		Vector right, up;
		AngleVectors( camera.angles, nullptr, &right, &up );
		CMatRenderContextPtr context( materials );

		// Opaque models contribute depth before the translucent icons are drawn.
		if ( ( m_Models[kSpot].Skin() || m_Models[kBeam].Skin() ) && !modelrender->IsForcedMaterialOverride() )
		{
			MDLCACHE_CRITICAL_SECTION();
			float savedColor[3];
			render->GetColorModulation( savedColor );
			const float savedBlend = render->GetBlend();
			int currentModel = -1;
			render->SetBlend( 1.0f );
			for ( const auto &light : lights )
			{
				const int model = ModelIndex( light );
				ScreenPoint_t center;
				if ( model < 0 || !ProjectVisible( projection, camera, light, center ) )
					continue;
				if ( model != currentModel )
				{
					modelrender->ForcedMaterialOverride( m_Models[model].Skin() );
					currentModel = model;
				}
				const Color tint = light.enabled ?
					( light.id == selected ? Color( 183, 255, 146 ) : Color( 255, 255, 255 ) ) :
					( light.id == selected ? Color( 211, 137, 98 ) : Color( 125, 125, 125 ) );
				const float rgb[] = { static_cast<float>( tint.r() ) / 255.0f, static_cast<float>( tint.g() ) / 255.0f,
					static_cast<float>( tint.b() ) / 255.0f };
				render->SetColorModulation( rgb );
				const float extent = projection.MarkerExtent( center, projection.MarkerRadius( center, light ) );
				m_Models[model].Draw( light, extent / kMarkerHalfExtent );
			}
			modelrender->ForcedMaterialOverride( nullptr );
			render->SetColorModulation( savedColor );
			render->SetBlend( savedBlend );
		}

		for ( const auto &light : lights )
		{
			const bool hasModel = ModelIndex( light ) >= 0;
			const bool beamGuide = light.id == selected && light.IsBeam();
			if ( hasModel && !beamGuide )
				continue;
			IMaterial *material = light.IsDirectional() && m_Sun ? m_Sun : m_Bulb;
			ScreenPoint_t center;
			if ( !( material || beamGuide ) || !ProjectVisible( projection, camera, light, center ) )
				continue;
			const float extent = projection.MarkerExtent( center, projection.MarkerRadius( center, light ) );
			if ( beamGuide )
				DrawBeamDirection( *context, m_DirectionMaterial, light, extent );
			if ( hasModel || !material )
				continue;
			const float peak = MAX( 1.0f, MAX( light.color.x, MAX( light.color.y, light.color.z ) ) );
			const Color tint = !light.enabled ? Color( 115, 115, 115, 185 ) :
				( light.IsDirectional() ? Color( 255, 255, 255, 255 ) : LightColor( light.color * ( 255.0f / peak ), 48 ) );
			// Put the quad on the camera-facing edge used by Visible, keeping wall- or ceiling-mounted lights legible.
			const float bias = MIN( kMarkerHalfExtent / ( light.origin - camera.origin ).Length(),
				1.0f - ( camera.zNear + 0.01f ) / center.depth );
			const Vector origin = light.origin + ( camera.origin - light.origin ) * bias;
			DrawHammerSprite( *context, material, origin, right * ( ( 1.0f - bias ) * extent ),
				up * ( ( 1.0f - bias ) * extent ), tint );
		}
	}

private:
	enum { kSpot, kBeam, kModelCount };

	int ModelIndex( const EditorLight_t &light ) const
	{
		const int model = light.IsBeam() ? kBeam : light.IsSpot() ? kSpot : -1;
		return model >= 0 && m_Models[model].Skin() ? model : -1;
	}

	static bool ProjectVisible( const CEditorProjection &projection, const CViewSetup &camera,
		const EditorLight_t &light, ScreenPoint_t &center )
	{
		return projection.Project( light.origin, center ) && center.depth > camera.zNear + 0.01f &&
			center.depth < camera.zFar && projection.OnScreen( center, Unit( 64 ) ) && LightEditor::Visible( light );
	}

	CStudioLightMarker m_Models[kModelCount];
	CMaterialReference m_Bulb, m_Sun, m_DirectionMaterial;
};
