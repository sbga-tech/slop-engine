//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: DX12 client-owned post-processing targets, materials and pass chain.
//
//===========================================================================//
#include "cbase.h"
#include "postprocess_dx12.h"
#include "upscaler_dx12.h"
#include "motionvectors_dx12.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "materialsystem/itexture.h"
#include "shaderapi/ishaderapidx12.h"
#include "tier0/icommandline.h"
#include "tier1/interface.h"
#include "tier1/keyvalues.h"
#include "fmtstr.h"
#include "renderparm.h"
#include "../../materialsystem/stdshaders_dx12/cpp/dx12_effect_passes.h"

#include <cmath>
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/strict_warnings.h"
#include "tier0/memdbgon.h"

namespace
{
using namespace DX12EffectPasses;

enum CompositeVar_t
{
	COMPOSITE_SCENE,
	COMPOSITE_BLOOM,
	COMPOSITE_FLARE,
	COMPOSITE_GLARE,
	COMPOSITE_DIRT,
	COMPOSITE_AWB,
	COMPOSITE_PREFILTER,
	COMPOSITE_BLOOM_ENABLED,
	COMPOSITE_FLARE_ENABLED,
	COMPOSITE_GLARE_ENABLED,
	COMPOSITE_DIRT_ENABLED,
	COMPOSITE_OUT_SCALE,
	COMPOSITE_PEAK,
	COMPOSITE_DEBUG_VIEW,
	COMPOSITE_PARAMS0,
	COMPOSITE_PARAMS1,
	COMPOSITE_LENS,
	COMPOSITE_CAMERA,
	COMPOSITE_SENSOR,
	COMPOSITE_AWB_PARAMS,
	COMPOSITE_VIEW_RECT,
	COMPOSITE_BODYCAM,
	COMPOSITE_OUTPUT,
	COMPOSITE_CONTRAST,
	COMPOSITE_FINISH,
	COMPOSITE_NOISE,
	COMPOSITE_VIGNETTE,
	COMPOSITE_CONTROLLER,
	COMPOSITE_VOMIT,
	COMPOSITE_VOMIT_COLOR1,
	COMPOSITE_VOMIT_COLOR2,
	COMPOSITE_VAR_COUNT
};

static const char *const s_CompositeVarNames[COMPOSITE_VAR_COUNT] =
{
	"$scene", "$bloom", "$flare", "$glare", "$dirt", "$awb", "$prefilter", "$bloomenabled", "$flareenabled", "$glareenabled",
	"$dirtenabled", "$outscale", "$peak", "$debugview", "$params0", "$params1", "$lens", "$camera", "$sensor",
	"$awbparams", "$viewrect", "$bodycam", "$output", "$contrast", "$finish", "$noise", "$vignette",
	"$controller", "$vomit", "$vomitcolor1", "$vomitcolor2"
};


enum PostComputeVar_t
{
	POST_SOURCE,
	POST_DESTINATION,
	POST_AUXILIARY,
	POST_MIPS,
	POST_SIZES,
	POST_PARAMS0,
	POST_PARAMS1,
	POST_COMPUTE_VAR_COUNT
};

static const char *const s_PostComputeVarNames[POST_COMPUTE_VAR_COUNT] =
{
	"$source", "$destination", "$auxiliary", "$mips", "$sizes", "$params0", "$params1"
};

static const char *const s_PostPassNames[PostPassCount] =
{
	"downsample", "upsample", "flare_threshold", "flare", "kawase_down", "kawase_up", "glare",
	"bloom_first", "glare_reduce", "awb", "jpeg", "dof", "dof_msaa", "flare_threshold_kawase",
	"downsample_tiled", "bloom_first_tiled", "upsample_tiled", "kawase_round_trip", "glare_tiled"
};

enum RcasVar_t
{
	RCAS_BASE_TEXTURE,
	RCAS_SHARPNESS,
	RCAS_NORM_SCALE,
	RCAS_TEXEL_SIZE,
	RCAS_VAR_COUNT
};

static const char *const s_RcasVarNames[RCAS_VAR_COUNT] =
{
	"$basetexture", "$sharpness", "$normscale", "$texelsize"
};

struct PostMaterial_t
{
	CMaterialReference m_Material;
	const char *const *m_pVarNames = nullptr;
	unsigned int m_nVarTokens[COMPOSITE_VAR_COUNT] = {};
};

struct PostPassGeometry
{
	Extent m_SourceSize, m_DestinationSize;
	int m_SourceMip, m_DestinationMip;
	Extent m_Source, m_Destination;
	GroupCount m_Groups;
};

struct PostComputePass
{
	PostPass m_Pass = PostDownsample;
	// Reused passes cache their two footprints separately (mip zero and higher levels).
	PostPassGeometry m_Geometry[2] = {};
};

struct PostImage
{
	ITexture *texture = nullptr;
	int mip = 0;
};

// Target setup owns the material references; the ordered post producer updates the pass layouts.
static IMaterialSystemDX12 *s_pPostSystem = nullptr;
static PostMaterial_t s_PostComputeMaterials[PostPassCount];

// MagicBloom's layered bloom on Froyok's pyramid: eight levels, the first at half resolution. Level n lives in mip n + 1
// of the bloom targets.
const int kBloomLevels = 8;
// Max reduction writes 16x16 component bounds, then their global maximum to mip 4.
const int kGlareBoundsSize = 16;
const int kGlareBoundsMip = 4;

static bool s_bDX12 = false;
static bool s_bRenderTargetsReady = false;
static bool s_bMaterialsReady = false;
static CTextureReference s_PostScene;
static CTextureReference s_BloomDown;
static CTextureReference s_BloomUp;
static bool s_bRebaseBloom = false;
static CTextureReference s_FlareInput;
static CTextureReference s_Flare;
static CTextureReference s_Glare;
static CTextureReference s_GlareBounds;
static CTextureReference s_AwbState[2];
static int s_nAwbState = 0;
static bool s_bAwbStateValid = false;
static bool s_bAwbBodycam = false;
static CTextureReference s_Composite;
// Created by the frame producer. Replacing the backing format drains queued uses of the named targets.
static CTextureReference s_PackedComposite, s_PackedGrade;
static int s_PackedRequest = 0;
static const ImageFormat kPostFormats[] = {
	IMAGE_FORMAT_RGBA16161616F, IMAGE_FORMAT_RGBA1010102, IMAGE_FORMAT_R11G11B10F, IMAGE_FORMAT_RGBA8888
};
static CTextureReference s_LensDirt;
static PostComputePass s_BloomFirst{ PostBloomFirst };
static PostComputePass s_BloomFirstTiled{ PostBloomFirstTiled };
static PostComputePass s_BloomDownsampleTiled[kBloomLevels - 1];
static PostComputePass s_BloomUpsampleTiled[kBloomLevels - 1];
static PostComputePass s_BloomDownsample[kBloomLevels - 1];
static PostComputePass s_BloomUpsample[kBloomLevels - 1];
static PostComputePass s_FlareThreshold{ PostFlareThreshold };
static PostComputePass s_FlareInputBlurDown{ PostKawaseDown };
static PostComputePass s_FlareThresholdKawase{ PostFlareThresholdKawase };
static PostComputePass s_FlareInputBlurUp{ PostKawaseUp };
static PostComputePass s_FlareMaterial{ PostFlare };
static PostComputePass s_FlareBlurDown{ PostKawaseDown };
static PostComputePass s_FlareBlurUp{ PostKawaseUp };
static PostComputePass s_FlareRoundTrip{ PostKawaseRoundTrip };
static PostComputePass s_GlareMaterial{ PostGlare };
static PostComputePass s_GlareTiled{ PostGlareTiled };
static PostComputePass s_GlareReduce{ PostGlareReduce };
static PostComputePass s_AwbReduce{ PostAwb };
static PostMaterial_t s_CompositeMaterial;
static PostComputePass s_BodycamJpeg{ PostJpeg };
static PostComputePass s_DOFInput{ PostDof };
static PostMaterial_t s_RcasMaterial;
static IShaderAPIDX12 *s_pShaderAPIDX12 = nullptr;

static IMaterialVar *GetPostVar( PostMaterial_t &material, int nVar )
{
	Assert( material.m_Material.IsValid() );
	Assert( nVar >= 0 && nVar < ARRAYSIZE( material.m_nVarTokens ) );
	Assert( material.m_nVarTokens[nVar] != 0 );
	// Keep the token, not the IMaterialVar*: FindVarFast revalidates its index after a material reload.
	IMaterialVar *pVar = material.m_Material->FindVarFast( material.m_pVarNames[nVar], &material.m_nVarTokens[nVar] );
	AssertMsg1( pVar, "Missing required DX12 post-processing variable %s", material.m_pVarNames[nVar] );
	return pVar;
}

static void SetInt( PostMaterial_t &material, int nVar, int value )
{
	GetPostVar( material, nVar )->SetIntValue( value );
}

static void SetFloat( PostMaterial_t &material, int nVar, float value )
{
	GetPostVar( material, nVar )->SetFloatValue( value );
}

static void SetVector4( PostMaterial_t &material, int nVar, const float *value )
{
	GetPostVar( material, nVar )->SetVecValue( value, 4 );
}

static void SetTexture( PostMaterial_t &material, int nVar, ITexture *pTexture )
{
	GetPostVar( material, nVar )->SetTextureValue( pTexture );
}

static bool MaterialValid( PostMaterial_t &material )
{
	return material.m_Material.IsValid() && !material.m_Material->IsErrorMaterial();
}

static void CreateMaterial( PostMaterial_t &material, IMaterialSystem *pMaterialSystem, const char *pName,
	KeyValues *pKeyValues, const char *const *pVarNames, int nVarCount )
{
	IMaterial *pMaterial = pMaterialSystem->CreateMaterial( pName, pKeyValues );
	material.m_Material.Init( pMaterial );
	// CreateMaterial returns one reference; CMaterialReference now owns the retained reference.
	if ( pMaterial )
		pMaterial->DecrementReferenceCount();
	material.m_pVarNames = pVarNames;
	if ( !MaterialValid( material ) )
	{
		Warning( "DX12 post: material %s failed to load\n", pName );
		return;
	}

	Assert( nVarCount <= ARRAYSIZE( material.m_nVarTokens ) );
	// Render-target initialization is main-side. Prime every shader parameter before queuing any pass,
	// including parameters used only by disabled bloom/lens/sharpen branches.
	for ( int i = 0; i < nVarCount; ++i )
	{
		IMaterialVar *pVar = material.m_Material->FindVarFast( pVarNames[i], &material.m_nVarTokens[i] );
		AssertMsg1( pVar, "Missing required DX12 post-processing variable %s", pVarNames[i] );
		(void)pVar;
	}
}

static int DisplayStatus()
{
	return s_pShaderAPIDX12 ? s_pShaderAPIDX12->HdrDisplayStatus() : 0;
}

static int DisplayNits( int status )
{
	return MAX( 80, SHADERAPIDX12_HDR_DISPLAY_MAX_NITS( status ) );
}

// Compact bloom starts at the full-size chain's logical mip 1.
static int NativePostMip( ITexture *pTexture, int nMip )
{
	if ( s_bRebaseBloom && ( pTexture == static_cast<ITexture *>( s_BloomDown ) ||
		pTexture == static_cast<ITexture *>( s_BloomUp ) ) )
	{
		Assert( nMip > 0 );
		return nMip - 1;
	}
	return nMip;
}

static IMatRenderContextDX12 *PostComputeContext( IMatRenderContext *context )
{
	if ( !s_pPostSystem )
		return nullptr;
	auto *native = s_pPostSystem->QueryRenderContext( context, MATRENDERCONTEXT_DX12_INTERFACE_VERSION );
	Assert( native );
	return native;
}

static Extent PostTextureExtent( ITexture *texture )
{
	return { static_cast<uint32>( texture->GetActualWidth() ), static_cast<uint32>( texture->GetActualHeight() ) };
}

// Fixed-phase 2:1 filters can share the hardware-filtered taps without changing the sampling lattice.
static bool IsExactHalf( Extent fine, Extent coarse )
{
	return fine.width == 2 * coarse.width && fine.height == 2 * coarse.height;
}

// Extra image is u1 for first bloom, t1 for upsample/glare/AWB/local contrast, and absent otherwise.
static void RunPostPass( IMatRenderContextDX12 &native, PostComputePass &pass,
    PostImage source, PostImage destination, float p0, float p1, int texelScale = 1, PostImage extra = {},
    const float *params1 = nullptr, const float *params0 = nullptr )
{
	const PostPass type = pass.m_Pass;
	const int srcMip = NativePostMip( source.texture, source.mip );
	const int dstMip = NativePostMip( destination.texture, destination.mip );
	const Extent srcSize = PostTextureExtent( source.texture );
	const Extent dstSize = source.texture == destination.texture ? srcSize : PostTextureExtent( destination.texture );
	const int slot = destination.mip != 0 && !( type == PostDownsample && source.mip == 0 );
	PostPassGeometry &layout = pass.m_Geometry[slot];
	if ( !( layout.m_SourceSize == srcSize ) || !( layout.m_DestinationSize == dstSize ) ||
	    layout.m_SourceMip != srcMip || layout.m_DestinationMip != dstMip )
	{
		const Extent src = MipExtent( srcSize, srcMip ), dst = MipExtent( dstSize, dstMip );
		layout = { srcSize, dstSize, srcMip, dstMip, src, dst, PostGroups( type, dst ) };
	}
	const float scale = static_cast<float>( MAX( texelScale, 1 ) );
	const auto constants = MakePostConstants( type, layout.m_Source, layout.m_Destination, scale, p0, p1, params1, params0 );
	const SceneTargets *scene = type == PostDof ? &native.GetSceneTargets() : nullptr;
	const PostPass combo = scene && scene->sampleCount > 1 ? PostDofMSAA : type;
	auto &material = s_PostComputeMaterials[combo];
	SetTexture( material, POST_SOURCE, source.texture );
	SetTexture( material, POST_DESTINATION, destination.texture );
	if ( scene || extra.texture )
		SetTexture( material, POST_AUXILIARY, scene ? scene->depth : extra.texture );
	GetPostVar( material, POST_MIPS )->SetVecValue( static_cast<float>( srcMip ), static_cast<float>( dstMip ),
		static_cast<float>( extra.texture ? NativePostMip( extra.texture, extra.mip ) : 0 ) );
	GetPostVar( material, POST_SIZES )->SetVecValue(
		static_cast<float>( constants.srcWidth ), static_cast<float>( constants.srcHeight ),
		static_cast<float>( constants.dstWidth ), static_cast<float>( constants.dstHeight ) );
	GetPostVar( material, POST_PARAMS0 )->SetVecValue( constants.texelX, constants.texelY, constants.p0, constants.p1 );
	if ( params1 )
		GetPostVar( material, POST_PARAMS1 )->SetVecValue( constants.p2, constants.pad0, constants.pad1, constants.pad2 );
	native.Dispatch( material.m_Material, layout.m_Groups.x, layout.m_Groups.y, layout.m_Groups.z );
}
}

