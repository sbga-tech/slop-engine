// Effect material instances and main-view resource/history policy (included by screenspace_dx12.cpp).
constexpr float kViewModelDepth = 0.1f;
constexpr int kLocalContacts = 4;
const char *const kContactTextures[] = { "g_ScreenContactShadow", "g_ScreenLocalContact0", "g_ScreenLocalContact1",
	"g_ScreenLocalContact2", "g_ScreenLocalContact3" };

// The render-target owner lives past the client tier globals. Use the interface that registered the callback.
IMaterialSystem *s_pEffectMaterialSystem = nullptr;

template <int N> struct EffectMaterial
{
	IMaterial *material = nullptr;
	IMaterialVar *vars[N]{};

	void Init( IMaterialSystem &system, const char *name, KeyValues *values )
	{
		material = system.CreateMaterial( name, values );
		if ( material && material->IsErrorMaterial() )
			Release();
	}

	void CacheVars( const char *const ( &names )[N] )
	{
		if ( !material )
			return;
		for ( int i = 0; i < N; ++i )
		{
			bool found;
			vars[i] = material->FindVar( names[i], &found );
			Assert( found );
		}
	}

	void Release()
	{
		if ( material )
		{
			material->DecrementReferenceCount();
			material = nullptr;
		}
	}

	void Vec( int i, const float *value ) const { vars[i]->SetVecValue( value, 4 ); }
	void Int( int i, int value ) const { vars[i]->SetIntValue( value ); }
	void Mat( int i, const VMatrix &value ) const { vars[i]->SetMatrixValue( value ); }
	void Tex( int i, ITexture *value ) const { vars[i]->SetTextureValue( value ); }
};

enum ContactVar { ContactDepth, ContactOutput, ContactLight, ContactWave, ContactVisual, ContactRange, ContactSize };
const char *const kContactVars[] = { "$depth", "$output", "$light", "$wave", "$visual", "$range", "$size" };
enum MeasureVar
{
	MeasureColor, MeasureDepth, MeasureNormal, MeasureAlbedo, MeasureCookie, MeasureCookieFrame, MeasurePrevious,
	MeasureOutput, MeasureInverse, MeasureProjection, MeasureViewport, MeasureEye, MeasureSettings, MeasureIndex, MeasureMSAA
};
const char *const kMeasureVars[] = {
	"$color", "$depth", "$normal", "$albedo", "$cookie", "$cookieframe", "$previous", "$output",
	"$cliptoworld", "$worldtoclip", "$viewport", "$eyeexposure", "$settings", "$lightindex", "$msaa",
};
enum BounceVar { BounceDepth, BounceNormal, BounceAlbedo, BounceMeasure, BounceInverse, BounceViewport, BounceEye, BounceMSAA };
const char *const kBounceVars[] = {
	"$depth", "$normal", "$albedo", "$measurement", "$cliptoworld", "$viewport", "$eyeexposure", "$msaa",
};
enum VolumeVar
{
	VolumeSceneDepth, VolumeScatter, VolumeDepth, VolumeMotion, VolumeHistory, VolumeInverse, VolumePreviousClip,
	VolumeViewport, VolumeEye, VolumeForward, VolumeSceneZ, VolumeMedium, VolumeSun, VolumeBeam, VolumeControl,
	VolumeOutputScale, VolumeQuarter
};

const char *const kVolumeVars[] = {
    "$scenedepth",
    "$scatter",
    "$depth",
    "$motion",
    "$history",
    "$cliptoworld",
    "$previousclip",
    "$viewport",
    "$eye",
    "$forward",
    "$scenez",
    "$medium",
    "$sunmedium",
    "$beammedium",
    "$control",
    "$outputscale",
    "$quarter",
};

enum DeferredVar
{
	DeferredNormals,
	DeferredSpecular,
	DeferredAlbedo,
	DeferredDepth,
	DeferredEnvironment,
	DeferredReflectionMask,
	DeferredReceiver,
	DeferredInverse,
	DeferredViewport,
	DeferredEye
};

const char *const kDeferredVars[] = {
    "$normals",
    "$specular",
    "$albedo",
    "$scenedepth",
    "$environment",
    "$reflectionmask",
    "$receiver",
    "$cliptorelative",
    "$viewport",
    "$eye",
};