// Not archived and not in the options: the post stack is on every session, and 0 is a console comparison for one.
// FCVAR_RELEASE keeps it reachable: the engine culls cvars without archive, cheat or release flags to development-only.
static ConVar mat_postfx_dx12( "mat_postfx_dx12", "1", FCVAR_RELEASE,
    "Use DX12 post effects" );
static ConVar mat_postfx_exposure( "mat_postfx_exposure", "0", FCVAR_ARCHIVE, "Exposure adjustment in EV" );
static ConVar mat_postfx_bloom_intensity( "mat_postfx_bloom_intensity", "300", FCVAR_ARCHIVE, "Bloom brightness" );
static ConVar mat_postfx_bloom_threshold( "mat_postfx_bloom_threshold", "1.25", FCVAR_ARCHIVE, "Brightness where bloom starts", true, 0.f, true, 10.f );
static ConVar mat_postfx_bloom_boost( "mat_postfx_bloom_boost", "0.015", FCVAR_ARCHIVE, "Max boost for bright pixels in bloom", true, 0.f, true, 100.f );
static ConVar mat_postfx_bloom_quality( "mat_postfx_bloom_quality", "2", FCVAR_ARCHIVE, "Bloom: 0 low, 1 medium, 2 high", true, 0.f, true, 2.f );
// The threshold is compared with the exposed scene, so it carries the EV bias: the same surfaces feed the bloom at any
// mat_postfx_exposure (only brighter), and a raised exposure does not screen a white veil over every diffuse white.
static float BloomThreshold() { return mat_postfx_bloom_threshold.GetFloat() * exp2f( mat_postfx_exposure.GetFloat() ); }
// Not archived and not in the options: Normal is the shipped post, Extra a console comparison for one session.
static ConVar mat_postfx_compact( "mat_postfx_compact", "1", FCVAR_RELEASE,
	"Post effects: 0 extra, 1 normal" );
static ConVar mat_postfx_fuse( "mat_postfx_fuse", "1", FCVAR_RELEASE,
	"Fuse compatible DX12 post effects without changing effect settings" );
static ConVar mat_postfx_buffer_format( "mat_postfx_buffer_format", "2", FCVAR_RELEASE,
	"SDR post buffers: 0 FP16, 1 RGB10A2 sRGB, 2 R11G11B10F linear, 3 RGBA8 sRGB", true, 0.f, true, 3.f );
static ConVar mat_postfx_lensdirt( "mat_postfx_lensdirt", "0.5", FCVAR_ARCHIVE, "Lens dirt strength" );
static ConVar mat_postfx_lensdirt_enable( "mat_postfx_lensdirt_enable", "1", FCVAR_ARCHIVE, "Show lens dirt in bloom", true, 0.f, true, 1.f );
static ConVar mat_postfx_lensflare( "mat_postfx_lensflare", "0.01", FCVAR_ARCHIVE, "Lens flare brightness" );
static ConVar mat_postfx_lensflare_threshold( "mat_postfx_lensflare_threshold", "1.0", FCVAR_ARCHIVE, "Brightness where lens flares start" );
static ConVar mat_postfx_lensflare_threshold_range( "mat_postfx_lensflare_threshold_range", "1.0", FCVAR_ARCHIVE, "Brightness range for fading in lens flares" );
static ConVar mat_postfx_glare( "mat_postfx_glare", "0.02", FCVAR_ARCHIVE, "Starburst brightness" );
static ConVar mat_postfx_glare_divider( "mat_postfx_glare_divider", "60", FCVAR_ARCHIVE, "Brightness for full-length starbursts" );
static ConVar mat_postfx_sharpen( "mat_postfx_sharpen", "0.5", FCVAR_ARCHIVE, "Sharpen the final image" );
static ConVar mat_postfx_lensdistortion( "mat_postfx_lensdistortion", "0", FCVAR_ARCHIVE, "Add barrel distortion", true, 0.f, true, 1.f );
static ConVar mat_postfx_lensdistortion_k1( "mat_postfx_lensdistortion_k1", "-0.05", FCVAR_ARCHIVE, "Set primary lens curvature", true, -1.f, true, 1.f );
static ConVar mat_postfx_lensdistortion_k2( "mat_postfx_lensdistortion_k2", "0", FCVAR_ARCHIVE, "Set secondary lens curvature", true, -1.f, true, 1.f );
static ConVar mat_postfx_chromatic( "mat_postfx_chromatic", "0", FCVAR_ARCHIVE, "Add colour fringes", true, 0.f, true, 1.f );
static ConVar mat_postfx_chromatic_strength( "mat_postfx_chromatic_strength", "0.003", FCVAR_ARCHIVE, "Red and blue focal shift relative to green", true, 0.f, true, 0.05f );
static ConVar mat_postfx_vignette( "mat_postfx_vignette", "0", FCVAR_ARCHIVE, "Darken the corners", true, 0.f, true, 1.f );
static ConVar mat_postfx_vignette_strength( "mat_postfx_vignette_strength", "0.65", FCVAR_ARCHIVE, "Corner darkening strength", true, 0.f, true, 1.f );
static ConVar mat_postfx_vignette_radius( "mat_postfx_vignette_radius", "0", FCVAR_ARCHIVE, "Vignette cutoff radius (0 natural)", true, 0.f, true, 4.f );
static ConVar mat_postfx_awb( "mat_postfx_awb", "0", FCVAR_ARCHIVE, "Adjust white balance automatically", true, 0.f, true, 1.f );
static ConVar mat_postfx_awb_strength( "mat_postfx_awb_strength", "0.5", FCVAR_ARCHIVE, "Auto white balance strength", true, 0.f, true, 1.f );
static ConVar mat_postfx_awb_adaptation( "mat_postfx_awb_adaptation", "2", FCVAR_ARCHIVE, "Seconds for white balance to adjust", true, 0.05f, true, 10.f );
static ConVar mat_postfx_sensor( "mat_postfx_sensor", "0", FCVAR_ARCHIVE, "Simulate a camera sensor", true, 0.f, true, 1.f );
static ConVar mat_postfx_sensor_fullwell( "mat_postfx_sensor_fullwell", "8", FCVAR_ARCHIVE, "Brightness where the sensor clips", true, 0.1f, true, 100.f );
static ConVar mat_postfx_sensor_blacklevel( "mat_postfx_sensor_blacklevel", "0.001", FCVAR_ARCHIVE, "Sensor black level", true, 0.f, true, 0.1f );
static ConVar mat_postfx_sensor_noise( "mat_postfx_sensor_noise", "0", FCVAR_ARCHIVE, "Sensor noise strength", true, 0.f, true, 0.1f );
static ConVar mat_postfx_sensor_jpeg( "mat_postfx_sensor_jpeg", "1", FCVAR_ARCHIVE, "Use camera-style colours and contrast", true, 0.f, true, 1.f );
static ConVar mat_postfx_bodycam( "mat_postfx_bodycam", "0", FCVAR_ARCHIVE, "Use the bodycam look", true, 0.f, true, 1.f );
static ConVar mat_postfx_bodycam_distortion( "mat_postfx_bodycam_distortion", "0.050", FCVAR_ARCHIVE, "Bend the edges of the bodycam image", true, 0.f, true, 2.f );
static ConVar mat_postfx_bodycam_circle( "mat_postfx_bodycam_circle", "1.655", FCVAR_ARCHIVE, "Bodycam image radius", true, 0.25f, true, 2.f );
static ConVar mat_postfx_bodycam_penumbra( "mat_postfx_bodycam_penumbra", "0.022", FCVAR_ARCHIVE, "Soften the bodycam border", true, 0.005f, true, 0.2f );
static ConVar mat_postfx_bodycam_pixel_aspect( "mat_postfx_bodycam_pixel_aspect", "1.18", FCVAR_ARCHIVE, "Stretch the bodycam border sideways", true, 1.f, true, 1.5f );
static ConVar mat_postfx_bodycam_pupil_ca( "mat_postfx_bodycam_pupil_ca", "0.006", FCVAR_ARCHIVE, "Shift colour channels at the bodycam border", true, 0.f, true, 0.025f );
static ConVar mat_postfx_bodycam_debug( "mat_postfx_bodycam_debug", "0", FCVAR_CHEAT, "Bodycam: 0 final, 1 lens, 2 colour, 3 white balance, 4 raw", true, 0.f, true, 4.f );
static ConVar mat_postfx_bodycam_exposure( "mat_postfx_bodycam_exposure", "1.5", FCVAR_ARCHIVE, "Bodycam exposure boost in EV", true, 0.f, true, 5.f );
static ConVar mat_postfx_bodycam_cct( "mat_postfx_bodycam_cct", "0", FCVAR_ARCHIVE, "Bodycam white balance in kelvin (0 auto)", true, 0.f, true, 10000.f );
static ConVar mat_postfx_bodycam_ca( "mat_postfx_bodycam_ca", "0.0015", FCVAR_ARCHIVE, "Separate red and blue at the edges", true, 0.f, true, 0.1f );
static ConVar mat_postfx_bodycam_jpeg_quality( "mat_postfx_bodycam_jpeg_quality", "0", FCVAR_ARCHIVE, "Bodycam JPEG quality (0 off)", true, 0.f, true, 100.f );
static ConVar mat_postfx_bodycam_field_curvature( "mat_postfx_bodycam_field_curvature", "0.006", FCVAR_ARCHIVE, "Blur the edges of the bodycam image", true, 0.f, true, 0.1f );
static ConVar mat_postfx_bodycam_astigmatism( "mat_postfx_bodycam_astigmatism", "0.003", FCVAR_ARCHIVE, "Smear the edges outward", true, 0.f, true, 0.1f );
static ConVar mat_postfx_bodycam_veiling( "mat_postfx_bodycam_veiling", "0.12", FCVAR_ARCHIVE, "Add haze around bright areas", true, 0.f, true, 1.f );
static ConVar mat_postfx_bodycam_fullwell( "mat_postfx_bodycam_fullwell", "2", FCVAR_ARCHIVE, "Bodycam highlight clipping point", true, 0.1f, true, 16.f );
static ConVar mat_postfx_bodycam_highlight_desat( "mat_postfx_bodycam_highlight_desat", "1", FCVAR_ARCHIVE, "Fade colours in bright highlights", true, 0.f, true, 1.f );
static ConVar mat_postfx_bodycam_ccm( "mat_postfx_bodycam_ccm", "1", FCVAR_ARCHIVE, "Bodycam colour correction strength", true, 0.f, true, 1.f );
static ConVar mat_postfx_bodycam_saturation( "mat_postfx_bodycam_saturation", "0.70", FCVAR_ARCHIVE, "Bodycam colour intensity", true, 0.f, true, 1.f );
static ConVar mat_postfx_bodycam_noise( "mat_postfx_bodycam_noise", "0.025", FCVAR_ARCHIVE, "Add grain to the bodycam image", true, 0.f, true, 0.1f );
static ConVar mat_postfx_bodycam_blacklevel( "mat_postfx_bodycam_blacklevel", "0.002", FCVAR_ARCHIVE, "Set the bodycam black level", true, 0.f, true, 0.1f );
static ConVar mat_postfx_debug( "mat_postfx_debug", "0", FCVAR_CHEAT, "Preview: 0 off, 1 bloom, 2 flare, 3 glare, 4 dirt" );
static ConVar mat_hdr_output( "mat_hdr_output", "0", FCVAR_ARCHIVE, "Use HDR on supported displays" );
static ConVar mat_hdr_output_max_nits( "mat_hdr_output_max_nits", "0", FCVAR_ARCHIVE, "Peak brightness in nits (0 auto)" );
static ConVar mat_hdr_output_world_nits( "mat_hdr_output_world_nits", "200", FCVAR_ARCHIVE, "Scene white level in nits" );
static ConVar mat_hdr_output_ui_nits( "mat_hdr_output_ui_nits", "200", FCVAR_ARCHIVE, "Menu and HUD white level in nits" );

bool PostProcessDX12_BodycamActive()
{
	const int nDebug = mat_postfx_debug.GetInt() & 0xf;
	return mat_postfx_bodycam.GetBool() && PostProcessDX12_Active() && ( nDebug == 0 || nDebug > 4 );
}