// Main-view producer owns these objects; ordered draw packets retain the textures independently.
EffectMaterial<ARRAYSIZE( kContactVars )> s_ContactMaterial;
EffectMaterial<ARRAYSIZE( kMeasureVars )> s_BounceMeasure;
EffectMaterial<ARRAYSIZE( kBounceVars )> s_BounceApply[2];
EffectMaterial<ARRAYSIZE( kVolumeVars )> s_VolumePass[3];
EffectMaterial<ARRAYSIZE( kDeferredVars )> s_DeferredLighting;
uint64 s_EffectMaterialVarGeneration;

struct EffectCamera
{
	VMatrix worldToClip, clipToWorld;
	Vector eye, forward;
	float viewport[4];
	uint32 samples;
};
EffectCamera s_MainCamera, s_ContactCamera, s_PreviousVolumeCamera;
int s_MainCameraFrame = -1, s_ContactCopyFrame = -1, s_BounceFrame = -1, s_VolumeHistoryFrame = -1;
bool s_ContactCopyHasHands = false, s_ContactOpen = false, s_ContactReplay = false, s_ContactsPublished = false;
uint32 s_PublishedMaskBits = 0;
float s_ContactRange[4];
RenderPassStateDX12 s_ContactPreviousPass;
ITexture *s_ContactDepth, *s_ContactMasks[ARRAYSIZE( kContactTextures )];
ITexture *s_VolumeScatter, *s_VolumeDepth, *s_VolumeHistory[2];
DX12VolumetricSettings s_PreviousVolumeSettings;
int s_VolumeIndex = 0;

struct BounceHistory
{
	ITexture *textures[2]{};
	int frame = -1;
	uint32 identity = 0;
	int current = 0;
};
BounceHistory s_BounceHistory[DX12_PBR_RESERVED_FLASHLIGHTS];
int s_BounceCount = 0;

bool CaptureCamera( IMatRenderContext &context, const SceneTargets &scene, EffectCamera &camera,
	const Vector &eye, const Vector &forward )
{
	int x, y, width, height;
	context.GetViewport( x, y, width, height );
	if ( !scene.depth || context.GetRenderTarget() || x < 0 || y < 0 ||
		width <= 0 || height <= 0 || x + width > scene.width || y + height > scene.height )
		return false;
	camera.eye = eye;
	camera.forward = forward;
	camera.viewport[0] = static_cast<float>( x );
	camera.viewport[1] = static_cast<float>( y );
	camera.viewport[2] = static_cast<float>( width );
	camera.viewport[3] = static_cast<float>( height );
	camera.samples = scene.sampleCount;
	VMatrix projection, viewMatrix;
	context.GetMatrix( MATERIAL_PROJECTION, &projection );
	context.GetMatrix( MATERIAL_VIEW, &viewMatrix );
	MatrixMultiply( projection, viewMatrix, camera.worldToClip );
	float jitterX, jitterY;
	UpscalerDX12_RasterJitter( jitterX, jitterY );
	const float shiftX = ( 1.f + 2.f * jitterX ) / width;
	const float shiftY = ( 1.f + 2.f * jitterY ) / height;
	for ( int i = 0; i < 4; ++i )
	{
		camera.worldToClip[0][i] += shiftX * camera.worldToClip[3][i];
		camera.worldToClip[1][i] -= shiftY * camera.worldToClip[3][i];
	}
	return MatrixInverseGeneral( camera.worldToClip, camera.clipToWorld );
}

void ReleaseEffectTarget( ITexture *&target )
{
	if ( target )
	{
		target->DecrementReferenceCount();
		target = nullptr;
	}
}

bool EnsureTarget( ITexture *&target, const char *name, int width, int height, ImageFormat format,
	uint32 flags = 0, MaterialRenderTargetDepth_t depth = MATERIAL_RT_DEPTH_NONE, uint32 textureFlags = 0 )
{
	if ( target && target->GetActualWidth() == width && target->GetActualHeight() == height )
		return true;
	// First use is in a game frame, after the engine closed the startup allocation phase for the session.
	s_pEffectMaterialSystem->ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly();
	s_pEffectMaterialSystem->BeginRenderTargetAllocation();
	ITexture *next = s_pSceneSystem->CreateRenderTarget( { name, width, height, RT_SIZE_LITERAL, format, depth,
		TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | textureFlags, 0, flags } );
	if ( next != target )
	{
		if ( next )
			next->IncrementReferenceCount();
		ReleaseEffectTarget( target );
		target = next;
	}
	s_pEffectMaterialSystem->EndRenderTargetAllocation();
	s_pEffectMaterialSystem->FinishRenderTargetAllocation();
	return target != nullptr;
}