// CIE xy polynomial fit to the Planckian locus. Offset smoothly to exact D65 at 6500 K.
static void BodycamWhiteBalance( float t, float *pGains )
{
	if ( t == 6500.f )
	{
		pGains[0] = pGains[1] = pGains[2] = 1.f;
		return;
	}
	const float u = 1000.f / t;
	float x = t <= 4000.f ? ( ( -0.2661239f * u - 0.2343580f ) * u + 0.8776956f ) * u + 0.179910f :
		( ( -3.0258469f * u + 2.1070379f ) * u + 0.2226347f ) * u + 0.240390f;
	const float a = Clamp( ( t - 4000.f ) / 2500.f, 0.f, 1.f );
	const float y = ( t <= 4000.f ? ( ( -0.9549476f * x - 1.3741859f ) * x + 2.0913702f ) * x - 0.1674887f :
		( ( 3.0817580f * x - 5.8733867f ) * x + 3.7511299f ) * x - 0.3700148f ) + 0.005255f * a;
	x -= 0.000775f * a;
	const float X = x / y;
	const float Z = ( 1.f - x - y ) / y;
	pGains[0] = 0.941429f / ( 0.8951f * X + 0.2664f - 0.1614f * Z );
	pGains[1] = 1.040417f / ( -0.7502f * X + 1.7135f + 0.0367f * Z );
	pGains[2] = 1.089533f / ( 0.0389f * X - 0.0685f + 1.0296f * Z );
}

// The composite's AgX peak relative to the scene's paper white.
static float HdrPeak( bool bHdr )
{
	const float flWorldNits = MAX( mat_hdr_output_world_nits.GetFloat(), 1.f );
	return bHdr ? MAX( mat_hdr_output_max_nits.GetFloat(), flWorldNits ) / flWorldNits : 1.f;
}

static void DetectHdrDisplay( const CCommand & )
{
	const int status = DisplayStatus();
	mat_hdr_output_max_nits.SetValue( DisplayNits( status ) );
	Msg( "HDR display: %s, max %d nits\n", SHADERAPIDX12_HDR_DISPLAY_TYPE( status ) == SHADERAPIDX12_HDR_DISPLAY_HDR ? "HDR" : "SDR", DisplayNits( status ) );
}
static ConCommand mat_hdr_output_detect( "mat_hdr_output_detect", DetectHdrDisplay, "Refresh HDR status and peak brightness", FCVAR_NONE );

void PostProcessDX12_Init( IMaterialSystemHardwareConfig *pHardwareConfig )
{
	const char *shaderDLL = pHardwareConfig ? pHardwareConfig->GetShaderDLLName() : nullptr;
	s_bDX12 = shaderDLL && !V_stricmp( shaderDLL, "stdshader_dx12" );
	s_bRenderTargetsReady = false;
	s_bMaterialsReady = false;
	s_pShaderAPIDX12 = nullptr;
	if ( !s_bDX12 )
		return;
	CreateInterfaceFn factory = Sys_GetFactory( "shaderapidx12" );
	s_pShaderAPIDX12 = factory ? static_cast<IShaderAPIDX12 *>( factory( SHADERAPIDX12_INTERFACE_VERSION, nullptr ) ) : nullptr;
}