// Also the material release callback (MaterialBufferReleaseFunc_t): every change kind invalidates the history.
void InvalidateEffectHistory( int /* nChangeFlags */ = 0 )
{
	s_MainCameraFrame = s_ContactCopyFrame = s_BounceFrame = s_VolumeHistoryFrame = -1;
	for ( auto &history : s_BounceHistory )
		history.frame = -1;
}

struct ContactInputs
{
	float viewport[4];
	uint32 ids[kLocalContacts];
	uint32 flags[4]; // any mask, sun, debug, reserved
};
static_assert( sizeof( ContactInputs ) == 48, "DX12ContactInputs cbuffer layout" );

void ClearContactInputs( IMatRenderContextDX12 &native )
{
	if ( !s_ContactsPublished )
		return;
	native.SetSceneConstants( MakeStringToken( "DX12ContactInputs" ), nullptr, 0 );
	for ( int i = 0; i < ARRAYSIZE( kContactTextures ); ++i )
		if ( s_PublishedMaskBits & ( 1u << i ) )
			native.SetSceneTexture( MakeStringToken( kContactTextures[i] ), nullptr );
	s_ContactsPublished = false;
	s_PublishedMaskBits = 0;
}

void CopyContactDepth( ID3D12GraphicsCommandList *list, ID3D12Device *, ID3D12Resource *const *textures,
	uint32, const void * ) noexcept
{
	list->CopyResource( textures[1], textures[0] );
}

bool DispatchContactMask( IMatRenderContextDX12 &native, int slot, const Vector4D &light )
{
	const auto &camera = s_ContactCamera;
	const int viewport[]{ static_cast<int>( camera.viewport[2] ), static_cast<int>( camera.viewport[3] ) };
	const int origin[]{ 0, 0 };
	Vector4D clip;
	Vector4DMultiply( camera.worldToClip, light, clip );
	constexpr float kMinimumW = 0.000002f * 64.f;
	if ( fabsf( clip.w ) < kMinimumW )
		clip.w = clip.w < 0.f ? -kMinimumW : kMinimumW;
	const auto list = Bend::BuildDispatchList( clip.Base(), viewport, origin, viewport, false, 64 );
	if ( !list.DispatchCount ||
		!EnsureTarget( s_ContactMasks[slot], CFmtStr( "_rt_BendContact%d", slot ), viewport[0], viewport[1],
			IMAGE_FORMAT_R32F, RenderTargetDescDX12::AllowUAV ) )
		return false;

	const float visual[] = { r_contactshadows_surface_thickness.GetFloat(), r_contactshadows_edge_threshold.GetFloat(),
		r_contactshadows_contrast.GetFloat(), static_cast<float>( kContactSteps[r_contactshadows_quality.GetInt()] ) };
	const float size[] = { camera.viewport[2], camera.viewport[3], static_cast<float>( camera.samples ), 0.f };
	s_ContactMaterial.Tex( ContactDepth, s_ContactDepth );
	s_ContactMaterial.Tex( ContactOutput, s_ContactMasks[slot] );
	s_ContactMaterial.Vec( ContactLight, list.LightCoordinate_Shader );
	s_ContactMaterial.Vec( ContactVisual, visual );
	s_ContactMaterial.Vec( ContactRange, s_ContactRange );
	s_ContactMaterial.Vec( ContactSize, size );
	for ( int i = 0; i < list.DispatchCount; ++i )
	{
		const auto &wave = list.Dispatch[i];
		const float offsets[] = { static_cast<float>( wave.WaveOffset_Shader[0] ),
			static_cast<float>( wave.WaveOffset_Shader[1] ), camera.viewport[0], camera.viewport[1] };
		s_ContactMaterial.Vec( ContactWave, offsets );
		native.Dispatch( s_ContactMaterial.material, wave.WaveCount[0], wave.WaveCount[1], wave.WaveCount[2] );
	}
	native.SetSceneTexture( MakeStringToken( kContactTextures[slot] ), s_ContactMasks[slot] );
	s_PublishedMaskBits |= 1u << slot;
	return true;
}