void PostProcessDX12_CreateRenderTargets( IMaterialSystem *pMaterialSystem, IMaterialSystemHardwareConfig *pHardwareConfig )
{
	s_bRenderTargetsReady = false;
	s_bMaterialsReady = false;
	s_nAwbState = 0;
	s_bAwbStateValid = false;
	const char *shaderDLL = pHardwareConfig ? pHardwareConfig->GetShaderDLLName() : nullptr;
	if ( !pMaterialSystem || !shaderDLL || V_stricmp( shaderDLL, "stdshader_dx12" ) )
		return;
	s_bRebaseBloom = s_pShaderAPIDX12 && s_pShaderAPIDX12->AdapterPerformanceTier() == SHADERAPIDX12_ADAPTER_TIER_LOW &&
		!CommandLine()->CheckParm( "-dx12novramfit" );
	s_pPostSystem = static_cast<IMaterialSystemDX12 *>(
		pMaterialSystem->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
	if ( !s_pPostSystem )
		return;
	const auto createTarget = [&]( const char *name, RenderTargetSizeMode_t mode, uint32 textureFlags,
	                              uint32 gpuFlags, int width = 1, int height = 1, ImageFormat format = IMAGE_FORMAT_RGBA16161616F )
	{
		return s_pPostSystem->CreateRenderTarget( { name, width, height, mode, format,
		    MATERIAL_RT_DEPTH_NONE, textureFlags, 0, gpuFlags } );
	};
	const uint32 clampFlags = TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT;
	const uint32 pointFlags = clampFlags | TEXTUREFLAGS_POINTSAMPLE;
	const uint32 uav = RenderTargetDescDX12::AllowUAV, chain = uav | RenderTargetDescDX12::FullMipChain;
	int bloomWidth = 1, bloomHeight = 1;
	if ( s_bRebaseBloom )
	{
		s_pPostSystem->GetRenderTargetFrameBufferDimensions( bloomWidth, bloomHeight );
		bloomWidth = MAX( 1, bloomWidth >> 1 );
		bloomHeight = MAX( 1, bloomHeight >> 1 );
	}
	const RenderTargetSizeMode_t bloomMode = s_bRebaseBloom ? RT_SIZE_LITERAL : RT_SIZE_FULL_FRAME_BUFFER;
	s_PostScene.Init( createTarget( "_rt_PostFXScene", RT_SIZE_FULL_FRAME_BUFFER, pointFlags | TEXTUREFLAGS_NOMIP, uav ) );
	s_BloomDown.Init( createTarget( "_rt_PostFXBloomDown", bloomMode, clampFlags, chain, bloomWidth, bloomHeight ) );
	s_BloomUp.Init( createTarget( "_rt_PostFXBloomUp", bloomMode, clampFlags, chain, bloomWidth, bloomHeight ) );
	s_FlareInput.Init( createTarget( "_rt_PostFXFlareInput", RT_SIZE_HDR, clampFlags, chain ) );
	s_Flare.Init( createTarget( "_rt_PostFXFlare", RT_SIZE_HDR, clampFlags, chain ) );
	s_Glare.Init( createTarget( "_rt_PostFXGlare", RT_SIZE_HDR, clampFlags, uav ) );
	s_GlareBounds.Init( createTarget( "_rt_PostFXGlareBounds", RT_SIZE_LITERAL, pointFlags, chain,
		kGlareBoundsSize, kGlareBoundsSize ) );
	for ( int i = 0; i < ARRAYSIZE( s_AwbState ); ++i )
		s_AwbState[i].Init( createTarget( CFmtStr( "_rt_PostFXAwbState%d", i ), RT_SIZE_LITERAL, pointFlags,
			uav, 1, 1, IMAGE_FORMAT_RGBA32323232F ) );
	s_Composite.Init( createTarget( "_rt_PostFXComposite", RT_SIZE_FULL_FRAME_BUFFER, clampFlags, 0 ) );
	s_LensDirt.Init( pMaterialSystem->FindTexture( "effects/lensdirt", TEXTURE_GROUP_OTHER, true ) );
	if ( s_LensDirt.IsValid() && s_LensDirt->IsError() )
		s_LensDirt.Shutdown();
	s_bRenderTargetsReady = s_PostScene.IsValid() && s_BloomDown.IsValid() && s_BloomUp.IsValid() && s_FlareInput.IsValid() && s_Flare.IsValid() && s_Glare.IsValid() &&
		s_GlareBounds.IsValid() && s_Composite.IsValid();
	if ( !s_bRenderTargetsReady )
	{
		Warning( "DX12 post: render targets unavailable; the legacy engine post runs instead\n" );
		return;
	}

	bool computeReady = true;
	for ( int pass = 0; pass < PostPassCount; ++pass )
	{
		KeyValues *keys = new KeyValues( "DX12_PostFXCompute" );
		keys->SetInt( "$pass", pass );
		auto &material = s_PostComputeMaterials[pass];
		CreateMaterial( material, pMaterialSystem, CFmtStr( "dx12/postfx_compute_%s", s_PostPassNames[pass] ), keys,
			s_PostComputeVarNames, POST_COMPUTE_VAR_COUNT );
		computeReady &= pass >= PostFlareThresholdKawase || MaterialValid( material );
	}
	for ( auto &pass : s_BloomUpsample )
		pass.m_Pass = PostUpsample;
	for ( auto &pass : s_BloomDownsampleTiled )
		pass.m_Pass = PostDownsampleTiled;
	for ( auto &pass : s_BloomUpsampleTiled )
		pass.m_Pass = PostUpsampleTiled;
	CreateMaterial( s_CompositeMaterial, pMaterialSystem, "dx12/postfx_composite", new KeyValues( "DX12_PostFXComposite" ),
		s_CompositeVarNames, ARRAYSIZE( s_CompositeVarNames ) );
	CreateMaterial( s_RcasMaterial, pMaterialSystem, "dx12/postfx_rcas", new KeyValues( "DX12_PostFXRcas" ),
		s_RcasVarNames, ARRAYSIZE( s_RcasVarNames ) );
	s_bMaterialsReady = computeReady && MaterialValid( s_CompositeMaterial ) && MaterialValid( s_RcasMaterial );
	if ( !s_bMaterialsReady )
		Warning( "DX12 post: materials unavailable; the legacy engine post runs instead\n" );
}

void PostProcessDX12_Shutdown()
{
	for ( auto &pass : s_PostComputeMaterials )
		pass.m_Material.Shutdown();
	s_pPostSystem = nullptr;
	s_CompositeMaterial.m_Material.Shutdown();
	s_RcasMaterial.m_Material.Shutdown();
	s_PostScene.Shutdown();
	s_BloomDown.Shutdown();
	s_BloomUp.Shutdown();
	s_FlareInput.Shutdown();
	s_Flare.Shutdown();
	s_Glare.Shutdown();
	s_GlareBounds.Shutdown();
	for ( int i = 0; i < ARRAYSIZE( s_AwbState ); ++i )
		s_AwbState[i].Shutdown();
	s_Composite.Shutdown();
	s_PackedComposite.Shutdown();
	s_PackedGrade.Shutdown();
	s_PackedRequest = 0;
	s_LensDirt.Shutdown();
	s_nAwbState = 0;
	s_bAwbStateValid = false;
	s_pShaderAPIDX12 = nullptr;
	s_bMaterialsReady = false;
	s_bRenderTargetsReady = false;
	s_bDX12 = false;
}

bool PostProcessDX12_Active()
{
	return s_bDX12 && mat_postfx_dx12.GetBool() && s_bRenderTargetsReady && s_bMaterialsReady && s_pShaderAPIDX12;
}

static void PreparePackedPost( int mode )
{
	if ( !mode || s_PackedRequest == mode )
		return;

	// Reuse the same two names across comparisons. Never change the engine's shared
	// frame copy: DOF, glow, exposure and transition effects still expect linear FP16.
	const ImageFormat format = kPostFormats[mode];
	const uint32 flags = TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP;
	s_pPostSystem->OverrideRenderTargetAllocation( true );
	auto create = [&]( const char *name, CTextureReference &target )
	{
		ITexture *texture = s_pPostSystem->CreateRenderTarget( { name, 1, 1, RT_SIZE_FULL_FRAME_BUFFER,
			format, MATERIAL_RT_DEPTH_NONE, flags, 0, 0 } );
		if ( !texture || texture->IsError() || texture->GetImageFormat() != format )
			return false;
		if ( target != texture )
			target.Init( texture );
		return true;
	};
	const bool ready = create( "_rt_PostFXPacked", s_PackedComposite ) &&
		create( "_rt_PostFXGrade", s_PackedGrade );
	s_pPostSystem->OverrideRenderTargetAllocation( false );
	s_PackedRequest = mode;
	if ( !ready )
		Warning( "DX12 post: SDR format %d unavailable, retaining FP16\n", mode );
}

// Per-frame settings read outside this file: the renderer's HDR output state (a plain store, no render context)
// and the tone curve of this frame's composite for display-referred materials.
void PostProcessDX12_SubmitFrameConfig()
{
	if ( !s_pShaderAPIDX12 )
		return;
	const int status = DisplayStatus();
	const bool bHdr = PostProcessDX12_Active() && mat_hdr_output.GetBool() && SHADERAPIDX12_HDR_DISPLAY_TYPE( status ) == SHADERAPIDX12_HDR_DISPLAY_HDR && s_pShaderAPIDX12->HdrOutputCapable();
	if ( !bHdr && PostProcessDX12_Active() && !mat_postfx_bodycam.GetBool() )
		PreparePackedPost( mat_postfx_buffer_format.GetInt() );
	if ( bHdr && mat_hdr_output_max_nits.GetInt() <= 0 )
	{
		const int nits = DisplayNits( status );
		mat_hdr_output_max_nits.SetValue( nits );
		Msg( "mat_hdr_output: detected display max %d nits\n", nits );
	}
	s_pShaderAPIDX12->SetHdrOutput( bHdr, MAX( mat_hdr_output_ui_nits.GetFloat(), 1.f ) );
	const float flWorldNits = MAX( mat_hdr_output_world_nits.GetFloat(), 1.f );
	const float flUiNits = MAX( mat_hdr_output_ui_nits.GetFloat(), 1.f );
	CMatRenderContextPtr pRenderContext( materials );
	pRenderContext->SetVectorRenderingParameter( VECTOR_RENDERPARM_DX12_DISPLAY_TRANSFORM,
		Vector( PostProcessDX12_Active() ? HdrPeak( bHdr ) : 0.f, mat_postfx_exposure.GetFloat(), bHdr ? flWorldNits / flUiNits : 1.f ) );
}

bool PostProcessDX12_HasDOFInput()
{
	return s_bDX12 && s_bRenderTargetsReady && MaterialValid( s_PostComputeMaterials[PostDof] ) &&
		MaterialValid( s_PostComputeMaterials[PostDofMSAA] );
}

void PostProcessDX12_PrepareDOFInput( IMatRenderContext *ctx, ITexture *full, int x, int y, int w, int h, float nearZ, float farZ )
{
	IMatRenderContextDX12 *native = PostComputeContext( ctx );
	if ( !native )
		return;
	Rect_t area = { x, y, w, h };
	ctx->CopyRenderTargetToTextureEx( s_PostScene, 0, &area, &area );
	const float rect[4] = { (float)x, (float)y, (float)w, (float)h };
	RunPostPass( *native, s_DOFInput, { s_PostScene }, { full }, nearZ, farZ, 1, {}, rect );
}

bool PostProcessDX12_CanFuseGrade( int x, int y, int w, int h, float flBloomScale )
{
	return mat_postfx_compact.GetBool() && !mat_hdr_output.GetBool() && !mat_postfx_debug.GetInt() &&
		!mat_postfx_bodycam.GetBool() && !mat_postfx_awb.GetBool() && !mat_postfx_sensor.GetBool() &&
		!mat_postfx_lensdistortion.GetBool() && !mat_postfx_chromatic.GetBool() && !mat_postfx_vignette.GetBool() &&
		mat_postfx_lensflare.GetFloat() == 0.f &&
		mat_postfx_bloom_intensity.GetFloat() * flBloomScale > 0.f &&
		x == 0 && y == 0 && w == s_PostScene->GetActualWidth() && h == s_PostScene->GetActualHeight();
}

bool PostProcessDX12_Render( IMatRenderContext *pRenderContext, int x, int y, int w, int h, float flBloomScale,
	bool bColorCorrection, float flHorizontalFov, float flAspectRatio, ITexture *pUpscaled,
	const PostGradeDX12_t *pGrade, ITexture *pFrameCopy, bool bExposureValid, bool bDirectGrade,
	PostSharpenDX12_t *pSharpenGrade )
{
	if ( !PostProcessDX12_Active() || w <= 0 || h <= 0 )
		return false;
	IMatRenderContextDX12 *native = PostComputeContext( pRenderContext );
	if ( !native )
		return false;

	// Only a full, single-sample frame can hand off the same linear HDR texels in both directions.
	const bool fullFrame = x == 0 && y == 0 && w == s_PostScene->GetActualWidth() &&
		h == s_PostScene->GetActualHeight() && native->GetSceneTargets().sampleCount == 1 &&
		pFrameCopy && !pFrameCopy->IsError() && pFrameCopy->GetImageFormat() == s_PostScene->GetImageFormat() &&
		pFrameCopy->GetActualWidth() == w && pFrameCopy->GetActualHeight() == h && !mat_postfx_bodycam.GetBool();
	ITexture *pScene = s_PostScene;
	const bool bUpscaled = pUpscaled && pUpscaled->GetActualWidth() == w && pUpscaled->GetActualHeight() == h;
	// A pending AA resolve supersedes the scene metered by exposure. Displaced particle UVs need
	// the original point sampler rather than the frame copy's linear sampler.
	if ( bUpscaled )
		pScene = pUpscaled;
	else if ( fullFrame && bExposureValid && !( pGrade && pGrade->pVomit ) )
		pScene = pFrameCopy;
	else
	{
		PIXEVENT( pRenderContext, "Post copy" );
		Rect_t area = { x, y, w, h };
		pRenderContext->CopyRenderTargetToTextureEx( s_PostScene, 0, &area, &area );
	}
	const int nDebugView = mat_postfx_debug.GetInt() & 0xf;
	const bool bComposite = nDebugView < 1 || nDebugView > 4;
	const bool bBodycam = mat_postfx_bodycam.GetBool() && bComposite;
	const float flBodycamExposure = bBodycam ? exp2f( mat_postfx_bodycam_exposure.GetFloat() ) : 1.f;
	const float flExposure = exp2f( mat_postfx_exposure.GetFloat() ) * flBodycamExposure;
	const float flBloomExposure = mat_postfx_bloom_intensity.GetFloat() * flBloomScale;
	const float flFlareIntensity = mat_postfx_lensflare.GetFloat();
	const float flGlareIntensity = mat_postfx_glare.GetFloat();
	// Native HDR inputs and intermediates must be finite; skipped producers bind neutral black.
	const float flVeiling = bBodycam ? mat_postfx_bodycam_veiling.GetFloat() : 0.f;
	const bool bBloom = bBodycam ? flVeiling > 0.f : ( bComposite && flBloomExposure != 0.f ) || nDebugView == 1;
	const bool bFlare = !bBodycam && ( bComposite || nDebugView == 2 ) && flFlareIntensity != 0.f;
	const bool bGlare = !bBodycam && ( bComposite || nDebugView == 3 ) && flFlareIntensity != 0.f && flGlareIntensity != 0.f;
	const bool bSlowAwb = bBodycam && mat_postfx_bodycam_cct.GetFloat() == 0.f;
	const bool bAwb = ( bSlowAwb || ( bComposite && !bBodycam && mat_postfx_awb.GetBool() && mat_postfx_awb_strength.GetFloat() > 0.f ) ) &&
	    s_AwbState[0].IsValid() && s_AwbState[1].IsValid();
	const bool bFlareInput = bFlare || bGlare;
	const float flBodycamK = bBodycam ? mat_postfx_bodycam_distortion.GetFloat() : 0.f;
	// Keep diagnostic renders on the original kernels, and compare the optimized path with mat_postfx_fuse 0.
	const bool bFuse = mat_postfx_fuse.GetBool() && !nDebugView && !bBodycam;
	const auto optimized = [bFuse]( PostPass pass ) { return bFuse && MaterialValid( s_PostComputeMaterials[pass] ); };
	const bool bPrefilter = bBodycam && ( flBodycamK > 0.f || mat_postfx_bodycam_field_curvature.GetFloat() > 0.f || mat_postfx_bodycam_astigmatism.GetFloat() > 0.f );
	const bool bDirt = !bBodycam && ( bBloom || nDebugView == 4 ) && s_LensDirt.IsValid() && mat_postfx_lensdirt_enable.GetBool() && mat_postfx_lensdirt.GetFloat() > 0.f;

	// High is the eight-level chain. Medium and low drop the finest downsample (half, then quarter too) and
	// widen the first 13-tap kernel by the same factor, then carry the coarser layer sum up through the missing
	// fine mips so the composite still reads bloom mip 1 and averages over the levels actually summed.
	const int nDropFinest = bBodycam ? 0 : 2 - Clamp( mat_postfx_bloom_quality.GetInt(), 0, 2 );
	const int nFirstMip = 1 + nDropFinest;
	const int nCompositeMip = mat_postfx_compact.GetBool() ? nFirstMip : 1;
	const int nLayers = kBloomLevels - nDropFinest;
	const Extent bloomSize = PostTextureExtent( s_BloomDown );
	// The first level writes the soft-thresholded exposed scene for the bloom and the plain exposed scene for the
	// lens flare, the latter into the up chain's mip, which the layer sum overwrites only after the flare has read it.
	if ( bBloom || bFlareInput || bPrefilter )
	{
		PIXEVENT( pRenderContext, "Bloom downsample" );
		if ( bBodycam )
		{
			// Reuse the ordinary unthresholded downsample for a unit-gain scattering pyramid.
			RunPostPass( *native, s_BloomDownsample[nFirstMip - 1],
			    { s_PostScene }, { s_BloomDown, nFirstMip }, flExposure, 0.f, 1 << nDropFinest );
		}
		else
		{
			const float extract[4] = { mat_postfx_bloom_boost.GetFloat(), pGrade ? 1.f : 0.f, 0.f, 0.f };
			const bool tiled = nDropFinest == 0 && optimized( PostBloomFirstTiled ) &&
				IsExactHalf( PostTextureExtent( pScene ), MipExtent( bloomSize, NativePostMip( s_BloomDown, nFirstMip ) ) );
			RunPostPass( *native, tiled ? s_BloomFirstTiled : s_BloomFirst, { pScene }, { s_BloomDown, nFirstMip },
			    flExposure, BloomThreshold(), 1 << nDropFinest, { s_BloomUp, nFirstMip }, extract );
		}
		const int nLastDownMip = bBloom ? kBloomLevels : nFirstMip;
		for ( int nMip = nFirstMip; nMip < nLastDownMip; ++nMip )
		{
			const int mip = NativePostMip( s_BloomDown, nMip );
			const Extent dst = MipExtent( bloomSize, mip + 1 );
			const bool tiled = dst.width >= 8 && dst.height >= 8 && optimized( PostDownsampleTiled ) &&
				IsExactHalf( MipExtent( bloomSize, mip ), dst );
			RunPostPass( *native, tiled ? s_BloomDownsampleTiled[nMip - 1] : s_BloomDownsample[nMip - 1],
			    { s_BloomDown, nMip },
			    { s_BloomDown, nMip + 1 }, 1.f, 0.f );
		}
	}

	if ( bAwb )
	{
		PIXEVENT( pRenderContext, "Auto white balance estimate" );
		const int nCurrent = s_nAwbState ^ 1;
		const float flFrameTime = gpGlobals ? Clamp( gpGlobals->absoluteframetime, 0.f, 0.1f ) : ( 1.f / 60.f );
		const bool bHistory = s_bAwbStateValid && s_bAwbBodycam == bSlowAwb;
		const float flTau = bSlowAwb ? 20.f : mat_postfx_awb_adaptation.GetFloat();
		const float flAdaptation = bHistory ? 1.f - expf( -flFrameTime / flTau ) : 1.f;
		// Bodycam meters pre-compensation radiance and excludes samples that would clip after exposure.
		const bool bMeterMip = bBloom || bFlareInput || bPrefilter;
		ITexture *pMeterSource = bMeterMip ? ( bSlowAwb ? static_cast<ITexture *>( s_BloomDown ) : static_cast<ITexture *>( s_BloomUp ) ) :
			static_cast<ITexture *>( s_PostScene );
		const float meterRect[4] = { (float)x / s_PostScene->GetActualWidth(), (float)y / s_PostScene->GetActualHeight(),
			(float)w / s_PostScene->GetActualWidth(), (float)h / s_PostScene->GetActualHeight() };
		const float adaptation[4] = { flAdaptation, bSlowAwb ? 1.f : 0.f,
			bSlowAwb ? ( bMeterMip ? 1.f / flBodycamExposure : flExposure / flBodycamExposure ) : ( bMeterMip ? 1.f : flExposure ),
			bSlowAwb ? mat_postfx_bodycam_fullwell.GetFloat() / flBodycamExposure :
				( mat_postfx_sensor.GetBool() ? mat_postfx_sensor_fullwell.GetFloat() : 1.5f ) };
		RunPostPass( *native, s_AwbReduce, { pMeterSource, bMeterMip ? nFirstMip : 0 },
		    { s_AwbState[nCurrent] }, 0.f, 0.f, 1, { s_AwbState[s_nAwbState] }, meterRect, adaptation );
		s_nAwbState = nCurrent;
	}
	s_bAwbStateValid = bAwb;
	s_bAwbBodycam = bSlowAwb;

	// Lens flare (Froyok): the plain first bloom level is thresholded into the flare input and stabilised by one
	// dual Kawase step through its mip 1. Ghosts and halo are built from it and softened by another
	// dual Kawase step; the glare star gathers from the input's eighth-resolution mip 1.
	ITexture *pFlareOutput = s_Flare;
	if ( bFlareInput )
	{
		PIXEVENT( pRenderContext, bFlare && bGlare ? "Lens flare and glare" : bFlare ? "Lens flare" : "Lens glare" );
		const float threshold = mat_postfx_lensflare_threshold.GetFloat();
		const float range = MAX( mat_postfx_lensflare_threshold_range.GetFloat(), 0.01f );
		const Extent flareSize = PostTextureExtent( s_FlareInput );
		// The paired kernel uses exact half-texel filter weights; keep hardware filtering for odd footprints.
		if ( mat_postfx_fuse.GetBool() && flareSize.width % 2 == 0 && flareSize.height % 2 == 0 &&
			MaterialValid( s_PostComputeMaterials[PostFlareThresholdKawase] ) )
		{
			PIXEVENT( pRenderContext, "Fused flare threshold and Kawase downsample" );
			RunPostPass( *native, s_FlareThresholdKawase, { s_BloomUp, nFirstMip }, { s_FlareInput, 1 },
				threshold, range );
		}
		else
		{
			RunPostPass( *native, s_FlareThreshold, { s_BloomUp, nFirstMip }, { s_FlareInput }, threshold, range );
			RunPostPass( *native, s_FlareInputBlurDown, { s_FlareInput }, { s_FlareInput, 1 }, 0.f, 0.f );
		}
		if ( bFlare )
		{
			// Glare reads mip 1 directly; this upsample is only needed by ghosts and halo.
			RunPostPass( *native, s_FlareInputBlurUp, { s_FlareInput, 1 }, { s_FlareInput }, 0.f, 0.f );
			RunPostPass( *native, s_FlareMaterial, { s_FlareInput }, { s_Flare }, 0.f, 0.f );
			if ( optimized( PostKawaseRoundTrip ) && IsExactHalf( flareSize, MipExtent( flareSize, 1 ) ) )
			{
				// The flare generator finished reading mip zero; glare still reads mip one.
				PIXEVENT( pRenderContext, "Fused flare output blur" );
				RunPostPass( *native, s_FlareRoundTrip, { s_Flare }, { s_FlareInput }, 0.f, 0.f );
				pFlareOutput = s_FlareInput;
			}
			else
			{
				RunPostPass( *native, s_FlareBlurDown, { s_Flare }, { s_Flare, 1 }, 0.f, 0.f );
				RunPostPass( *native, s_FlareBlurUp, { s_Flare, 1 }, { s_Flare }, 0.f, 0.f );
			}
		}
		if ( bGlare )
		{
			// Exact FP16 component maxima bound every filtered input tap. Reducing to
			// 16x16 then 1x1 is independent of render size and leaves the glare sum intact.
			RunPostPass( *native, s_GlareReduce, { s_FlareInput, 1 }, { s_GlareBounds }, 0.f, 0.f );
			RunPostPass( *native, s_GlareReduce, { s_GlareBounds },
			    { s_GlareBounds, kGlareBoundsMip }, 0.f, 0.f );
			const Extent glareSource = MipExtent( flareSize, 1 );
			const bool tiled = optimized( PostGlareTiled ) && glareSource.width >= kGlareBoundsSize &&
				glareSource.height >= kGlareBoundsSize;
			RunPostPass( *native, tiled ? s_GlareTiled : s_GlareMaterial, { s_FlareInput, 1 }, { s_Glare },
			    flGlareIntensity, MAX( mat_postfx_glare_divider.GetFloat(), 0.01f ), 1,
			    { s_GlareBounds, tiled ? 0 : kGlareBoundsMip } );
		}
	}

	// MagicBloom's layer sum: up[last] = down[last], up[n] = down[n] + tent( up[n + 1] ), so mip 1 holds all layers.
	// A dropped fine mip only carries the sum up (p0 = 0); its unread gSrc is the same coarser mip as gSrc2.
	if ( bBloom )
	{
		PIXEVENT( pRenderContext, "Bloom upsample" );
		for ( int i = 0; i < ARRAYSIZE( s_BloomUpsample ); ++i )
		{
			const int nMip = ARRAYSIZE( s_BloomUpsample ) - i;
			if ( nMip < nCompositeMip )
				break;
			const bool carried = nMip < nFirstMip;
			const PostImage source = carried ? PostImage{ s_BloomUp, nMip + 1 } : PostImage{ s_BloomDown, nMip };
			const int mip = NativePostMip( s_BloomUp, nMip );
			const Extent dst = MipExtent( bloomSize, mip );
			const bool tiled = dst.width >= 16 && dst.height >= 16 && optimized( PostUpsampleTiled ) &&
				IsExactHalf( dst, MipExtent( bloomSize, mip + 1 ) );
			RunPostPass( *native, tiled ? s_BloomUpsampleTiled[i] : s_BloomUpsample[i], source, { s_BloomUp, nMip },
			    carried ? 0.f : 1.f, 0.f, 1, { i == 0 ? s_BloomDown : s_BloomUp, nMip + 1 } );
		}
	}
	if ( pGrade )
	{
		// Pack the two smooth fields at quarter size. Sampling mip zero of this
		// texture lets the final draw use the hardware bilinear filter for both.
		PIXEVENT( pRenderContext, "Local contrast base" );
		RunPostPass( *native, s_FlareInputBlurDown, { s_BloomDown, nFirstMip }, { s_Flare },
		    4.f, flBloomExposure / nLayers, 1, { s_BloomUp, nFirstMip } );
	}
	const int nStatus = DisplayStatus();
	const bool bHdr = mat_hdr_output.GetBool() && SHADERAPIDX12_HDR_DISPLAY_TYPE( nStatus ) == SHADERAPIDX12_HDR_DISPLAY_HDR && s_pShaderAPIDX12->HdrOutputCapable();
	const float flWorldNits = MAX( mat_hdr_output_world_nits.GetFloat(), 1.f );
	const float flUiNits = MAX( mat_hdr_output_ui_nits.GetFloat(), 1.f );
	const float flPeak = HdrPeak( bHdr );
	const float flOutScale = bHdr ? flWorldNits / flUiNits : 1.f;
	// D(r) = r * (1 + k1*r^2 + k2*r^4). Bound its derivative away from zero over the source frustum
	// before inverting it. The smallest radial factor over the frustum gives a conservative inscribed crop.
	const float flAspect = MAX( flAspectRatio > 0.f ? flAspectRatio : static_cast<float>( w ) / h, 0.1f );
	const float flTanHalfH = tanf( Clamp( flHorizontalFov, 1.f, 179.f ) * ( M_PI_F / 360.f ) );
	const float flTanHalfV = flTanHalfH / flAspect;
	const float flR2 = flTanHalfH * flTanHalfH + flTanHalfV * flTanHalfV;
	float flK1 = bBodycam ? mat_postfx_bodycam_field_curvature.GetFloat() :
		( mat_postfx_lensdistortion.GetBool() ? mat_postfx_lensdistortion_k1.GetFloat() : 0.f );
	float flK2 = bBodycam ? mat_postfx_bodycam_astigmatism.GetFloat() :
		( mat_postfx_lensdistortion.GetBool() ? mat_postfx_lensdistortion_k2.GetFloat() : 0.f );
	const float flCa = bBodycam ? MIN( mat_postfx_bodycam_ca.GetFloat(), 2.f * flBodycamK ) :
		( mat_postfx_chromatic.GetBool() ? mat_postfx_chromatic_strength.GetFloat() : 0.f );
	const float flNegativeSlope = -( 3.f * MIN( flK1, 0.f ) + 5.f * MIN( flK2, 0.f ) * flR2 ) * flR2;
	if ( flNegativeSlope > 0.75f )
	{
		if ( flK1 < 0.f ) flK1 *= 0.75f / flNegativeSlope;
		if ( flK2 < 0.f ) flK2 *= 0.75f / flNegativeSlope;
	}
	float flCrop = MIN( 1.f, 1.f + ( flK1 + flK2 * flR2 ) * flR2 );
	if ( flK2 > 0.f && flK1 < 0.f )
	{
		const float flMinimum = Clamp( -flK1 / ( 2.f * flK2 ), 0.f, flR2 );
		flCrop = MIN( flCrop, 1.f + ( flK1 + flK2 * flMinimum ) * flMinimum );
	}
	const float flPupilCA = bBodycam ? mat_postfx_bodycam_pupil_ca.GetFloat() : 0.f;
	const float flPenumbra = bBodycam ? mat_postfx_bodycam_penumbra.GetFloat() : 0.f;
	const float flCircle = bBodycam ? mat_postfx_bodycam_circle.GetFloat() : 0.f;
	const float lens[4] = { flK1, flK2, flCa, bBodycam ? -( 1.f + flBodycamK ) : flCrop * ( 1.f - 0.5f * flCa ) };
	const float camera[4] = { flTanHalfH, flTanHalfV,
		bBodycam ? 0.34f : ( mat_postfx_vignette.GetBool() ? mat_postfx_vignette_strength.GetFloat() : 0.f ),
		bBodycam ? flCircle : mat_postfx_vignette_radius.GetFloat() };
	const float sensor[4] = { bBodycam ? 1.f : mat_postfx_sensor.GetFloat(),
		bBodycam ? mat_postfx_bodycam_fullwell.GetFloat() : mat_postfx_sensor_fullwell.GetFloat(),
		bBodycam ? mat_postfx_bodycam_blacklevel.GetFloat() : mat_postfx_sensor_blacklevel.GetFloat(),
		bBodycam ? mat_postfx_bodycam_noise.GetFloat() : mat_postfx_sensor_noise.GetFloat() };
	const float framePhase = gpGlobals ? static_cast<float>( gpGlobals->framecount & 0xffff ) : 0.f;
	const float awbParams[4] = { bAwb ? ( bSlowAwb ? 1.f : mat_postfx_awb_strength.GetFloat() ) : 0.f, framePhase,
		bBodycam ? mat_postfx_bodycam_highlight_desat.GetFloat() : mat_postfx_sensor_jpeg.GetFloat(),
		bBodycam ? mat_postfx_bodycam_ccm.GetFloat() : 0.f };
	const float viewRect[4] = { static_cast<float>( x ), static_cast<float>( y ), static_cast<float>( w ), static_cast<float>( h ) };
	const bool bSharpen = !bBodycam && UpscalerDX12_Enabled() && UpscalerDX12_Status() > 0 && mat_postfx_sharpen.GetFloat() > 0.f;
	// Lens warping and sensor effects change the neighborhood. Keep display-space
	// RCAS for those modes and use scene detail only for an ordinary full view.
	const bool bCompactSharpen = bSharpen && mat_postfx_compact.GetBool() && !bHdr && !nDebugView &&
		flK1 == 0.f && flK2 == 0.f && flCa == 0.f && sensor[0] == 0.f &&
		x == 0 && y == 0 && w == s_PostScene->GetActualWidth() && h == s_PostScene->GetActualHeight();
	const float composite0[4] = { flExposure, bBodycam ? mat_postfx_bodycam_saturation.GetFloat() : flBloomExposure / nLayers,
		bBodycam ? flPupilCA : flFlareIntensity * 0.1f, bBodycam ? static_cast<float>( nLayers ) : 0.f };
	const float composite1[4] = { bBodycam ? mat_postfx_bodycam_pixel_aspect.GetFloat() : mat_postfx_lensdirt.GetFloat(), flVeiling / nLayers,
		static_cast<float>( NativePostMip( s_BloomUp, nCompositeMip ) ),
		bCompactSharpen ? exp2f( -Clamp( mat_postfx_sharpen.GetFloat(), 0.f, 1.f ) ) : 0.f };
	const int mode = mat_postfx_buffer_format.GetInt();
	const auto matches = [=]( ITexture *target )
	{
		return target && !target->IsError() && target->GetImageFormat() == kPostFormats[mode] &&
			target->GetActualWidth() == w && target->GetActualHeight() == h;
	};
	const bool packed = mode && fullFrame && bDirectGrade && pSharpenGrade && !bHdr && !nDebugView &&
		matches( s_PackedComposite ) && matches( s_PackedGrade );
	const bool encoded = packed && kPostFormats[mode] != IMAGE_FORMAT_R11G11B10F;
	// Packed SDR defers display dithering until the grade. UNORM stores the encoded AgX result.
	const int packedFlag = 128, encodedFlag = 256;
	const int flags = ( bHdr ? 1 : 0 ) | ( packed ? packedFlag : 0 ) | ( encoded ? encodedFlag : 0 );
	const float output[4] = { static_cast<float>( flags ), 0.f, 0.f, 0.f };
	PostMaterial_t &composite = s_CompositeMaterial;
	const float noGrade[4] = {};
	SetVector4( composite, COMPOSITE_FINISH, pGrade ? pGrade->finish : noGrade );
	if ( pGrade )
	{
		SetVector4( composite, COMPOSITE_CONTRAST, pGrade->contrast );
		SetVector4( composite, COMPOSITE_CONTROLLER, pGrade->controller );
		if ( pGrade->pVomit )
		{
			SetTexture( composite, COMPOSITE_VOMIT, pGrade->pVomit );
			SetVector4( composite, COMPOSITE_VOMIT_COLOR1, pGrade->vomitColor1 );
			SetVector4( composite, COMPOSITE_VOMIT_COLOR2, pGrade->vomitColor2 );
		}
		// Disabled grade effects have no input texture. SetTextureValue requires one.
		if ( pGrade->pNoise )
			SetTexture( composite, COMPOSITE_NOISE, pGrade->pNoise );
		if ( pGrade->pVignette )
			SetTexture( composite, COMPOSITE_VIGNETTE, pGrade->pVignette );
	}
	SetTexture( composite, COMPOSITE_SCENE, pScene );
	SetTexture( composite, COMPOSITE_BLOOM, s_BloomUp );
	if ( bBodycam )
		SetTexture( composite, COMPOSITE_PREFILTER, s_BloomDown );
	SetTexture( composite, COMPOSITE_FLARE, pGrade ? static_cast<ITexture *>( s_Flare ) : pFlareOutput );
	SetTexture( composite, COMPOSITE_GLARE, s_Glare );
	SetTexture( composite, COMPOSITE_DIRT, s_LensDirt );
	if ( bAwb )
		SetTexture( composite, COMPOSITE_AWB, s_AwbState[s_nAwbState] );
	SetInt( composite, COMPOSITE_BLOOM_ENABLED, bBloom );
	SetInt( composite, COMPOSITE_FLARE_ENABLED, bFlare || pGrade );
	SetInt( composite, COMPOSITE_GLARE_ENABLED, bGlare );
	SetInt( composite, COMPOSITE_DIRT_ENABLED, bDirt );
	SetFloat( composite, COMPOSITE_OUT_SCALE, flOutScale );
	SetFloat( composite, COMPOSITE_PEAK, flPeak );
	SetInt( composite, COMPOSITE_DEBUG_VIEW, bBodycam ? mat_postfx_bodycam_debug.GetInt() : nDebugView );
	SetVector4( composite, COMPOSITE_PARAMS0, composite0 );
	SetVector4( composite, COMPOSITE_PARAMS1, composite1 );
	SetVector4( composite, COMPOSITE_LENS, lens );
	SetVector4( composite, COMPOSITE_CAMERA, camera );
	SetVector4( composite, COMPOSITE_SENSOR, sensor );
	SetVector4( composite, COMPOSITE_AWB_PARAMS, awbParams );
	SetVector4( composite, COMPOSITE_VIEW_RECT, viewRect );
	if ( bBodycam )
	{
		float bodycam[4];
		const float flCct = mat_postfx_bodycam_cct.GetFloat();
		BodycamWhiteBalance( flCct > 0.f ? MAX( flCct, 2500.f ) : 5200.f, bodycam );
		bodycam[3] = flPenumbra;
		SetVector4( composite, COMPOSITE_BODYCAM, bodycam );
	}
	SetVector4( composite, COMPOSITE_OUTPUT, output );

	// Bodycam handles luma sharpening in its composite, without a second full-screen pass.
	const int nJpegQuality = bBodycam ? mat_postfx_bodycam_jpeg_quality.GetInt() : 0;
	const bool bJpeg = nJpegQuality > 0;
	const int nTextureWidth = s_PostScene->GetActualWidth();
	const int nTextureHeight = s_PostScene->GetActualHeight();
	pRenderContext->EnableColorCorrection( bColorCorrection );
	// RCAS reads the intermediate, so the histogram texture is dead by the time we overwrite it.
	// A single-pass composite must never sample its own render target.
	const bool separateSharpen = bSharpen && !bCompactSharpen;
	ITexture *pComposite = s_Composite;
	ITexture *pOutput = fullFrame && bDirectGrade && ( separateSharpen || pScene != pFrameCopy ) ? pFrameCopy : nullptr;
	if ( packed )
	{
		pComposite = s_PackedComposite;
		pOutput = s_PackedGrade;
	}
	if ( separateSharpen || bJpeg )
	{
		{
			const char *event = !packed ? "Post FX intermediate composite" :
				mode == 1 ? "Post FX RGB10A2" : mode == 2 ? "Post FX R11G11B10F" : "Post FX RGBA8";
			PIXEVENT( pRenderContext, event );
			pRenderContext->PushRenderTargetAndViewport( pComposite );
			pRenderContext->DrawScreenSpaceRectangle( composite.m_Material, x, y, w, h, x, y, x + w - 1, y + h - 1, nTextureWidth, nTextureHeight );
			pRenderContext->PopRenderTargetAndViewport();
		}
		const float flSharpness = bJpeg ? -1.f : Clamp( mat_postfx_sharpen.GetFloat(), 0.f, 1.f );
		const float flNormScale = flPeak * flOutScale;
		const float flTexelX = 1.f / nTextureWidth, flTexelY = 1.f / nTextureHeight;
		if ( pSharpenGrade && pSharpenGrade->allowFusion && pOutput && separateSharpen && !nDebugView )
		{
			pSharpenGrade->pSource = pComposite;
			pSharpenGrade->params[0] = 2.f * ( 1.f - flSharpness );
			pSharpenGrade->params[1] = flNormScale;
			pSharpenGrade->params[2] = flTexelX;
			pSharpenGrade->params[3] = flTexelY;
			return false;
		}
		if ( bJpeg )
		{
			PIXEVENT( pRenderContext, "Bodycam JPEG simulation" );
			// The composite finished reading s_PostScene. Reuse it as the JPEG decode target.
			RunPostPass( *native, s_BodycamJpeg, { s_Composite }, { s_PostScene },
			    static_cast<float>( nJpegQuality ), flOutScale, 1, {}, viewRect );
		}
		const bool bQuadReuse = bFuse && fullFrame && w % 2 == 0 && h % 2 == 0;
		const float texelSize[4] = { flTexelX, flTexelY, bQuadReuse ? 1.f : 0.f, encoded ? 1.f : 0.f };
		PostMaterial_t &rcas = s_RcasMaterial;
		SetTexture( rcas, RCAS_BASE_TEXTURE, bJpeg ? static_cast<ITexture *>( s_PostScene ) : pComposite );
		SetFloat( rcas, RCAS_SHARPNESS, flSharpness );
		SetFloat( rcas, RCAS_NORM_SCALE, flNormScale );
		SetVector4( rcas, RCAS_TEXEL_SIZE, texelSize );
		{
			PIXEVENT( pRenderContext, bJpeg ? "Bodycam JPEG output" : "RCAS sharpening" );
			pRenderContext->SetRenderTarget( pOutput );
			pRenderContext->DrawScreenSpaceRectangle( rcas.m_Material, x, y, w, h, x, y, x + w - 1, y + h - 1, nTextureWidth, nTextureHeight );
		}
	}
	else
	{
		PIXEVENT( pRenderContext, bComposite ? "Post FX final composite" : "Post FX debug output" );
		pRenderContext->SetRenderTarget( pOutput );
		pRenderContext->DrawScreenSpaceRectangle( composite.m_Material, x, y, w, h, x, y, x + w - 1, y + h - 1, nTextureWidth, nTextureHeight );
	}
	if ( pOutput )
	{
		pRenderContext->SetRenderTarget( nullptr );
		if ( packed )
		{
			pSharpenGrade->pSource = pOutput;
			pSharpenGrade->params[1] = 1.f;
			return false;
		}
		pRenderContext->SetFrameBufferCopyTexture( pOutput, 0 );
	}
	return pOutput != nullptr;
}

int PostProcessDX12_Status()
{
	return PostProcessDX12_Active() ? 1 : 0;
}