void PublishContactInputs( IMatRenderContextDX12 &native, bool haveDepth )
{
	ContactInputs inputs{};
	memcpy( inputs.viewport, s_ContactCamera.viewport, sizeof( inputs.viewport ) );
	inputs.flags[2] = r_contactshadows_debug.GetBool();
	if ( haveDepth )
	{
		if ( const auto *lightingView = ShadowMapsDX12_CurrentLightingView() )
		{
			const auto &constants = lightingView->constants;
			const uint32 flags = constants.cShadowView1[3];
			if ( !( flags & DX12_SHADOW_VIEW_UNSHADOWED ) )
			{
				if ( flags & DX12_SHADOW_VIEW_HAS_SUN )
				{
					const float *sun = constants.cSunTravel;
					inputs.flags[1] = DispatchContactMask( native, 0, Vector4D( -sun[0], -sun[1], -sun[2], 0.f ) );
				}
				// ABI 7 records carry no light id, so a view-local contact mask cannot be matched to the light that
				// reads it; the sun mask above and the depth prepass stay.
			}
		}
	}
	inputs.flags[0] = s_PublishedMaskBits != 0;
	if ( inputs.flags[0] || inputs.flags[2] )
	{
		native.SetSceneConstants( MakeStringToken( "DX12ContactInputs" ), &inputs, sizeof( inputs ) );
		s_ContactsPublished = true;
	}
}

void CacheEffectMaterialVars()
{
	s_ContactMaterial.CacheVars( kContactVars );
	s_BounceMeasure.CacheVars( kMeasureVars );
	for ( auto &pass : s_BounceApply )
		pass.CacheVars( kBounceVars );
	for ( auto &pass : s_VolumePass )
		pass.CacheVars( kVolumeVars );
	s_DeferredLighting.CacheVars( kDeferredVars );
	s_EffectMaterialVarGeneration = s_pSceneSystem->GetMaterialVarGeneration();
}

void InitEffectMaterials( IMaterialSystem &system )
{
	s_ContactMaterial.Init( system, "dx12/contact_shadow", new KeyValues( "DX12_ContactShadow" ) );
	s_BounceMeasure.Init( system, "dx12/bounce_measure", new KeyValues( "DX12_FlashlightBounceMeasure" ) );
	for ( int i = 0; i < ARRAYSIZE( s_BounceApply ); ++i )
	{
		KeyValues *values = new KeyValues( "DX12_FlashlightBounceApply" );
		values->SetInt( "$viewmodel", i );
		s_BounceApply[i].Init( system, CFmtStr( "dx12/bounce_apply%d", i ), values );
	}
	for ( int i = 0; i < ARRAYSIZE( s_VolumePass ); ++i )
	{
		KeyValues *values = new KeyValues( "DX12_Volumetrics" );
		values->SetInt( "$pass", i );
		s_VolumePass[i].Init( system, CFmtStr( "dx12/volume%d", i ), values );
	}
	s_DeferredLighting.Init( system, "dx12/pbr_deferred", new KeyValues( "DX12_PBRDeferred" ) );
	s_pEffectMaterialSystem = &system;
	CacheEffectMaterialVars();
	system.AddReleaseFunc( InvalidateEffectHistory );
}

void ReleaseEffectMaterials()
{
	s_pEffectMaterialSystem->RemoveReleaseFunc( InvalidateEffectHistory );
	s_pEffectMaterialSystem = nullptr;
	// Materials may already be uncached. Release the owned references without accessing cached shader vars.
	s_ContactMaterial.Release();
	ReleaseEffectTarget( s_ContactDepth );
	for ( auto &mask : s_ContactMasks )
		ReleaseEffectTarget( mask );
	s_BounceMeasure.Release();
	for ( auto &pass : s_BounceApply )
		pass.Release();
	for ( auto &history : s_BounceHistory )
		for ( auto &target : history.textures )
			ReleaseEffectTarget( target );
	for ( auto &pass : s_VolumePass )
		pass.Release();
	s_DeferredLighting.Release();
	ReleaseEffectTarget( s_VolumeScatter );
	ReleaseEffectTarget( s_VolumeDepth );
	for ( auto &target : s_VolumeHistory )
		ReleaseEffectTarget( target );
	InvalidateEffectHistory();
}
