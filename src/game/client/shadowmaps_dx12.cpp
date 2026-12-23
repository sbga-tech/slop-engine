//========= Copyright Valve Corporation, All rights reserved. ============//
#include "cbase.h"
#include "c_baseanimating.h"
#include "c_breakableprop.h"
#include "c_physicsprop.h"
#include "c_props.h"
#include "c_basedoor.h"
#if defined( L4D2 )
#include "c_func_brush.h"
#endif
#include <typeinfo>
#include <algorithm>
#include "shadowmaps_dx12.h"
#include "cdll_client_int.h"
#include "iclientshadowmgr.h"
#include "light_cull_dx12.h"
#include "deferred/deferred_lights.h"
#include "deferred/light_editor.h"
#include "light_overrides.h"
#include "hlight_runtime_path.h"
#include "materialsystem/imaterialsystemhlight_dx12.h"
#include "shaderapi/ishaderapidx12highres.h"
#include "shaderapi/ishaderapidx12.h"
#include "shaderapi/ipbrmaterialmode_dx12.h"
#include "shadowmap_scene.h"
#include "viewrender.h"
#include "view.h"
#include "detailobjectsystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/itexture.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "tier1/KeyValues.h"
#include "tier1/utlbuffer.h"
#include "tier1/smartptr.h"
#include "engine/ivdebugoverlay.h"
#include "filesystem.h"
#include "networkstringtable_clientdll.h"
#include "igamesystem.h"
#include "tier1/utldict.h"
#include "studio.h"
#include "model_types.h"
#include "worldsize.h"
#include "tier0/threadtools.h"
#include "vstdlib/jobthread.h"
#include "datacache/imdlcache.h"
#include "engine/ICollideable.h"
#include "gamebspfile.h"
#include "optimize.h"
#include "tier1/checksum_crc.h"
#include "tier1/utlmap.h"
#include "tier1/utlhashtable.h"
#include "tier1/generichash.h"
#include "tier0/vprof.h"
#include "shadowmaps_dx12_selection.h"
#include "screenspace_dx12.h"
#include "iefx.h"
#include "dlight.h"
#include "upscaler_dx12.h"
#include "mapentities_shared.h"
#include "beam_shared.h"
#include "../../materialsystem/mod_impl/imatcaster_dx12.h"
#include "../../materialsystem/mod_impl/imatgpu_dx12.h"
#include "materialsystem/MaterialSystemUtil.h"
#include "../../materialsystem/mod_impl/mod_dx12_host.h"
#include "light_cull_dx12.h"
#include "shadowmaps_csm_dx12.h"
#include "tier0/strict_warnings.h"
#include "tier0/memdbgon.h"


static void OnPbrNmsChanged( IConVar *, const char *, float )
{
	if ( auto *mode = QueryPbrMaterialModeDX12() )
		mode->Request( mode->Enabled() );
}
ConVar r_shadowmap_enable( "r_shadowmap_enable", "1", FCVAR_ARCHIVE, "Use real-time shadow maps", true, 0, true, 1 );
static ConVar r_detail_shadow_cascades( "r_detail_shadow_cascades", "1", FCVAR_ARCHIVE,
    "Nearest sun cascades receiving grass shadows", true, 0, true, 2 );
ConVar r_shadowmap_max_realtime_lights( "r_shadowmap_max_realtime_lights", "4", FCVAR_ARCHIVE, "Max lights casting moving shadows" );
ConVar r_shadowmap_realtime_fade_seconds( "r_shadowmap_realtime_fade_seconds", "0.5", FCVAR_ARCHIVE, "Seconds to switch moving shadows between lights" );
ConVar r_pbr_nms( "r_pbr_nms", "1", FCVAR_ARCHIVE,
	"Cast shadows from normal map detail", true, 0, true, 1, OnPbrNmsChanged );
ConVar r_pbr_nms_length( "r_pbr_nms_length", "4", FCVAR_ARCHIVE,
	"Normal map shadow length in world units", true, 0, true, 32 );
ConVar r_pbr_nms_steps( "r_pbr_nms_steps", "8", FCVAR_ARCHIVE,
	"Max samples per normal map shadow", true, 1, true, 16 );
ConVar r_shadowmap_resolution( "r_shadowmap_resolution", "1", FCVAR_ARCHIVE,
	"Local shadow faces: 0 Low 512, 1 Medium 768, 2 High 1024, 3 Extra 2048", true, 0, true, 3 );
ConVar r_shadowmap_filter( "r_shadowmap_filter", "1", FCVAR_ARCHIVE, "Sun shadows: 0 PCF, 1 soft", true, 0, true, 1 );
ConVar r_shadowmap_local_filter( "r_shadowmap_local_filter", "1", FCVAR_ARCHIVE, "Local shadows: 0 filtered, 1 sharp", true, 0, true, 1 );
ConVar r_shadowmap_vram_limit( "r_shadowmap_vram_limit", "0.9", FCVAR_ARCHIVE, "VRAM fraction allowed with shadow maps (0 unlimited)", true, 0.0f, true, 1.0f );
ConVar r_shadowmap_sun_angle( "r_shadowmap_sun_angle", "0.27", FCVAR_ARCHIVE,
	"Minimum sun radius in degrees for soft shadows", true, 0.0f, true, 5.0f );
ConVar r_shadowmap_local_near( "r_shadowmap_local_near", "16", FCVAR_ARCHIVE, "Closest shadow distance for local lights in world units", true, 0.1f, true, 64.0f );
ConVar r_shadowmap_autoexec( "r_shadowmap_autoexec", "", FCVAR_CHEAT, "Run this config after the first shadow pass on each map" );
ConVar r_shadowmap_debug( "r_shadowmap_debug", "0", FCVAR_CHEAT, "Shadows: 0 normal, 1 cascades, 2 visibility, 4 bounds, 5 blockers, 6 radius", true, DX12_SHADOW_DEBUG_NONE, true, DX12_SHADOW_DEBUG_PCSS_RADIUS );
ConVar r_shadowmap_instancing( "r_shadowmap_instancing", "1", FCVAR_ARCHIVE, "Draw matching prop shadows together", true, 0, true, 1 );
ConVar r_shadowmap_sky_clip( "r_shadowmap_sky_clip", "1", FCVAR_ARCHIVE, "Skip sun shadows from beyond the sky", true, 0, true, 1 );
static ConVar r_shadowmap_csm_scroll( "r_shadowmap_csm_scroll", "1", FCVAR_NONE,
	"Sun cascade clean depth: 0 original fit, 1 scroll, 2 stable fit without scrolling", true, 0, true, 2 );
static ConVar r_shadowmap_csm_ring( "r_shadowmap_csm_ring", "1", FCVAR_NONE,
	"Keep overlapping static sun depth in place while scrolling" );
static ConVar r_shadowmap_sparse_restore( "r_shadowmap_sparse_restore", "1", FCVAR_NONE,
	"Restore only occupied regions of the last sun caster overlay" );
ConVar r_shadowmap_dither( "r_shadowmap_dither", "1", FCVAR_ARCHIVE, "Dither shadow edges", true, 0, true, 1 );
static ConVar r_shadowmap_temporal( "r_shadowmap_temporal", "1", FCVAR_ARCHIVE,
	"Accumulate sub-texel local shadow coverage in light space" );
ConVar r_shadowmap_viewmodel_self( "r_shadowmap_viewmodel_self", "1", FCVAR_ARCHIVE, "Let first-person models shadow themselves", true, 0, true, 1 );
ConVar r_shadowmap_viewmodel_resolution( "r_shadowmap_viewmodel_resolution", "1024", FCVAR_ARCHIVE, "Local first-person shadow map size in texels", true, 256, true, 1024 );
ConVar r_shadowmap_viewmodel_lights( "r_shadowmap_viewmodel_lights", "4", FCVAR_ARCHIVE, "Max local lights casting first-person shadows", true, 1, true, 16 );
ConVar r_editor_lights_max_shadowed( "r_editor_lights_max_shadowed", "8", FCVAR_ARCHIVE, "Max nearby editor lights with shadows" );
extern ConVar building_cubemaps;
extern ConVar r_flashlightdepthres;
static ConVar r_flashlight_shadow_caster_dist( "r_flashlight_shadow_caster_dist", "400", FCVAR_ARCHIVE,
	"Flashlight shadow caster range (0 unlimited)" );

namespace
{
using ShadowPage = ITexture *;

struct ShadowMapResolution_t
{
	int csm, csmUseful, atlas;
	int local, page;
	int sun, sunUseful;
	int projected, projectorCap;
};
// Local faces share the work page with projectors, whose own limits are independent of the local grid.
static const ShadowMapResolution_t kShadowResolution[4] = {
	{ 1024, 988, 2048, 512, DX12_SHADOW_STATIC_ATLAS_SIZE, 2048, 2012, 256, 256 },
	{ 1536, 1500, 3072, DX12_SHADOW_MEDIUM_SLOT_SIZE, DX12_SHADOW_STATIC_ATLAS_SIZE, 4096, 4060, 512, 256 },
	{ 2048, 2012, 4096, 1024, DX12_SHADOW_STATIC_ATLAS_SIZE, 4096, 4060, 1024, 512 },
	{ 4096, 4060, 8192, DX12_SHADOW_STATIC_SLOT_MAX, DX12_SHADOW_MAX_ATLAS_SIZE, 4096, 4060, 1024, 1024 },
};
ShadowMapResolution_t g_ShadowRes = kShadowResolution[2];
// The same slots hold either scalar D32 depth or two depth layers and coverage in RGBA16. Rasterization
// stays D32 in both modes: raw 16-bit perspective depth alone loses thin blockers near the far plane.
constexpr int kStaticLevels = 5; // Four roots across, down to 64 cells across, regardless of page size.
const int kStaticChartsPerFrame = 2;								// render budget (4.3)
const int kStaticPrimeCharts = 64;									// level load: the spawn view's wanted set
const int kStaticIdleFrames = 300;									// Keep unused charts warm until pressure or expiry.
int g_ShadowResLevel = 2;
// The r_shadowmap_resolution value last evaluated against video memory, and the level it allows (-1: not yet).
int g_RequestedResLevel = -1, g_AllowedResLevel = 2;
IShaderAPIDX12 *g_ShaderAPIDX12 = NULL;
void ApplyShadowResolution();
void ResetStaticCharts();
struct ShadowFullRestoreReasons_t
{
	uint32 unknownPrev, rebuild, matrix, depth, slot, target, source, cow;
	uint32 rope, customDraw, nonfinite, wNonPositive, invalidBounds, unknownGeometry, queuedRope, boundsCoverChart;
};
struct ShadowStats_t
{
	uint32 selectedLights, relevantLights, pages, casters, staticRedraws, dynamicRedraws, depthCopies, residencyFailures;
	uint32 depthRenders, deferredCharts, initializingCharts, reusedCharts, pageCopies;
	uint32 crossFrameReusedCharts, crossFrameReusedSunCharts, uncertifiedCasters;
	uint32 cascadeFull, cascadeScroll, cascadeStrips, cascadeStripCasters;
	uint64 cascadeReusePixels;
	uint64 ringSavedPixels, sparseSavedPixels;
	uint32 rigidLayerRebuilds, overlayCasterDraws;
	uint32 rigidLayerBypasses, invalidRigidLayers;
	uint32 overlayLights, transitioningOverlays, promotions, demotions;
	uint32 staticWanted, staticPlaced, staticPending, staticUnplaced;
	uint32 staticReceiverWanted, staticReceiverReady, staticReceiverUnplaced, staticSleeping;
	uint32 staticInitial, staticRefresh, staticRefine, staticEvicted, staticExpired, staticResized, staticPrefetchRenders;
	uint32 staticRefreshMoved, staticRefreshRegistration, staticRefreshGeneration, staticRefreshRange;
	uint32 staticChartRenders, staticInvalidations;
	uint64 staticTexels;
	uint64 footprintRestorePixels; // Actual work restores, including full charts; excludes rigid builds/COW.
	uint64 depthCopyPixels; // All depth restores, including rigid builds and page COW/growth; D32 read+write is 8 bytes/pixel.
	uint32 fullRestores;
	ShadowFullRestoreReasons_t fullRestoreReasons;
};
struct ShadowVolumeReport_t
{
	int light;
	int cubeFace;
	ShadowCasterVolume_t volume;
};
struct ShadowTileRect_t { int x0, y0, x1, y1; };
struct ShadowRing_t
{
	int x = 0, y = 0;
	bool Active() const { return x != 0 || y != 0; }
};

// A clean ring is private to one cascade. Receivers, rigid pages and overlay masks stay in logical space.
struct CascadeStorage_t
{
	ShadowRing_t ring;
	ShadowMapDepthMask_t mask = {};
};
struct ShadowLightRank_t
{
	int relevantIndex;
	uint32 lightId;
	float score;
};
struct ShadowChartCaster_t
{
	IClientRenderable *renderable;
	EHANDLE entity;
	bool staticProp;
	bool certified, stableAtCommit, layerRigid;
	bool culled; // No receiver of the frame can show its shadow in this chart (ShadowCasterCull_t); kept out of the overlay.
	int casterIndex, contentFirst, contentBytes;
	uint64 notificationRevision, registrationRevision;
};
struct ShadowFaceCandidates_t
{
	CUtlVector<ShadowChartCaster_t> keys; // Identity order for exact cache comparison.
	CUtlVector<int> drawOrder;            // Enumeration order for rasterization.
};
enum ShadowRigidChangeFlags_t
{
	RIGID_NO_LAYER=1, RIGID_CLEAN_CHANGED=2, RIGID_PROJECTION_CHANGED=4, RIGID_DEPTH_CHANGED=8,
	RIGID_SLOT_CHANGED=16, RIGID_TARGET_CHANGED=32, RIGID_MEMBERSHIP_CHANGED=64,
	RIGID_REGISTRATION_CHANGED=128, RIGID_ENTITY_CHANGED=256, RIGID_MATERIAL_CHANGED=512,
	RIGID_DRAW_NOTIFICATION=1024, RIGID_PROOF_INVALIDATED=2048, RIGID_NO_CASTERS=4096
};
struct ShadowRigidChange_t
{
	ShadowRigidChange_t() : flags(0), keyFields(0) {}
	uint32 flags, keyFields;
	EHANDLE entity;
};
struct ShadowRigidEvent_t
{
	ShadowRigidChange_t change;
	int kind, light, face, action; // 0 rebuild, 1 direct-overlay bypass, 2 draw-proof rejection.
};
struct ShadowFrameViewStats_t
{
	uint32 views, depthRenders, rigidLayerRebuilds, overlayCasterDraws, rigidLayerBypasses, invalidRigidLayers;
};
struct ShadowCache_t
{
	ShadowCache_t() : staticGeneration(0), detailGeneration(0), slotGeneration(0), hadDynamic(false), dirty(true),
		valid(false), pending(false), pendingClean(false), pendingReady(false), pendingDynamic(false), pendingBillboards(false),
		pendingStaticGeneration(0), pendingDetailGeneration(0), pendingSlotGeneration(0), skyRegion(-1), pendingSkyRegion(-1),
		notifications(0), pendingNotifications(0), committedNotifications(0), committedFrame(-1),
		workTarget(0), pendingWorkTarget(0), hadBillboards(false),
		registrationGeneration(0), pendingRegistrationGeneration(0), pendingContentGeneration(0), reusableContent(false),
		rigidValid(false), pendingRigidReady(false), pendingRigidInputsInvalidated(false), rigidInvalidReason(0), rigidTarget(0), pendingRigidTarget(0),
		pendingRigidCasters(false), pendingOverlayCasters(false), footprintKnown(false), footprintCowInvalidated(false),
		footprintReasons(0), pendingFootprintReasons(0),
		footprintWorkTarget(0), footprintSource(0), pendingFootprintWorkTarget(0), pendingFootprintSource(0),
		staticVersion(0)
	{
		memset(matrix,0,sizeof(matrix)); memset(depth,0,sizeof(depth));
		memset(pendingMatrix,0,sizeof(pendingMatrix)); memset(pendingDepth,0,sizeof(pendingDepth));
	}
	uint32 staticGeneration, detailGeneration, slotGeneration;
	float matrix[16], depth[4];
	bool hadDynamic, dirty, valid, pending, pendingClean, pendingReady, pendingDynamic, pendingBillboards;
	uint32 pendingStaticGeneration, pendingDetailGeneration, pendingSlotGeneration;
	int skyRegion, pendingSkyRegion;
	float pendingMatrix[16], pendingDepth[4];
	CViewSetup view, pendingView;
	ShadowCasterVolume_t pendingVolume;
	// Reuse names the last committed chart in this physical target, not a CPU packet's age.
	// Sun content is shared across pooled main frames.
	uint64 notifications, pendingNotifications, committedNotifications;
	int committedFrame;
	ShadowPage workTarget, pendingWorkTarget;
	bool hadBillboards;
	ShadowMapDetailOrientation_t detail, pendingDetail;
	CUtlVector<ShadowChartCaster_t> dynamicCasters, pendingDynamicCasters;
	CUtlVector<unsigned char> content, pendingContent;
	uint64 registrationGeneration, pendingRegistrationGeneration;
	uint64 pendingContentGeneration;
	bool reusableContent;
	bool rigidValid, pendingRigidReady, pendingRigidInputsInvalidated;
	uint32 rigidInvalidReason;
	ShadowPage rigidTarget, pendingRigidTarget;
	bool pendingRigidCasters, pendingOverlayCasters;
	bool footprintKnown, footprintCowInvalidated;
	uint32 footprintReasons, pendingFootprintReasons;
	ShadowTileRect_t footprint, pendingFootprint, footprintChart, pendingFootprintChart;
	// Deliberately NOT migrated by exact atlas COW: its next overlay must restore fully.
	ShadowPage footprintWorkTarget, footprintSource, pendingFootprintWorkTarget, pendingFootprintSource;
	CUtlVector<CSmartPtr<CShadowMapRopeFootprint> > ropeFootprintPool;
	CSmartPtr<CShadowMapRopeFootprint> ropeFootprint, pendingRopeFootprint;
	// S3: version of the static atlas chart the work chart's content was restored from (0: rendered without one).
	uint64 staticVersion;
};
// One cached static chart of a shadowed runtime light face: world, static props and the rigid (unanimated) dynamic
// casters, at 1024..64 texels in the static atlas. The top-N work chart restores this chart and draws only its moving
// casters and billboards over it; a view reads one hardware comparison from it (4.3).
struct StaticChart_t
{
	StaticChart_t() : valid(false), dirty(true), cell(-1), level(0), x(0), y(0), size(0),
		version(0), staticGeneration(0), mapGeneration(0), registrationGeneration(0), nearDepth(0), farDepth(0),
		planeToTexel(0)
	{
		memset(matrix,0,sizeof(matrix));
	}
	bool valid, dirty;
	int samples = 0;					// integrated positions of this exact light, face and static revision
	int cell, level, x, y, size;			// atlas quadtree cell and its texel rect
	uint64 version;						// bumped by every commit; a work chart records the one it restored
	uint32 staticGeneration, mapGeneration;
	uint64 registrationGeneration;
	float nearDepth, farDepth, planeToTexel;
	float matrix[16];
	CViewSetup view;
	ShadowCasterVolume_t volume;
};
struct LocalLight_t
{
	LocalLight_t() : projectionNear(0), projectionFar(0), shadowNear(0), shadowFar(0), planeToTexel(0), cullRadius(0),
	faceCount(0), relevant(false), shadowRelevant(false),
	bakedLightIndex(0), overlayWeight(0), score(0), resident(false), desired(false), dynamic(false), castShadow(false), volumetric(false),
	selectionAimValid(false), spotlightPaired(false), staticWanted(false), staticWantedLevel(0), staticImportance(0), staticDistanceSquared(0)
	{
		memset(faceVolumes,0,sizeof(faceVolumes));
		selectionAim.Init();
		for ( int i=0;i<6;++i ) { page[i]=-1; slot[i]=-1; }
	}
	dworldlight_t world;
	DX12LightingSelectedLight selected;
	ShadowMapInfluenceVolume_t influence;
	ShadowCasterVolume_t faceVolumes[6];
	float projectionNear, projectionFar; // Shadow-camera cache key, independent of the conservative influence near.
	float shadowNear, shadowFar;	// this view's rendered chart depth range (BuildLocal)
	float planeToTexel;				// chart texel scale at the rendered fov (BuildLocal)
	float cullRadius;				// v7 runtime window zero point (0: use the shadow far)
	int faceCount, page[6], slot[6];
	ShadowCache_t cache[6];
	bool relevant, shadowRelevant;
	uint32 bakedLightIndex;
	float overlayWeight, score;		// [0,1] moving-caster overlay / wide-filter fade weight; never gates radiance
	bool resident, desired; // Frame-global; weight-zero retirement may still own leased slots.
	bool dynamic, castShadow;
	bool volumetric;				// Editor-light opt-in (DeferredLight_t::volumetric); map lights use g_LightEntities.
	Vector selectionAim;			// Static spot: first world surface on its axis (else the emitter); see BuildStaticSelectionAim.
	bool selectionAimValid;
	bool spotlightPaired;			// At least one overlapping point_spotlight beam this main-volume scope (§9); map light_spot only.
	CUtlVector<unsigned char> pvsClusters; // Precomputed influence/emitter clusters, never receiver-view dependent.
	StaticChart_t staticChart[6];	// S3 static atlas cache, per shadow face; independent of the top-N work charts.
	bool staticWanted;				// PVS-eligible and reaching the padded frustum this frame (r_shadowmap_enable independent)
	int staticWantedLevel;			// chart size the range sphere's projection asks for
	float staticImportance;			// styled radiance x projected area
	float staticDistanceSquared;		// emitter distance for static placement and detail priority
	int staticReceiverFrame = -1, staticWantedFrame = -1; // Last actual receiver use and padded demand.
	uint32 staticReceiverView = 0;
	int projectedRow = -1, reservedSlot = -1, ownerEntIndex = 0, requestedSide = 0;
	bool workSelected = false;
	Vector chartUp;
	float chartNear = 0, chartTanH = 0, chartTanV = 0, casterCutoff = 0;
	float mirrorDepthBias = 0, mirrorSlopeBias = 0;
	uint32 chartSerial = 0;
	uint64 staticCasterRevision = 0;
};
// R2/S3: lighting ABI 7 binds exactly two shadow textures per view, the static atlas and this work page. The page is a
// square power-of-two D32 target. A chart can use less than its full grid cell.
struct WorkPage_t
{
	WorkPage_t() : target(0), slotSize(0), columns(0), rows(0), capacity(0), generation(1), ownershipChanged(false) {}
	ShadowPage target;
	int slotSize, columns, rows, capacity;
	int bandSlot = 0, bandHeight = 0, bandPerRow = 0;
	int side = 0; // The 768 grid leaves a strip at the edge of a power-of-two texture.
	uint32 generation;
	bool ownershipChanged;	// A detached slot may still be sampled by a queued packet: copy before reuse.
};
WorkPage_t g_WorkPage;
// Main-thread mirror pool. A row survives handle churn; serials identify chart contents across owners.
struct ProjectedMirror_t
{
	ShadowPage page = nullptr;
	int side = 0;
	uint32 serial = 0;
};
ProjectedMirror_t g_ProjectedMirrors[DX12_PBR_MAX_PROJECTED_LIGHTS];
uint32 g_ChartSerial = 0;
const int kReservedWorkSlot = 0x4000;
int g_WorkCellSize = 0; // Main-thread selection, shared by all receivers and projector mirrors this frame.
// Pages a copy retired while queued views still sampled them. They are re-used for later copies (bounded by the
// frames in flight), never dropped: a released page is only deleted at level shutdown, when every lease is gone.
struct WorkPageSpare_t { ShadowPage page; int size; };
CUtlVector<WorkPageSpare_t> g_WorkPagePool;
CUtlVector<int> g_WorkSlotsFree;
// The sun travel range a committed cascade was rendered over (the viewmodel chart resamples cascade 0 without a remap).
struct SunCascadeFit_t
{
	bool valid = false;
	float depthLo = 0, depthHi = 0;
	uint64 propRevision = 0;
	bool contact = false;
};
struct SunCascadeTargets_t
{
	SunCascadeTargets_t() : clean(0), work(0), rigid(0), size(0) {}
	ShadowPage clean, work, rigid;
	int size; // Side of clean/work/rigid (and their spares); 0 until created.
	ShadowCache_t caches[4];
	ShadowCasterVolume_t volumes[4];
	SunCascadeFit_t fits[4];
	CascadeStorage_t storage[4];
};
// CPU view packets stay pooled/immutable. Physical sun depth and its LAST-WRITE
// content proof are shared by main frames.
SunCascadeTargets_t g_SunCascades;
const char *const kCascadeTargetNames[3]={ "shadow_cascade_static_main","shadow_cascade_work_main","shadow_cascade_rigid_main" };
ShadowPage g_StaticSunClean = nullptr, g_StaticSunWork = nullptr;
// The viewmodel's sun chart (BuildViewModelSun): one square fitted to the viewmodel's bounds
// and filled whole every frame, so it has no clean layer of its own.
const int kViewModelSunSize=1024;
ShadowPage g_ViewModelSun = nullptr;
// What the main view published for its dynamic sun cascades this frame. The viewmodel receiver view that follows
// it has the same eye and forward and a projection inside the main one, so its receivers lie inside these charts.
struct MainSunCascades_t
{
	int frame;
	ShadowPage target;	// null: no valid cascade
	float fadeEnd, fadeStart, slopeBias[4], depthBias[4];	// cSunTravel.w, cSunBasisX.w, cCascadeSplits, cCascadeBlend
	float depth[DX12_SHADOW_CSM_CASCADES][4], worldToClip[DX12_SHADOW_CSM_CASCADES][16];
	uint32 rects[DX12_SHADOW_CSM_CASCADES][4];
};
MainSunCascades_t g_MainSunCascades={-1};
ShadowCache_t g_StaticSunCache;

struct SpareSunTarget_t
{
	int size, height;
	ShadowPage target;
};
CUtlVector<SpareSunTarget_t> g_SunSpares;

// The sun-sky tile (pbr_sun_shadow.hlsli, ShadowMap_SunSkyHidden): below the static sun chart, a quarter of its side,
// the receiver region's entry sky faces drawn with the committed static matrix, the entry nearest the sun kept per
// texel. The caster sky clip serves receivers beyond the deepest entry of a column; the tile lets a receiver with no
// entry sky toward the sun stay dark when such an entry lies behind it. Main thread.
struct SunSkyTile_t
{
	ShadowPage target = nullptr; // the static work target holding the raster of this mesh
	uint32 map = 0;
	int region = -1;
	Vector travel;
	float matrix[16];
	CUtlVector<float> positions; // clip x, y, stored 0.75 - 0.5 * chart depth, 1
	CUtlVector<Vector> corners;  // projection scratch
	CUtlVector<Vector2D> points, hull;
};

SunSkyTile_t g_SunSkyTile;

int SunSkyTileSize()
{
	return g_ShadowRes.sun / 4;
}

int StaticSunHeight()
{
	return g_ShadowRes.sun + SunSkyTileSize();
}

IShaderAPIDX12LightingV2 *g_Lighting = NULL;
IMatCasterDX12 *g_CasterDraw = nullptr;
IMaterialSystemDX12 *g_PassMaterials = nullptr;
CMaterialReference g_DepthRestore, g_DepthResample, g_SkyDepth, g_ShadowHistory;
IMaterialVar *g_HistoryClean, *g_HistoryPrevious, *g_HistoryChart;
IMaterialVar *g_RestoreSource = nullptr, *g_RestoreOffset = nullptr;
IMaterialVar *g_RestoreWrap = nullptr;
IMaterialVar *g_ResampleSource = nullptr, *g_ResampleTexel = nullptr, *g_ResampleRect = nullptr;
IMaterialVar *g_ResampleBias = nullptr;
uint64 g_RestoreVarGeneration = 0;
IShaderAPIDX12HighresLightmaps *g_Highres = NULL;

// Exact hardware mesh identity from IMDLCache::GetHardwareData. The token is compared, never dereferenced; every field
// is copied before render-queue replay.
struct DX12StaticPropMeshIdentity
{
	uint64 meshToken;
	uint32 meshOrdinal;
	uint32 lod;
	uint32 vertexCount;
	uint32 vertexOrderCRC32;
};
struct StaticPropReceiverPose
{
	uint32 ordinal, publishedGeneration;
	StaticPropLump_t authored;
};
struct StaticPropModelVisibility
{
	const studiohwdata_t *hardware;
	const studiohdr_t *header;
	const studioloddata_t *hardwareLODs;
	int rootLOD, lodCount, studioMeshCount, validatedFrame;
	uint32 checksum, generation;
	bool valid;
	CUtlVector<DX12StaticPropMeshIdentity> meshes;
};
CUtlHashtable<IClientRenderable *, StaticPropReceiverPose, PointerHashFunctor> g_StaticPropReceivers;
CUtlHashtable<const model_t *, StaticPropModelVisibility *, PointerHashFunctor> g_StaticPropModels;
struct CasterSkyRegion_t
{
	Vector origin;
	int region;
	uint32 mapCounter;
	CasterSkyRegion_t() : region(-1), mapCounter(0) {}
};
CUtlMap<IClientRenderable *, CasterSkyRegion_t, int> g_CasterSkyRegions( DefLessFunc(IClientRenderable *) );
// Unregistered props still use the pointer map. Its indices survive rotations;
// validate the key on every hit since both handles and nodes recycle.
struct SkyRegionSlot_t { SkyRegionSlot_t() : index(-1) {} int index; };
CUtlVector<SkyRegionSlot_t> g_SkyRegionSlots;
CUtlMap<int, int, int> g_DetailLeafSkyRegions( DefLessFunc(int) );
uint32 g_StaticPropModelGeneration = 1;
bool g_StaticPropRegistrationComplete = false;
int g_StaticPropRegistrationRootLOD = -2147483647;

void ClearStaticPropModelVisibility()
{
	FOR_EACH_HASHTABLE( g_StaticPropModels, i ) delete g_StaticPropModels[i];
	g_StaticPropModels.Purge();
	g_StaticPropRegistrationComplete = false;
	FOR_EACH_HASHTABLE( g_StaticPropReceivers, prop ) g_StaticPropReceivers[prop].publishedGeneration = 0;
	if ( !++g_StaticPropModelGeneration ) ++g_StaticPropModelGeneration;
}

// VTX is only the exact referenced model's serialized topology, never a receiver
// identity key. Checking it against live hardware preserves canonical ordinals
// when the engine omits LODs above r_rootlod and repacks original vertex offsets.
template<class T>
const T *StaticPropVtxArray( const CUtlBuffer &bytes, const void *owner, int offset, int count )
{
	if ( offset < 0 || count < 0 ) return NULL;
	const uint8 *base = static_cast<const uint8 *>(bytes.Base());
	const uint64 start = static_cast<const uint8 *>(owner) - base;
	const uint64 at = start + uint32(offset), length = uint64(count) * sizeof(T);
	if ( at > uint64(bytes.TellPut()) || length > uint64(bytes.TellPut()) - at ) return NULL;
	return reinterpret_cast<const T *>(base + at);
}


// The draw-time visibility builder needs authored strip groups even for
// switchable physics props not registered as BSP static receivers. Cache only
// VTX metadata from this map's modelprecache; don't force models onto the GPU.
class CPropStripPrecache : public CAutoGameSystem
{
public:
	void LevelInitPostEntity() override
	{
		if ( !ShadowMapsDX12_Active() )
			return;
		INetworkStringTable *models = networkstringtable->FindTable( "modelprecache" );
		const unsigned budget = 16 * 1024 * 1024;
		unsigned used = 0;
		for ( int i = 0; models && i < models->GetNumStrings(); ++i )
		{
			const char *name = models->GetString( i );
			if ( V_strnicmp( name, "models/props_", 13 ) || V_stristr( name, ".." ) || V_strchr( name, ':' ) )
				continue;
			char path[MAX_PATH];
			V_StripExtension( name, path, sizeof( path ) );
			V_strncat( path, ".dx90.vtx", sizeof( path ) );
			if ( Find( path ) )
				continue;
			const unsigned size = filesystem->Size( path, "GAME" );
			if ( !size || size > budget - used )
				continue;
			CUtlBuffer *data = new CUtlBuffer;
			if ( filesystem->ReadFile( path, "GAME", *data, size ) && data->TellPut() == int( size ) )
			{
				m_Files.Insert( path, data );
				used += size;
			}
			else
				delete data;
		}
	}
	void LevelShutdownPostEntity() override { m_Files.PurgeAndDeleteElements(); }
	CUtlBuffer *Find( const char *path ) const
	{
		const int i = m_Files.Find( path );
		return i == m_Files.InvalidIndex() ? nullptr : m_Files[i];
	}
private:
	CUtlDict<CUtlBuffer *, int> m_Files;
};
static CPropStripPrecache g_PropStrips;

bool BuildStaticPropModelVisibility( const model_t *model, const studiohdr_t *hdr,
	const studiohwdata_t *hw, StaticPropModelVisibility &out )
{
	if ( !hdr || !hw || !(hdr->flags & STUDIOHDR_FLAGS_STATIC_PROP) ||
		hdr->numbones != 1 || hdr->numflexdesc || hw->m_NumLODs <= 0 ||
		hw->m_NumLODs > MAX_NUM_LODS || !hw->m_pLODs ) return false;
	char path[MAX_PATH];
	V_StripExtension( modelinfo->GetModelName(model), path, sizeof(path) );
	V_strncat( path, ".dx90.vtx", sizeof(path) );
	CUtlBuffer local;
	CUtlBuffer *cached = g_PropStrips.Find( path );
	CUtlBuffer &bytes = cached ? *cached : local;
	if ( ( !cached && !filesystem->ReadFile( path, "GAME", bytes ) ) || bytes.TellPut() < int(sizeof(OptimizedModel::FileHeader_t)) ) return false;
	const OptimizedModel::FileHeader_t *vtx = static_cast<const OptimizedModel::FileHeader_t *>(bytes.Base());
	if ( vtx->version != OPTIMIZED_MODEL_FILE_VERSION || vtx->checkSum != hdr->checksum ||
		vtx->numLODs != hw->m_NumLODs || vtx->numBodyParts != hdr->numbodyparts ) return false;
	const OptimizedModel::BodyPartHeader_t *bodies =
		StaticPropVtxArray<OptimizedModel::BodyPartHeader_t>(bytes, vtx, vtx->bodyPartOffset, vtx->numBodyParts);
	if ( !bodies ) return false;
	uint32 ordinal = 0;
	uint64 originalBase = 0;
	for ( int body = 0; body < hdr->numbodyparts; ++body )
	{
		const mstudiobodyparts_t *bp = hdr->pBodypart(body);
		if ( bodies[body].numModels != bp->nummodels ) return false;
		const OptimizedModel::ModelHeader_t *models =
			StaticPropVtxArray<OptimizedModel::ModelHeader_t>(bytes, &bodies[body], bodies[body].modelOffset, bodies[body].numModels);
		if ( !models ) return false;
		for ( int mid = 0; mid < bp->nummodels; ++mid )
		{
			const mstudiomodel_t *sm = bp->pModel(mid);
			if ( models[mid].numLODs != vtx->numLODs ) return false;
			const OptimizedModel::ModelLODHeader_t *lods =
				StaticPropVtxArray<OptimizedModel::ModelLODHeader_t>(bytes, &models[mid], models[mid].lodOffset, models[mid].numLODs);
			if ( !lods ) return false;
			uint64 originalModelCount = 0;
			for ( int mesh = 0; mesh < sm->nummeshes; ++mesh )
			{
				const int count = sm->pMesh(mesh)->vertexdata.numLODVertexes[0];
				if ( count < 0 ) return false;
				originalModelCount += uint32(count);
			}
			for ( int lod = 0; lod < vtx->numLODs; ++lod )
			{
				if ( lods[lod].numMeshes != sm->nummeshes ) return false;
				const OptimizedModel::MeshHeader_t *meshes =
					StaticPropVtxArray<OptimizedModel::MeshHeader_t>(bytes, &lods[lod], lods[lod].meshOffset, lods[lod].numMeshes);
				if ( !meshes ) return false;
				uint64 originalMeshOffset = 0;
				for ( int mesh = 0; mesh < sm->nummeshes; ++mesh )
				{
					const mstudiomesh_t *mdlMesh = sm->pMesh(mesh);
					const OptimizedModel::StripGroupHeader_t *groups =
						StaticPropVtxArray<OptimizedModel::StripGroupHeader_t>(bytes, &meshes[mesh],
							meshes[mesh].stripGroupHeaderOffset, meshes[mesh].numStripGroups);
					if ( !groups || mdlMesh->meshid < 0 || mdlMesh->meshid >= hw->m_NumStudioMeshes ) return false;
					const studiomeshdata_t *live = hw->m_pLODs[lod].m_pMeshData ?
						&hw->m_pLODs[lod].m_pMeshData[mdlMesh->meshid] : NULL;
					if ( live && live->m_NumGroup != meshes[mesh].numStripGroups ) return false;
					for ( int group = 0; group < meshes[mesh].numStripGroups; ++group, ++ordinal )
					{
						const OptimizedModel::Vertex_t *vertices =
							StaticPropVtxArray<OptimizedModel::Vertex_t>(bytes, &groups[group], groups[group].vertOffset, groups[group].numVerts);
						if ( !vertices || ordinal == 0xffffffffu ) return false;
						if ( !live ) continue;
						const studiomeshgroup_t &actual = live->m_pMeshGroup[group];
						if ( actual.m_NumVertices != groups[group].numVerts ||
							(actual.m_NumVertices && !actual.m_pGroupIndexToMeshIndex) ) return false;
						if ( !actual.m_pMesh || !actual.m_NumVertices ) continue;
						CRC32_t crc; CRC32_Init(&crc);
						for ( int vi = 0; vi < actual.m_NumVertices; ++vi )
						{
							const uint32 sourceVertex = actual.m_pGroupIndexToMeshIndex[vi];
							const uint64 source = originalBase + originalMeshOffset + sourceVertex;
							if ( sourceVertex != vertices[vi].origMeshVertID ||
								sourceVertex >= uint32(mdlMesh->vertexdata.numLODVertexes[0]) || source > 0xffffffffu ) return false;
							const uint32 index = uint32(source);
							CRC32_ProcessBuffer(&crc, &index, sizeof(index));
						}
						CRC32_Final(&crc);
						DX12StaticPropMeshIdentity identity = {};
						identity.meshToken = uint64(reinterpret_cast<uintptr_t>(actual.m_pMesh));
						identity.meshOrdinal = ordinal; identity.lod = lod;
						identity.vertexCount = actual.m_NumVertices; identity.vertexOrderCRC32 = crc;
						out.meshes.AddToTail(identity);
					}
					originalMeshOffset += uint32(mdlMesh->vertexdata.numLODVertexes[0]);
				}
			}
			originalBase += originalModelCount;
			if ( originalBase > 0xffffffffu ) return false;
		}
	}
	return true;
}
uint32 g_MapGeneration = 0, g_ViewGeneration = 0, g_StaticGeneration = 1;
uint64 g_CasterRegistrationGeneration = 1;
uint64 g_CasterContentGeneration = 1;
bool g_Admitted = false, g_TransmitReady = false;
bool g_ClientLevelShutdown = false;
bool g_DeviceCallbacksRegistered = false;
bool g_DeviceResetPending = false, g_DeviceRestoreComplete = false;
bool g_ResourceResetInProgress = false;
bool g_RuntimeShadowsWereEnabled = true;
char g_Error[256] = "";
CUtlVector<DX12LightingSelectedLight> g_Selected;
CUtlVector<LocalLight_t> g_Locals;
CUtlVector<LocalLight_t> g_Dynamic;
// Client thread: editor updates and the view publication rebuild a single dynamic set.
CUtlVector<DeferredLight_t> g_EditorLights;
struct EditorDirectional_t
{
	Vector travel, radiance;
	int id;
	bool shadow, volumetric;
};
CUtlVector<EditorDirectional_t> g_EditorDirectionals;
int g_EditorSun = -1;
const ProjectedLightDX12 *g_ProjectedRows = nullptr;
int g_ProjectedCount = 0;
// Page owners below this bit index g_Locals. Editor lights use the bit plus a g_Dynamic index.
static const int kDynamicOwnerBit=0x40000000;
LocalLight_t &LightByOwner( int owner )
{
	if ( owner & kDynamicOwnerBit ) return g_Dynamic[owner & ~kDynamicOwnerBit];
	return g_Locals[owner];
}

// §8: BSP entity provenance per g_State.lights record, parsed once at admission from engine->GetMapEntitiesString()
// through ShadowMapLightDiskV7::sourceEntity (BSP block index, worldspawn 0; never a network entindex).
// MAPLIGHT_DIRECTIONAL: light_environment or light_directional, whichever the bake chose as the runtime sun.
enum MapLightClass_t { MAPLIGHT_UNKNOWN=0, MAPLIGHT_LIGHT, MAPLIGHT_SPOT, MAPLIGHT_DIRECTIONAL };
struct MapLightEntity_t { MapLightClass_t classname; int volumetric; }; // volumetric: -1 absent, 0 explicit off, 1 explicit on
CUtlVector<MapLightEntity_t> g_LightEntities;
// §9: live fake spotlight beams: networked point_spotlight beams (C_Beam::OnDataChanged) and the client beams that
// beam_spotlight creates (C_BeamSpotLight::SpotlightCreate); classname is the owner's hspot::BeamClass.
struct SpotlightBeam_t { CHandle<C_Beam> beam; uint32 classname; };
CUtlVector<SpotlightBeam_t> g_SpotlightBeams;
// §9: the map's baked .hspot records (vrad_restir pairs beams with light_spots at compile time); empty without the
// member. g_BakedLightToLocal maps a manifest selected-light index to its g_Locals index (-1 for the sun).
CUtlVector<uint8> g_SpotlightBeamBytes;
const hspot::Beam *g_BakedBeams=NULL;
uint32 g_BakedBeamCount=0;
CUtlVector<int> g_BakedLightToLocal;
// §9: beam -> g_Locals index and baked record for the current main-volume scope; many beams may share one light.
struct SpotlightPair_t { CHandle<C_Beam> beam; int light, record; };
CUtlVector<SpotlightPair_t> g_SpotlightPairs;
// True between ShadowMapsDX12_BeginVolumetrics/EndVolumetrics (the client's enabled main-volume scope).
bool g_VolumeScope=false;

int g_Sun = -1;
uint32 g_SelectionFrame=0xffffffffu, g_FramePromotions=0, g_FrameDemotions=0;
bool g_FrameShadowsEnabled=true;
bool g_FrameEditorPreview=false;
// Failure resolution. A failed receiver view (its CPU build, or the backend's check of its packet) only costs that view
// its realtime lights: its draws take the backend's neutral packet. Main views failing kViewFailureLimit frames in a row
// suspend realtime shadows for the map (views stay unshadowed, lit by the selected lights). A map-level failure keeps
// the map on its own lighting; only a REJECTED native bridge disconnects.
static const int kViewFailureLimit=3;
bool g_BuildingView=false, g_ViewFailed=false, g_ShadowsSuspended=false, g_TransmitWarned=false;
int g_FailedMainViews=0;
char g_ViewError[256]="";
CShadowCameraPvs g_CameraPvs;
// Sun sky clip (shadow_sky_clip.hlsli): the map's sky faces, read once at admission, keyed by sealed region
// (areas joined through their area portals) so a 3D-skybox room's sky never clips the main map. The entry
// subset (faces the sun ray crosses INTO playable space) is selected for the admitted sun travel.
struct SunSkyLeaf_t { short area; bool solid; int firstFace, faceCount; };
struct SunSkyFace_t { Vector normal; int firstVertex, vertexCount, region; };
struct SunSkyMesh_t
{
	SunSkyMesh_t() : travelValid(false) {}
	CUtlVector<SunSkyLeaf_t> leaves;
	CUtlVector<int> areaRegions;		// union-find root per area; area 0 is void
	CUtlVector<SunSkyFace_t> faces;		// model-0 SURF_SKY faces, polygon order
	CUtlVector<Vector> vertices;
	CUtlVector<int> entryFaces;			// faces with dot(normal, travel) > 0
	Vector travel;
	bool travelValid;
	void Clear() { leaves.Purge(); areaRegions.Purge(); faces.Purge(); vertices.Purge(); entryFaces.Purge(); travelValid=false; }
	int Region( int area ) const
	{
		if ( area<=0 || area>=areaRegions.Count() ) return -1;
		while ( areaRegions[area]!=area ) area=areaRegions[area];
		return area;
	}
};
SunSkyMesh_t g_SunSky;
ShadowPage g_SunSkyTarget = nullptr;
const float kSunSkyClipBiasUnits = 2.0f; // world units a caster may sit on the sun side of its sky entry before it is clipped
const int kSunSkyClipOff = -2;			// sunSkyRegion while r_shadowmap_sky_clip is 0 (-1 = unknown region, every entry face)
CUtlVector<float> g_FreeSlotSeconds;
bool g_HaveSelectionView=false;
Vector g_LastSelectionOrigin;
CUtlVector<ShadowLightRank_t> g_LightRanks;
// Client thread, main receiver only. Scratch capacity follows light admission; planning and rendering never grow it.
enum StaticChartJobKind_t { STATIC_UPDATE, STATIC_SHRINK, STATIC_UPGRADE, STATIC_REFINE, STATIC_PREFETCH };
struct StaticChartJob_t
{
	StaticChartJobKind_t kind;
	int owner, face, missing, samples, level;
	bool cold;
	uint32 lightId;
	float importance, distanceSquared;
};
struct StaticAtlasVictim_t { int owner, lastReceiver, lastWanted; uint32 lightId; };
CUtlVector<StaticChartJob_t> g_StaticJobs;
CUtlVector<StaticAtlasVictim_t> g_StaticVictims;
uint64 g_StaticMissingTexels = 0, g_StaticEvictableTexels = 0;
uint32 g_FrameStaticInvalidations=0;
uint64 g_StaticRendersTotal=0, g_StaticInvalidationsTotal=0;
bool g_StaticPrimed=false;
ShadowMapClientMapState g_State;
uint32 g_MapCounter = 0;
char g_MapName[MAX_PATH] = "";

uint32 g_DepthFrame = 0xffffffffu, g_FrameDepthRenders = 0;
uint64 g_FrameDepthCopyPixels = 0;
// LOCAL atlas COW only, not the four 2048-square sun cascade restores.
uint32 g_PageCopyFrame = 0xffffffffu, g_FramePageCopies = 0;
uint32 FramePageCopies() { return g_PageCopyFrame==g_DepthFrame ? g_FramePageCopies : 0; }
uint32 g_FrameRigidLayerRebuilds=0;
ShadowFrameViewStats_t g_FrameViewStats[SHADOWMAP_VIEW_VIEWMODEL+1]={};
CUtlVector<ShadowRigidEvent_t> g_FrameRigidEvents;
CUtlVector<EHANDLE> g_SpawnedRenderables;

class CShadowMapFixtureRenderable : public C_BaseAnimating
{
public:
	CShadowMapFixtureRenderable()
	{
		SetPlaybackRate( 0 );
	}
};

void DestroySpawnedRenderables()
{
	if ( !g_SpawnedRenderables.Count() )
		return;

	int destroyed = 0;
	for ( int i = 0; i < g_SpawnedRenderables.Count(); ++i )
	{
		C_BaseEntity *entity = g_SpawnedRenderables[i].Get();
		if ( entity )
		{
			entity->Release();
			++destroyed;
		}
	}
	g_SpawnedRenderables.Purge();
	Msg( "ShadowMapSpawnRenderables: destroyed=%d\n", destroyed );
}

void ResetMapState()
{
	g_State.mapGeneration=0; g_State.featureMap=false; g_State.runtimeActive=false; g_State.failed=false;
	g_State.nativeMapGeneration=0;
	g_State.selectedMode=SHADOWMAP_MODE_LDR; g_State.error[0]='\0';
	// Invalidate every borrowed sidecar view before reusing its backing bytes.
	g_State.lights=NULL; g_State.lightCount=0; g_State.sunLightIndex=-1; g_LightEntities.RemoveAll();
	memset(&g_State.manifest,0,sizeof(g_State.manifest)); g_State.rshdBytes.RemoveAll();
	g_BakedBeams=NULL; g_BakedBeamCount=0; g_SpotlightBeamBytes.RemoveAll(); g_BakedLightToLocal.RemoveAll();
	g_CameraPvs.Clear(); g_SunSky.Clear(); g_CasterSkyRegions.Purge(); g_DetailLeafSkyRegions.Purge(); g_FreeSlotSeconds.Purge();
	g_SkyRegionSlots.Purge();
	g_State.worldMins.Init(); g_State.worldMaxs.Init();
	g_RequestedResLevel=-1;
	ResetStaticCharts();
	g_ViewFailed=false; g_ShadowsSuspended=false; g_TransmitWarned=false; g_FailedMainViews=0; g_ViewError[0]='\0';
}

class CShadowViewData;
CUtlVector<CShadowViewData *> g_ViewPool, g_ViewStack, g_PendingViews;
int g_OrdinaryAutoexecFrames = 0;
CShadowViewData *g_LastMain = NULL;
ShadowStats_t g_LastStats = {};

void DropReceiverGeneration( bool disableHighres );
// The map continues on its own lighting: enhanced lighting off in the backend, the lighting map unloaded (its failed
// status would otherwise block presentation), and no client runtime. g_State.error keeps the reason for r_shadowmap_stats.
// The backend warns once, with the reason, when it drops the map's enhanced lighting.
void FallBackToNativeLighting()
{
	if ( !g_Highres ) Warning( "Shadowmaps: %s continues with its own lighting: %s\n", g_MapName[0] ? g_MapName : "the map", g_Error );
	DropReceiverGeneration( true );
	if ( g_Lighting && g_MapGeneration ) g_Lighting->UnloadMap(g_MapGeneration);
	g_MapGeneration=0; g_State.mapGeneration=0;
	g_Admitted=false; g_State.runtimeActive=false;
	g_Error[0]='\0';
}

bool FailView( const char *error )
{
	if ( !g_ViewFailed ) V_strncpy( g_ViewError, error && *error ? error : SHADOWMAP_ERR_RESIDENCY, sizeof(g_ViewError) );
	g_ViewFailed=true;
	return false;
}
// Shadow work of the current receiver view stops on a map-level error or on this view's own failure.
bool ShadowWorkFailed()
{
	return g_Error[0] || g_ViewFailed;
}

// A failed view resolves itself (the next frame rebuilds it); repeated main-view failures suspend realtime shadows.
void NoteViewFailure( const char *error, bool mainView )
{
	static double lastWarning=-1.0;
	const double now=Plat_FloatTime();
	if ( lastWarning<0.0 || now-lastWarning>5.0 )
	{
		Warning( "Shadowmaps: view skipped its realtime lights this frame: %s\n", error );
		lastWarning=now;
	}
	if ( !mainView || g_ShadowsSuspended ) return;
	if ( ++g_FailedMainViews>=kViewFailureLimit )
	{
		g_ShadowsSuspended=true;
		Warning( "Shadowmaps: realtime shadows suspended on %s after %d failed frames (%s); enhanced lighting stays\n",
			g_MapName, g_FailedMainViews, error );
	}
}

bool Fail( const char *error, char *dst = NULL, int bytes = 0 )
{
	if ( !dst && g_BuildingView ) return FailView( error );
	V_strncpy( g_Error, error && *error ? error : SHADOWMAP_ERR_RESIDENCY, sizeof(g_Error) );
	g_Admitted = false;
	g_State.failed=g_State.featureMap; g_State.runtimeActive=false;
	V_strncpy(g_State.error,g_Error,sizeof(g_State.error));
	if ( dst && bytes > 0 ) V_strncpy( dst, g_Error, bytes );
	// Admission failures fall back in ShadowMapsDX12_LevelInitPreEntity, a runtime failure here.
	if ( !dst && !g_ClientLevelShutdown ) FallBackToNativeLighting();
	return false;
}

void ResolveLightingInterface()
{
	CreateInterfaceFn factory=Sys_GetFactory("shaderapidx12");
	g_Lighting=factory?static_cast<IShaderAPIDX12LightingV2 *>(factory(SHADERAPIDX12_LIGHTING_INTERFACE_VERSION,NULL)):NULL;
	g_Highres=factory?static_cast<IShaderAPIDX12HighresLightmaps *>(factory(SHADERAPIDX12_HIGHRES_INTERFACE_VERSION,NULL)):NULL;
	g_ShaderAPIDX12=factory?static_cast<IShaderAPIDX12 *>(factory(SHADERAPIDX12_INTERFACE_VERSION,NULL)):NULL;
	g_CasterDraw = static_cast<IMatCasterDX12 *>( materials->QueryInterface( MATCASTER_DX12_INTERFACE_VERSION ) );
	g_PassMaterials = static_cast<IMaterialSystemDX12 *>( materials->QueryInterface( MATERIALSYSTEM_DX12_INTERFACE_VERSION ) );
}

void RefreshDepthRestoreVars()
{
	if ( g_RestoreSource && g_RestoreVarGeneration == g_PassMaterials->GetMaterialVarGeneration() )
		return;
	g_RestoreSource = g_DepthRestore->FindVar( "$srcdepth", nullptr );
	g_RestoreOffset = g_DepthRestore->FindVar( "$texeloffset", nullptr );
	g_RestoreWrap = g_DepthRestore->FindVar( "$wrap", nullptr );
	g_ResampleSource = g_DepthResample->FindVar( "$srcdepth", nullptr );
	g_ResampleTexel = g_DepthResample->FindVar( "$sourcetexel", nullptr );
	g_ResampleRect = g_DepthResample->FindVar( "$sourcerect", nullptr );
	g_ResampleBias = g_DepthResample->FindVar( "$bias", nullptr );
	g_HistoryClean = g_ShadowHistory->FindVar( "$cleandepth", nullptr );
	g_HistoryPrevious = g_ShadowHistory->FindVar( "$history", nullptr );
	g_HistoryChart = g_ShadowHistory->FindVar( "$chart", nullptr );
	g_RestoreVarGeneration = g_PassMaterials->GetMaterialVarGeneration();
}

// Re-snapshots every loaded material without touching VMT variables or native geometry (ReloadMaterials would release/restore).
void RefreshAllPrecachedMaterials()
{
	for ( MaterialHandle_t h=materials->FirstMaterial(); h!=materials->InvalidMaterial(); h=materials->NextMaterial(h) )
	{
		IMaterial *material=materials->GetMaterial(h);
		if ( material && g_PassMaterials->IsMaterialPrecached( material ) ) material->RefreshPreservingMaterialVars();
	}
}
// Receivers leave the enhanced route while a map runs (a map load re-snapshots in shaderapidx12 at R_LevelInit): every
// material snapshot records the receiver and native generations it was built for, so inside one material transaction
// (the old generation's queued draws drain first) both change and every precached material re-snapshots for native
// lighting. Without the refresh each later draw of a lit shader is refused as stale.
void DropReceiverGeneration( bool disableHighres )
{
	auto *host = g_PassMaterials ? static_cast<materialsystem_mod::IMaterialSystemDX12Host *>(
		materials->QueryInterface( materialsystem_mod::kDX12HostVersion ) ) : nullptr;
	if ( host ) host->BeginMaterialTransaction();
	if ( disableHighres && g_Highres ) g_Highres->DisableMap( g_Error );
	if ( g_Lighting ) g_Lighting->SetReceiverFeatureGeneration(0);
	if ( g_PassMaterials ) RefreshAllPrecachedMaterials();
	if ( host ) host->EndMaterialTransaction();
}

void ShadowMapReleaseFunc( int /* nChangeFlags */ )
{
	if ( !ThreadInMainThread() ) Error("Shadowmaps: material release callback left the main thread\n");
	if ( g_ClientLevelShutdown || !g_Admitted || g_Error[0] ) return;
	// Do not touch targets or enqueue scopes while the material system owns its
	// release transaction. Its native callback has already invalidated the atlas.
	g_DeviceResetPending=true; g_DeviceRestoreComplete=false;
}

void ShadowMapRestoreFunc( int )
{
	if ( !ThreadInMainThread() ) Error("Shadowmaps: material restore callback left the main thread\n");
	if ( g_ClientLevelShutdown || !g_Admitted || g_Error[0] ) return;
	// Registration follows native domain admission, hence the certified forward
	// dispatcher reaches us after both engine and native bridge restoration.
	// Only latch here: ReloadMaterials/readmission must not reenter that lock.
	g_DeviceResetPending=true; g_DeviceRestoreComplete=true;
}

void RegisterDeviceCallbacks()
{
	if ( g_DeviceCallbacksRegistered ) return;
	materials->AddReleaseFunc(ShadowMapReleaseFunc);
	materials->AddRestoreFunc(ShadowMapRestoreFunc);
	g_DeviceCallbacksRegistered=true;
}


struct CShadowBspFile
{
	CShadowBspFile( const char *path ) : handle(g_pFullFileSystem->Open(path,"rb","GAME")), bytes(0)
	{ if ( handle!=FILESYSTEM_INVALID_HANDLE ) bytes=g_pFullFileSystem->Size(handle); }
	~CShadowBspFile() { if ( handle!=FILESYSTEM_INVALID_HANDLE ) g_pFullFileSystem->Close(handle); }
	FileHandle_t handle;
	uint32 bytes;
};

bool ReadBspBytes( void *context, uint32 offset, uint32 bytes, void *out )
{
	CShadowBspFile &file=*static_cast<CShadowBspFile *>(context);
	if ( file.handle==FILESYSTEM_INVALID_HANDLE || offset>INT_MAX || bytes>INT_MAX || (uint64)offset+bytes>file.bytes ) return false;
	g_pFullFileSystem->Seek(file.handle,(int)offset,FILESYSTEM_SEEK_HEAD);
	return g_pFullFileSystem->Read(out,(int)bytes,file.handle)==(int)bytes;
}

template<class T>
bool ReadShadowPvsLump( CShadowBspFile &file, const ShadowMapBspLumpInfo &lump, int maximum, CUtlVector<T> &out )
{
	if ( lump.uncompressedSize || lump.filelen%sizeof(T) || lump.filelen/sizeof(T)>(uint32)maximum ) return false;
	out.SetCount(lump.filelen/sizeof(T));
	return !lump.filelen || ReadBspBytes(&file,lump.fileofs,lump.filelen,out.Base());
}

template<class T>
void UnpackLeaves( const CUtlVector<T> &records )
{
	g_CameraPvs.leafClusters.SetCount(records.Count()); g_SunSky.leaves.SetCount(records.Count());
	for ( int i=0;i<records.Count();++i )
	{
		g_CameraPvs.leafClusters[i]=records[i].cluster;
		SunSkyLeaf_t &leaf=g_SunSky.leaves[i];
		leaf.area=records[i].area; leaf.firstFace=records[i].firstleafface; leaf.faceCount=records[i].numleaffaces;
		leaf.solid=(records[i].contents&CONTENTS_SOLID)!=0;
	}
}
bool ReadCameraPvs( CShadowBspFile &file, const ShadowMapBspLumpInfo *lumps )
{
	if ( lumps[LUMP_PLANES].version || lumps[LUMP_NODES].version || lumps[LUMP_VISIBILITY].version ||
		!ReadShadowPvsLump(file,lumps[LUMP_PLANES],MAX_MAP_PLANES,g_CameraPvs.planes) ||
		!ReadShadowPvsLump(file,lumps[LUMP_NODES],MAX_MAP_NODES,g_CameraPvs.nodes) ||
		!ReadShadowPvsLump(file,lumps[LUMP_VISIBILITY],MAX_MAP_VISIBILITY,g_CameraPvs.visibility) ) return false;
	const ShadowMapBspLumpInfo &leaves=lumps[LUMP_LEAFS];
	if ( leaves.version==0 )
	{
		CUtlVector<dleaf_version_0_t> records;
		if ( !ReadShadowPvsLump(file,leaves,MAX_MAP_LEAFS,records) ) return false;
		UnpackLeaves(records);
	}
	else if ( leaves.version==1 )
	{
		CUtlVector<dleaf_version_1_t> records;
		if ( !ReadShadowPvsLump(file,leaves,MAX_MAP_LEAFS,records) ) return false;
		UnpackLeaves(records);
	}
	else if ( leaves.version==LUMP_LEAFS_VERSION )
	{
		CUtlVector<dleaf_t> records;
		if ( !ReadShadowPvsLump(file,leaves,MAX_MAP_LEAFS,records) ) return false;
		UnpackLeaves(records);
	}
	else return false;
	return g_CameraPvs.Validate();
}

// After ReadCameraPvs. Every model-0 SURF_SKY face as a polygon with its front normal (vbsp stores the face's own
// plane, already oriented toward the empty side; dface_t::side only records the node side) and the sealed region of
// the non-solid leaves that reference it (-1: none). Malformed references fail admission like the PVS.
bool ReadSunSkyFaces( CShadowBspFile &file, const ShadowMapBspLumpInfo *lumps )
{
	CUtlVector<dmodel_t> models; CUtlVector<dface_t> faces; CUtlVector<texinfo_t> texinfos;
	CUtlVector<int> surfedges; CUtlVector<uint8> edges; CUtlVector<dvertex_t> vertexes;
	CUtlVector<unsigned short> leafFaces; CUtlVector<darea_t> areas; CUtlVector<dareaportal_t> portals;
	if ( lumps[LUMP_MODELS].version || lumps[LUMP_FACES].version>1 || lumps[LUMP_TEXINFO].version || lumps[LUMP_SURFEDGES].version ||
		lumps[LUMP_EDGES].version>LUMP_EDGES_VERSION || lumps[LUMP_VERTEXES].version || lumps[LUMP_LEAFFACES].version || lumps[LUMP_AREAS].version || lumps[LUMP_AREAPORTALS].version ||
		!ReadShadowPvsLump(file,lumps[LUMP_MODELS],MAX_MAP_MODELS,models) || !models.Count() ||
		!ReadShadowPvsLump(file,lumps[LUMP_FACES],MAX_MAP_FACES,faces) || !ReadShadowPvsLump(file,lumps[LUMP_TEXINFO],MAX_MAP_TEXINFO,texinfos) ||
		!ReadShadowPvsLump(file,lumps[LUMP_SURFEDGES],MAX_MAP_SURFEDGES,surfedges) || !ReadShadowPvsLump(file,lumps[LUMP_EDGES],MAX_MAP_EDGES*(int)sizeof(dedge_t),edges) ||
		!ReadShadowPvsLump(file,lumps[LUMP_VERTEXES],MAX_MAP_VERTS,vertexes) || !ReadShadowPvsLump(file,lumps[LUMP_LEAFFACES],MAX_MAP_LEAFFACES,leafFaces) ||
		!ReadShadowPvsLump(file,lumps[LUMP_AREAS],MAX_MAP_AREAS,areas) || !ReadShadowPvsLump(file,lumps[LUMP_AREAPORTALS],MAX_MAP_AREAPORTALS,portals) ) return false;
	const int edgesVersion=(int)lumps[LUMP_EDGES].version, edgeBytes=EdgeLumpRecordSize(edgesVersion);
	if ( edges.Count()%edgeBytes ) return false;
	const int edgeCount=edges.Count()/edgeBytes;
	const dmodel_t &world=models[0];
	if ( world.firstface<0 || world.numfaces<0 || world.firstface>faces.Count()-world.numfaces ) return false;
	CUtlVector<int> skyIndex; skyIndex.SetCount(faces.Count());
	for ( int i=0;i<faces.Count();++i ) skyIndex[i]=-1;
	for ( int f=world.firstface;f<world.firstface+world.numfaces;++f )
	{
		const dface_t &face=faces[f];
		if ( face.texinfo<0 || face.texinfo>=texinfos.Count() || !(texinfos[face.texinfo].flags&SURF_SKY) ) continue;
		if ( face.planenum>=g_CameraPvs.planes.Count() || face.numedges<3 || face.firstedge<0 || face.firstedge>surfedges.Count()-face.numedges ) return false;
		SunSkyFace_t sky;
		sky.normal=g_CameraPvs.planes[face.planenum].normal;
		sky.firstVertex=g_SunSky.vertices.Count(); sky.vertexCount=face.numedges; sky.region=-1;
		for ( int e=0;e<face.numedges;++e )
		{
			const int surfedge=surfedges[face.firstedge+e];
			if ( surfedge==INT_MIN ) return false;
			const int edgeIndex=surfedge<0?-surfedge:surfedge;
			if ( edgeIndex>=edgeCount ) return false;
			const unsigned int v=EdgeLumpVertex(edges.Base(),edgesVersion,edgeIndex,surfedge<0?1:0);
			if ( v>=(unsigned int)vertexes.Count() ) return false;
			g_SunSky.vertices.AddToTail(vertexes[v].point);
		}
		skyIndex[f]=g_SunSky.faces.AddToTail(sky);
	}
	g_SunSky.areaRegions.SetCount(areas.Count());
	for ( int a=0;a<areas.Count();++a ) g_SunSky.areaRegions[a]=a;
	for ( int a=1;a<areas.Count();++a )
	{
		const darea_t &area=areas[a];
		if ( area.numareaportals<0 || area.firstareaportal<0 || area.firstareaportal>portals.Count()-area.numareaportals ) return false;
		for ( int p=area.firstareaportal;p<area.firstareaportal+area.numareaportals;++p )
		{
			const int other=portals[p].otherarea;
			if ( other<=0 || other>=areas.Count() ) continue;
			const int rootA=g_SunSky.Region(a), rootB=g_SunSky.Region(other);
			if ( rootA!=rootB ) g_SunSky.areaRegions[rootB]=rootA;
		}
	}
	for ( int l=0;l<g_SunSky.leaves.Count();++l )
	{
		const SunSkyLeaf_t &leaf=g_SunSky.leaves[l];
		if ( leaf.solid || leaf.area<=0 ) continue;
		if ( leaf.firstFace<0 || leaf.faceCount<0 || leaf.firstFace>leafFaces.Count()-leaf.faceCount ) return false;
		for ( int k=leaf.firstFace;k<leaf.firstFace+leaf.faceCount;++k )
		{
			if ( leafFaces[k]>=faces.Count() ) return false;
			const int sky=skyIndex[leafFaces[k]];
			if ( sky>=0 && g_SunSky.faces[sky].region<0 ) g_SunSky.faces[sky].region=g_SunSky.Region(leaf.area);
		}
	}
	return true;
}

void SelectSunSkyEntryFaces( const Vector &travel )
{
	if ( g_SunSky.travelValid && g_SunSky.travel==travel ) return;
	g_SunSky.travel=travel; g_SunSky.travelValid=true; g_SunSky.entryFaces.RemoveAll();
	for ( int f=0;f<g_SunSky.faces.Count();++f )
		if ( DotProduct(g_SunSky.faces[f].normal,travel)>0 ) g_SunSky.entryFaces.AddToTail(f);
}

// Sealed region of the leaf containing a point through the camera PVS tree; -1 in solid, void or without areas.
int SunSkyRegionForPoint( const Vector &point )
{
	if ( !g_CameraPvs.nodes.Count() || !point.IsValid() ) return -1;
	int node=0;
	while ( node>=0 )
	{
		const dplane_t &plane=g_CameraPvs.planes[g_CameraPvs.nodes[node].planenum];
		node=g_CameraPvs.nodes[node].children[DotProduct(point,plane.normal)-plane.dist>=0 ? 0 : 1];
	}
	const SunSkyLeaf_t &leaf=g_SunSky.leaves[-1-node];
	return leaf.solid ? -1 : g_SunSky.Region(leaf.area);
}
int CasterSkyIndex( IClientRenderable *renderable, bool create )
{
	const ClientRenderHandle_t handle=renderable->RenderHandle();
	const bool registered=handle!=INVALID_CLIENT_RENDER_HANDLE && handle!=DETAIL_PROP_RENDER_HANDLE;
	if ( registered && handle<g_SkyRegionSlots.Count() )
	{
		int i=g_SkyRegionSlots[handle].index;
		if ( i>=0 && g_CasterSkyRegions.IsValidIndex(i) && g_CasterSkyRegions.Key(i)==renderable ) return i;
	}
	int i=g_CasterSkyRegions.Find(renderable);
	if ( create && i==g_CasterSkyRegions.InvalidIndex() ) i=g_CasterSkyRegions.Insert(renderable);
	if ( registered && i!=g_CasterSkyRegions.InvalidIndex() )
	{
		if ( handle>=g_SkyRegionSlots.Count() ) g_SkyRegionSlots.SetCountNonDestructively(handle+1);
		g_SkyRegionSlots[handle].index=i;
	}
	return i;
}

int CacheCasterSkyRegion( IClientRenderable *renderable, const Vector &origin )
{
	if ( !renderable || !origin.IsValid() ) return -1;
	int index = CasterSkyIndex(renderable,true);
	CasterSkyRegion_t &cached = g_CasterSkyRegions[index];
	if ( cached.mapCounter != g_MapCounter || cached.origin != origin )
	{
		cached.origin = origin;
		cached.mapCounter = g_MapCounter;
		cached.region = SunSkyRegionForPoint( origin );
	}
	return cached.region;
}

// Both optional members are stored uncompressed. Read the directory once, including for older sidecars.
bool ReadLightMembers( CShadowBspFile &light, const ShadowMapBspLumpInfo &pak, const char *asset,
	CUtlVector<uint8> &beams, CUtlVector<uint8> &edits )
{
	beams.RemoveAll();
	if ( !pak.filelen ) return true;
	char name[sizeof(g_State.manifest.header->assetPath)];
	V_strncpy( name, asset, sizeof( name ) );
	V_StripExtension(name,name,sizeof(name)); V_strncat(name,".hspot",sizeof(name),COPY_ALL_CHARACTERS);
	const uint32 nameBytes=(uint32)V_strlen(name);
	char editName[sizeof( name )];
	V_StripExtension( name, editName, sizeof( editName ) );
	V_strncat( editName, ".ledit", sizeof( editName ), COPY_ALL_CHARACTERS );
	ZIP_EndOfCentralDirRecord end={}; bool compatible=true;
	if ( !hlight::LocatePakDirectory(ReadBspBytes,&light,pak,end,compatible) ) return false;
	CUtlVector<uint8> directory; directory.SetCount((int)end.centralDirectorySize);
	if ( directory.Count() && !ReadBspBytes(&light,pak.fileofs+end.startOfCentralDirOffset,end.centralDirectorySize,directory.Base()) ) return false;
	uint32 cursor=0;
	for ( uint32 i=0;i<end.nCentralDirectoryEntries_Total;++i )
	{
		ZIP_FileHeader entry;
		if ( sizeof(entry)>end.centralDirectorySize-cursor ) return false;
		memcpy(&entry,directory.Base()+cursor,sizeof(entry)); cursor+=sizeof(entry);
		if ( entry.signature!=PKID(1,2) || entry.diskNumberStart ) return false;
		const uint32 span=entry.fileNameLength+(compatible ? uint32(entry.extraFieldLength)+entry.fileCommentLength : 0);
		if ( span>end.centralDirectorySize-cursor ) return false;
		const char *member = (const char *)directory.Base() + cursor;
		const bool isEdit = entry.fileNameLength == nameBytes && !V_strnicmp( member, editName, nameBytes );
		if ( isEdit || ( entry.fileNameLength == nameBytes && !V_strnicmp( member, name, nameBytes ) ) )
		{
			CUtlVector<uint8> &dst = isEdit ? edits : beams;
			const uint32 limit = isEdit ? LightOverrides::kMaxBytes : ( 1u << 20 );
			if ( dst.Count() || entry.compressionMethod || entry.compressedSize != entry.uncompressedSize ||
				!entry.uncompressedSize || entry.uncompressedSize > limit ) return false;
			const uint64 data=uint64(entry.relativeOffsetOfLocalHeader)+sizeof(ZIP_LocalFileHeader)+entry.fileNameLength+entry.extraFieldLength;
			if ( data+entry.compressedSize>pak.filelen ) return false;
			dst.SetCount( entry.uncompressedSize + ( isEdit ? 1 : 0 ) );
			if ( !ReadBspBytes( &light, uint32( pak.fileofs + data ), entry.uncompressedSize, dst.Base() ) )
				return false;
			if ( isEdit )
			{
				if ( memchr( dst.Base(), 0, entry.uncompressedSize ) ) return false;
				dst.Tail() = 0;
			}
		}
		cursor+=span;
	}
	return true;
}

static bool ReadEntityLump( CShadowBspFile &file, const ShadowMapBspLumpInfo &entities, CUtlVector<char> &data )
{
	return (uint64)entities.fileofs + entities.filelen <= file.bytes &&
		ReadShadowPvsLump( file, entities, INT_MAX, data ) && data.Count() && !data.Tail();
}

bool ReadMapMetadata( const char *mapName, ShadowMapClientMapState &state, CUtlVector<uint8> &beams,
	CUtlVector<char> &bakedEntities, KeyValues *overrides, char *error, int errorBytes, const uint32 *draftCRC = nullptr )
{
	// The live state must not see Fail() while probing a replacement sidecar.
	const bool replacing = draftCRC != nullptr;
	auto reject = [&]( const char *reason )
	{
		if ( !replacing ) return Fail( reason, error, errorBytes );
		V_strncpy( error, reason, errorBytes );
		return false;
	};
	bool preview = false;
	char name[MAX_PATH],path[MAX_PATH],lightPath[MAX_PATH];
	V_strncpy(name,mapName && *mapName ? mapName : engine->GetLevelName(),sizeof(name));
	V_FixSlashes(name,'/'); V_StripExtension(name,name,sizeof(name));
	if ( !V_strnicmp(name,"maps/",5) ) V_snprintf(path,sizeof(path),"%s.bsp",name);
	else V_snprintf(path,sizeof(path),"maps/%s.bsp",name);
	if ( !g_pFullFileSystem || !hlight::RuntimeSidecarPath( g_pFullFileSystem, path,
			engine->IsClientLocalToActiveServer(), lightPath, sizeof( lightPath ), &preview ) || ( replacing && !preview ) )
		return reject( SHADOWMAP_ERR_INVALID_METADATA );
	state.featureMap = g_pFullFileSystem->FileExists( lightPath, "GAME" );
	if ( !state.featureMap ) return replacing ? reject( "Missing preview" ) : true;
	CShadowBspFile light(lightPath);
	ShadowMapBspLumpInfo lightLumps[HEADER_LUMPS];
	uint32 offset,bytes,version,flags; bool compressed;
	if ( !ShadowMap_ReadBspDirectory(ReadBspBytes,&light,lightLumps,offset,bytes,version,compressed,flags) || compressed || !bytes ||
		bytes>hlight::kMaxFileBytes || (uint64)offset+bytes>light.bytes )
		return reject( SHADOWMAP_ERR_INVALID_METADATA ": unreadable .light manifest" );
	if ( version!=hlight::kManifestVersion )
		return reject( SHADOWMAP_ERR_INVALID_METADATA ": outdated .light; rebake with -restir_shadowmaps" );
	state.rshdBytes.SetCount( int( bytes ) );
	if ( !ReadBspBytes( &light, offset, bytes, state.rshdBytes.Base() ) ) return reject( SHADOWMAP_ERR_INVALID_METADATA );
	char reason[256]={0};
	if ( !hlight::ValidateManifest( state.rshdBytes.Base(), bytes, flags, state.manifest, reason, sizeof( reason ) ) )
		return reject( reason );
	CUtlVector<uint8> edits;
	if ( !ReadLightMembers( light, lightLumps[LUMP_PAKFILE], state.manifest.header->assetPath, beams, edits ) )
		return reject( SHADOWMAP_ERR_INVALID_METADATA ": unreadable lighting members" );
	// A concurrent save or a stale child output must not replace the lighting the user is editing.
	if ( replacing && ( !edits.Count() || CRC32_ProcessSingleBuffer( edits.Base(), edits.Count() - 1 ) != *draftCRC ) )
		return reject( "Preview does not match the saved edits" );
	CShadowBspFile file(path);
	ShadowMapBspLumpInfo lumps[HEADER_LUMPS];
	uint32 mapOffset,mapBytes,mapVersion,mapFlags; bool mapCompressed;
	if ( !ShadowMap_ReadBspDirectory(ReadBspBytes,&file,lumps,mapOffset,mapBytes,mapVersion,mapCompressed,mapFlags) )
		return reject( SHADOWMAP_ERR_INVALID_METADATA ": unreadable BSP directory" );
	int modelIndex=modelinfo->GetModelIndex(path);
	const model_t *world=modelIndex>=0 ? modelinfo->GetModel(modelIndex) : NULL;
	if ( !world || modelinfo->GetModelType( world ) != mod_brush ) return reject( SHADOWMAP_ERR_INVALID_METADATA );
	modelinfo->GetModelBounds( world, state.worldMins, state.worldMaxs );
	// Ordinary maps haven't needed caster PVS or sky polygons yet. Reuse them across all later bakes.
	if ( !replacing || !g_State.runtimeActive )
	{
		g_CameraPvs.Clear();
		g_SunSky.Clear();
		if ( !ReadCameraPvs( file, lumps ) || !ReadSunSkyFaces( file, lumps ) )
		{
			g_CameraPvs.Clear();
			g_SunSky.Clear();
			return reject( SHADOWMAP_ERR_INVALID_METADATA ": malformed PVS or sky geometry" );
		}
	}

	// The baker indexes the BSP, not the gameplay .lmp files. A numbered override can reorder
	// entities without moving a single light. Reuse the engine string only on unpatched maps.
	char firstOverride[MAX_PATH];
	clientdll->GenerateLumpFileName( path, firstOverride, sizeof( firstOverride ), 0 );
	if ( edits.Count() || g_pFullFileSystem->FileExists( firstOverride ) )
	{
		if ( !ReadEntityLump( file, lumps[LUMP_ENTITIES], bakedEntities ) )
		{
			Warning( "Cannot read original entities for %s; disabling authored light shafts\n", path );
			bakedEntities.SetCount( 1 );
			bakedEntities[0] = '\0';
		}
		if ( edits.Count() )
		{
			char crc[9];
			LightOverrides::Identity( bakedEntities.Base(), bakedEntities.Count(), crc );
			if ( !LightOverrides::Parse( lightPath, (const char *)edits.Base(), crc, overrides ) )
				return reject( SHADOWMAP_ERR_INVALID_METADATA ": invalid light overrides" );
		}
	}
	return true;
}
ShadowPage CreateShadowDepthPage( const char *label, int width, int height )
{
	// Distinct pages can outlive atlas repacking while an ordered view still leases them.
	static uint64 serial = 0;
	char name[128];
	V_snprintf( name, sizeof( name ), "%s_%llu", label, static_cast<unsigned long long>( ++serial ) );
	ITexture *page = materials->CreateNamedRenderTargetTextureEx( name, width, height, RT_SIZE_LITERAL,
		IMAGE_FORMAT_R32F, MATERIAL_RT_DEPTH_ONLY, 0, 0 );
	if ( page )
	{
		CMatRenderContextPtr context( materials );
		auto *native = g_PassMaterials->QueryRenderContext( context, MATRENDERCONTEXT_DX12_INTERFACE_VERSION );
		context->PushRenderTargetAndViewport( page, page, 0, 0, width, height );
		native->ClearDepthRect( { 0, 0, width, height }, 1.f );
		context->PopRenderTargetAndViewport();
	}
	return page;
}

CUtlVector<ShadowPage> g_RetiredPages;

void ReleaseShadowPage( ShadowPage page )
{
	page->Release();
	page->DeleteIfUnreferenced();
}

void DestroyTarget( ShadowPage &target )
{
	if ( !target ) return;
	// Retiring a page can run before the next receiver view or during teardown.
	// Don't recache an uncached material just to clear a binding it no longer owns.
	if ( g_DepthRestore.IsValid() )
	{
		RefreshDepthRestoreVars();
		if ( g_RestoreSource->IsTexture() && g_RestoreSource->GetTextureValue() == target )
			g_RestoreSource->SetTextureValue( nullptr );
		if ( g_ResampleSource->IsTexture() && g_ResampleSource->GetTextureValue() == target )
			g_ResampleSource->SetTextureValue( nullptr );
		for ( IMaterialVar *var : { g_HistoryClean, g_HistoryPrevious } )
			if ( var->IsTexture() && var->GetTextureValue() == target )
				var->SetTextureValue( nullptr );
	}
	// Transfer ownership to the retire list unless shutdown has already drained the frame queue.
	if ( g_ClientLevelShutdown )
		ReleaseShadowPage( target );
	else
		g_RetiredPages.AddToTail( target );
	target = nullptr;
}
// S3 static atlas: a quadtree of square slots. A level-L cell (cx,cy) covers
// size-L texels at (cx*size, cy*size); splitting marks the parent and frees three sisters; freeing coalesces the four
// free sisters back into their parent. Cells are dense per level, so the state and free lists are sized once.
struct ShadowAtlas_t
{
	ShadowAtlas_t() : texels(0), target(nullptr)
	{
		memset(cellsX,0,sizeof(cellsX)); memset(cellsY,0,sizeof(cellsY));
	}
	int cellsX[kStaticLevels], cellsY[kStaticLevels];
	CUtlVector<int> freeCells[kStaticLevels];
	CUtlVector<unsigned char> state[kStaticLevels];	// per cell: 0 free, 1 leaf, 2 split
	uint64 texels;									// allocated leaf area
	ShadowPage target;
};
ShadowAtlas_t g_StaticAtlas;

// A rigid prop can move every frame. Keep the world and immutable depth underneath the last budget's
// charts, not a second full atlas. Main view only; copies and rigid draws are ordered on the same queue.
struct StaticBase_t
{
	int owner, face;
	uint64 version;
};
StaticBase_t g_StaticBases[kStaticChartsPerFrame];
ShadowPage g_StaticBaseDepth = nullptr;
// Main-thread chart builder. The persistent history replaces the scalar atlas; all lights share one pair
// of single-chart scratch surfaces. Their draws and copies are ordered on the material queue.
ShadowPage g_StaticSample = nullptr, g_StaticResolve = nullptr;
bool g_TemporalCharts = true;
const int kChartSamples = 16;

int StaticSlotSize( int level ) { return g_ShadowRes.page / ( 4 << level ); }

void ResetStaticAtlas()
{
	g_StaticAtlas.texels=0;
	int cells[kStaticLevels];
	g_StaticAtlas.cellsX[0] = g_StaticAtlas.cellsY[0] = g_ShadowRes.page / StaticSlotSize( 0 );
	cells[0]=g_StaticAtlas.cellsX[0]*g_StaticAtlas.cellsY[0];
	for ( int l=1;l<kStaticLevels;++l )
	{
		g_StaticAtlas.cellsX[l]=g_StaticAtlas.cellsX[l-1]*2; g_StaticAtlas.cellsY[l]=g_StaticAtlas.cellsY[l-1]*2;
		cells[l]=cells[l-1]*4;
	}
	for ( int l=0;l<kStaticLevels;++l )
	{
		g_StaticAtlas.state[l].SetCount(cells[l]);
		if ( cells[l] ) memset(g_StaticAtlas.state[l].Base(),0,cells[l]);
		g_StaticAtlas.freeCells[l].RemoveAll(); g_StaticAtlas.freeCells[l].EnsureCapacity(cells[l]);
	}
	for ( int c=0;c<cells[0];++c ) g_StaticAtlas.freeCells[0].AddToTail(c);
}

int StaticTakeFree( int level )
{
	CUtlVector<int> &free=g_StaticAtlas.freeCells[level];
	if ( !free.Count() ) return -1;
	const int cell=free.Tail(); free.Remove(free.Count()-1); return cell;
}
int StaticFreeSlotsAt( int level )
{
	int slots = 0;
	for ( int l = 0; l <= level; ++l )
		slots += g_StaticAtlas.freeCells[l].Count() << ( 2 * ( level - l ) );
	return slots;
}

uint64 StaticSlotTexels( int level )
{
	const uint64 size = StaticSlotSize( level );
	return size * size;
}

bool AllocateStaticSlot( int level, int &cell )
{
	if ( level<0 || level>=kStaticLevels ) return false;
	cell=StaticTakeFree(level);
	if ( cell<0 )
	{
		int source=-1;
		for ( int l=level-1;l>=0 && cell<0;--l ) { cell=StaticTakeFree(l); if ( cell>=0 ) source=l; }
		if ( cell<0 ) return false;
		for ( int l=source;l<level;++l )
		{
			g_StaticAtlas.state[l][cell]=2;
			const int cx=cell%g_StaticAtlas.cellsX[l], cy=cell/g_StaticAtlas.cellsX[l];
			const int row=g_StaticAtlas.cellsX[l+1], first=cy*2*row+cx*2;
			g_StaticAtlas.freeCells[l+1].AddToTail(first+1);
			g_StaticAtlas.freeCells[l+1].AddToTail(first+row);
			g_StaticAtlas.freeCells[l+1].AddToTail(first+row+1);
			cell=first;
		}
	}
	g_StaticAtlas.state[level][cell]=1;
	g_StaticAtlas.texels += StaticSlotTexels( level );
	return true;
}

void FreeStaticCell( int level, int cell )
{
	if ( level<0 || level>=kStaticLevels || cell<0 || cell>=g_StaticAtlas.state[level].Count() ) return;
	if ( g_StaticAtlas.state[level][cell]==0 ) return;
	g_StaticAtlas.state[level][cell]=0;
	g_StaticAtlas.freeCells[level].AddToTail(cell);
	g_StaticAtlas.texels -= StaticSlotTexels( level );
	for ( int l=level;l>0;--l )
	{
		const int cx=cell%g_StaticAtlas.cellsX[l], cy=cell/g_StaticAtlas.cellsX[l];
		const int parent=(cy>>1)*g_StaticAtlas.cellsX[l-1]+(cx>>1);
		if ( g_StaticAtlas.state[l-1][parent]!=2 ) break;
		CUtlVector<int> &siblings=g_StaticAtlas.freeCells[l];
		const int row=g_StaticAtlas.cellsX[l], first=(cy&~1)*row+(cx&~1);
		const int children[4]={ first, first+1, first+row, first+row+1 };
		int found=0;
		for ( int k=0;k<4;++k )
			for ( int i=0;i<siblings.Count();++i ) if ( siblings[i]==children[k] ) { ++found; break; }
		if ( found!=4 ) break;
		for ( int k=0;k<4;++k )
			for ( int i=0;i<siblings.Count();++i ) if ( siblings[i]==children[k] ) { siblings.Remove(i); break; }
		g_StaticAtlas.state[l-1][parent]=0;
		g_StaticAtlas.freeCells[l-1].AddToTail(parent);
		cell=parent;
	}
}
void CopyMatrix( const VMatrix &matrix, float out[16] ) { memcpy( out, &matrix[0][0], 16*sizeof(float) ); }
inline void CopyVector3( const Vector &source, float *destination )
{
	destination[0]=source.x; destination[1]=source.y; destination[2]=source.z;
}
Vector BoxCorner( const Vector &mins, const Vector &maxs, int index )
{
	return Vector( index&1 ? maxs.x : mins.x, index&2 ? maxs.y : mins.y, index&4 ? maxs.z : mins.z );
}
void AddBounds( Vector &mins, Vector &maxs, const Vector &lo, const Vector &hi )
{
	VectorMin( mins,lo,mins ); VectorMax( maxs,hi,maxs );
}
Vector Unproject( const VMatrix &inverse, float x, float y, float z )
{
	float w = inverse[3][0]*x+inverse[3][1]*y+inverse[3][2]*z+inverse[3][3];
	return Vector( (inverse[0][0]*x+inverse[0][1]*y+inverse[0][2]*z+inverse[0][3])/w,
		(inverse[1][0]*x+inverse[1][1]*y+inverse[1][2]*z+inverse[1][3])/w,
		(inverse[2][0]*x+inverse[2][1]*y+inverse[2][2]*z+inverse[2][3])/w );
}
bool ExtractVolume( const VMatrix &clip, ShadowCasterVolume_t &volume, const VMatrix *clipToWorld = NULL, Vector *corners = NULL )
{
	volume.m_nPlaneCount = 6;
	for ( int p=0;p<6;++p )
	{
		int axis=p/2; float sign=(p&1)?-1.0f:1.0f;
		float row[4];
		for ( int j=0;j<4;++j )
		{
			row[j] = p==4 ? clip[2][j] : clip[3][j]+sign*clip[axis][j];
			if ( !ShadowMap_IsFiniteFloat(row[j]) ) return Fail(SHADOWMAP_ERR_INVALID_METADATA);
		}
		Vector n(row[0],row[1],row[2]); float length=VectorNormalize(n);
		if ( !(length>0) || !ShadowMap_IsFiniteFloat(length) ) return Fail(SHADOWMAP_ERR_INVALID_METADATA);
		volume.m_Planes[p].m_Normal=n; volume.m_Planes[p].m_Dist=-row[3]/length;
		if ( !volume.m_Planes[p].m_Normal.IsValid() || !ShadowMap_IsFiniteFloat(volume.m_Planes[p].m_Dist) ) return Fail(SHADOWMAP_ERR_INVALID_METADATA);
	}
	VMatrix inverse;
	if ( !clipToWorld )
	{
		if ( !MatrixInverseGeneral(clip,inverse) ) return Fail(SHADOWMAP_ERR_INVALID_METADATA);
		clipToWorld = &inverse;
	}
	volume.m_vecMins.Init(FLT_MAX,FLT_MAX,FLT_MAX); volume.m_vecMaxs.Init(-FLT_MAX,-FLT_MAX,-FLT_MAX);
	for ( int i=0;i<8;++i )
	{
		Vector v=Unproject(*clipToWorld,i&1?1:-1,i&2?1:-1,i&4?1:0);
		if ( !v.IsValid() ) return Fail(SHADOWMAP_ERR_INVALID_METADATA);
		if ( corners ) corners[i]=v;
		AddBounds(volume.m_vecMins,volume.m_vecMaxs,v,v);
	}
	return true;
}
ShadowCasterVolume_t CasterVolume( const ShadowMapInfluenceVolume_t &v )
{
	ShadowCasterVolume_t out;
	out.m_vecMins=v.mins; out.m_vecMaxs=v.maxs; out.m_nPlaneCount=v.planeCount;
	memcpy(out.m_Planes,v.planes,sizeof(out.m_Planes)); return out;
}
bool BoxInVolume( const ShadowCasterVolume_t &volume, const Vector &mins, const Vector &maxs )
{
	for ( int a=0;a<3;++a ) if ( mins[a]>volume.m_vecMaxs[a] || maxs[a]<volume.m_vecMins[a] ) return false;
	for ( int p=0;p<volume.m_nPlaneCount;++p )
	{
		const Vector &n=volume.m_Planes[p].m_Normal;
		Vector support(n.x>=0?maxs.x:mins.x,n.y>=0?maxs.y:mins.y,n.z>=0?maxs.z:mins.z);
		if ( DotProduct(n,support)<volume.m_Planes[p].m_Dist ) return false;
	}
	return true;
}
// Receivers that can show a dynamic caster's shadow in a frame: every point of the main view's frustum, and a sphere
// around the eye for the viewmodel, which is drawn with its own projection. The viewmodel view of the frame uses the
// same region, so both views draw the same casters and share each chart. Detail sprites and leaf vertices gather their
// light at points a little outside the frustum (ShadowMap_DetailDirect, ShadowMap_LeafLocals): kReceiverMargin.
const float kReceiverMargin=64.0f, kReceiverEyeRadius=96.0f;
struct ShadowReceiverRegion_t
{
	int frame = -1;
	ShadowCasterVolume_t frustum;
	Vector eye;
};
ShadowReceiverRegion_t g_ReceiverRegion;
// Culls the dynamic casters of one chart whose shadow volume misses the receiver region. A culled caster stays in the
// chart's key list (its flag is part of the reuse proof) and in the retained rigid layer; only the per-frame overlay
// leaves it out, so the sampled depth is the same wherever a receiver can read it.
struct ShadowCasterCull_t
{
	bool sun;
	float margin;
	// Sun: convex hull, in light-space XY, of the cascade's receiver slice; counter-clockwise.
	Vector basisX, basisY, travel;
	Vector2D hull[12], hullMins, hullMaxs;
	int hullCount;
	float maxDepth;	// farthest receiver along the sun's travel: a caster beyond it shadows none
	// Local light: the caster's shadow lies between the emitter's rays through its box, out to the light's far.
	Vector origin;
	float farDistance, tanMargin;
};
void BuildSunCasterCull( ShadowCasterCull_t &cull, const Vector *points, int count, const Vector &travel,
	const Vector &basisX, const Vector &basisY, float margin )
{
	cull.sun=true; cull.margin=margin; cull.travel=travel; cull.basisX=basisX; cull.basisY=basisY;
	Assert( count<=ARRAYSIZE(cull.hull) );
	Vector2D sorted[ARRAYSIZE(cull.hull)];
	cull.maxDepth=-FLT_MAX;
	for ( int i=0;i<count;++i )
	{
		sorted[i].Init(DotProduct(points[i],basisX),DotProduct(points[i],basisY));
		cull.maxDepth=MAX(cull.maxDepth,DotProduct(points[i],travel));
	}
	std::sort( sorted, sorted+count, []( const Vector2D &a, const Vector2D &b ) { return a.x<b.x || ( a.x==b.x && a.y<b.y ); } );
	// Andrew's monotone chain: lower then upper hull.
	auto cross=[]( const Vector2D &o, const Vector2D &a, const Vector2D &b ) { return (a.x-o.x)*(b.y-o.y)-(a.y-o.y)*(b.x-o.x); };
	Vector2D chain[2*ARRAYSIZE(cull.hull)];
	int n=0;
	for ( int i=0;i<count;++i )
	{
		while ( n>=2 && cross(chain[n-2],chain[n-1],sorted[i])<=0 ) --n;
		chain[n++]=sorted[i];
	}
	for ( int i=count-2,lower=n+1;i>=0;--i )
	{
		while ( n>=lower && cross(chain[n-2],chain[n-1],sorted[i])<=0 ) --n;
		chain[n++]=sorted[i];
	}
	cull.hullCount=MAX(n-1,0);
	cull.hullMins.Init(FLT_MAX,FLT_MAX); cull.hullMaxs.Init(-FLT_MAX,-FLT_MAX);
	for ( int i=0;i<cull.hullCount;++i )
	{
		cull.hull[i]=chain[i];
		Vector2DMin(cull.hullMins,chain[i],cull.hullMins); Vector2DMax(cull.hullMaxs,chain[i],cull.hullMaxs);
	}
}
bool CasterCulled( const ShadowCasterCull_t &cull, const ShadowMapSceneCaster_t &caster )
{
	const Vector center=(caster.mins+caster.maxs)*0.5f, extent=(caster.maxs-caster.mins)*0.5f;
	if ( !center.IsValid() || !extent.IsValid() ) return false;
	if ( cull.sun )
	{
		auto radius=[&]( const Vector &axis ) { return fabsf(axis.x)*extent.x+fabsf(axis.y)*extent.y+fabsf(axis.z)*extent.z; };
		if ( DotProduct(center,cull.travel)-radius(cull.travel)>cull.maxDepth+cull.margin ) return true;
		const float x=DotProduct(center,cull.basisX), y=DotProduct(center,cull.basisY);
		const float rx=radius(cull.basisX)+cull.margin, ry=radius(cull.basisY)+cull.margin;
		if ( x-rx>cull.hullMaxs.x || x+rx<cull.hullMins.x || y-ry>cull.hullMaxs.y || y+ry<cull.hullMins.y ) return true;
		for ( int i=0;i<cull.hullCount;++i )
		{
			const Vector2D &a=cull.hull[i], &b=cull.hull[(i+1)%cull.hullCount];
			// Outward normal of a counter-clockwise edge.
			Vector2D normal(b.y-a.y,a.x-b.x);
			const float length=normal.Length();
			if ( !(length>0) ) continue;
			normal*=1.0f/length;
			if ( normal.x*(x-a.x)+normal.y*(y-a.y)-fabsf(normal.x)*rx-fabsf(normal.y)*ry>0 ) return true;
		}
		return false;
	}
	// The shadow of a box is inside the hull of its corners and of the points where the emitter's rays through them
	// leave the light's range; the filter reach widens the box first.
	const Vector offset=center-cull.origin;
	const float radius=extent.Length(), distance=offset.Length();
	const float pad=cull.tanMargin*(distance+radius);
	const Vector mins=caster.mins-cull.origin-Vector(pad,pad,pad), maxs=caster.maxs-cull.origin+Vector(pad,pad,pad);
	const Vector nearest(clamp(0.0f,mins.x,maxs.x),clamp(0.0f,mins.y,maxs.y),clamp(0.0f,mins.z,maxs.z));
	const float nearestDistance=nearest.Length();
	// An emitter inside the caster is shadowed in every direction.
	if ( !(nearestDistance>0) ) return false;
	// A shadow point within the range is a blend of the corner rays at one common scale, at most this one.
	const float reach=MAX(cull.farDistance/nearestDistance,1.0f);
	Vector points[16];
	for ( int i=0;i<8;++i )
	{
		const Vector corner=BoxCorner(mins,maxs,i);
		points[i]=cull.origin+corner; points[8+i]=cull.origin+corner*reach;
	}
	const ShadowReceiverRegion_t &region=g_ReceiverRegion;
	bool outside=false;
	for ( int p=0;p<region.frustum.m_nPlaneCount && !outside;++p )
	{
		const Vector &n=region.frustum.m_Planes[p].m_Normal;
		float farthest=-FLT_MAX;
		for ( int i=0;i<16;++i ) farthest=MAX(farthest,DotProduct(n,points[i]));
		outside=farthest<region.frustum.m_Planes[p].m_Dist-cull.margin;
	}
	if ( !outside ) return false;
	// The viewmodel's sphere against the cone around the caster's bounding sphere.
	if ( !(distance>radius) ) return false;
	const Vector axis=offset/distance;
	const float sine=radius/distance, tangent=sine/sqrtf(1.0f-sine*sine)+cull.tanMargin;
	const float t=clamp(DotProduct(region.eye-cull.origin,axis),distance-radius,MAX(cull.farDistance,distance+radius));
	return (cull.origin+axis*t-region.eye).Length()>kReceiverEyeRadius+cull.margin+t*tangent;
}

struct ProjectedSkyMesh_t
{
	uint32 map = 0;
	int region = -1;
	Vector travel;
	float matrix[16];
	CUtlVector<float> positions;
};

// First-visit BSP order gives nearby registrations adjacent indices. Bound small contiguous spans rather than
// sorting the draw stream: a chart can skip whole rooms while retaining the exact order, including dirty tails.
class CShadowCasterBlocks
{
	static constexpr int kSpan = 12;
	struct Block
	{
		Vector mins, maxs;
	};
	CUtlVector<Block> m_Blocks;
	Block m_Total;

public:
	void Clear() { m_Blocks.RemoveAll(); }

	void Build( const CUtlVector<ShadowMapSceneCaster_t> &casters, const CUtlVector<int> *order = nullptr )
	{
		const int count = order ? order->Count() : casters.Count();
		m_Blocks.SetCount( ( count + kSpan - 1 ) / kSpan );
		m_Total.mins.Init( FLT_MAX, FLT_MAX, FLT_MAX );
		m_Total.maxs.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );
		for ( int i = 0; i < count; i += kSpan )
		{
			Block &block = m_Blocks[i / kSpan];
			block.mins.Init( FLT_MAX, FLT_MAX, FLT_MAX );
			block.maxs.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );
			for ( int j = i; j < MIN( i + kSpan, count ); ++j )
			{
				const auto &caster = casters[order ? ( *order )[j] : j];
				AddBounds( block.mins, block.maxs, caster.mins, caster.maxs );
			}
			AddBounds( m_Total.mins, m_Total.maxs, block.mins, block.maxs );
		}
	}

	void Expand( Vector &mins, Vector &maxs ) const
	{
		if ( m_Blocks.Count() ) AddBounds( mins, maxs, m_Total.mins, m_Total.maxs );
	}

	template <typename Visit>
	void Query( const ShadowCasterVolume_t &volume, int count, Visit visit ) const
	{
		for ( int b = 0; b < m_Blocks.Count(); ++b )
		{
			const Block &block = m_Blocks[b];
			if ( !BoxInVolume( volume, block.mins, block.maxs ) ) continue;
			const int end = MIN( ( b + 1 ) * kSpan, count );
			for ( int i = b * kSpan; i < end; ++i ) visit( i );
		}
	}
};

struct ImmutableShadowSet_t
{
	CUtlVector<ShadowMapSceneCaster_t> geometry;
	CShadowCasterBlocks blocks;
};

// Per-chart flags live in the view's caster array, never in this read-only frame proof.
struct ShadowCasterProofs_t
{
	CUtlVector<ShadowChartCaster_t> keys;
	CUtlVector<unsigned char> content;
};

// Backend calls copy arrays/acquire replay and GPU leases immediately. CPU pool
// entries remain immutable until GetStatus says their EndView replay completed.
// Poll only on the main thread: NEVER enqueue a client-DLL callback/functor.
class CShadowViewData : public CRefCounted<>
{
public:
	CShadowViewData() : active(false), lastUsedFrame(0xffffffffu), hasDetails(false), shadowsEnabled(true), receiverMaxDepth(FLT_MAX), drawCandidateFirst(-1), drawCandidateCount(0), sunSkyRegion(-1)
	{ memset(&packet,0,sizeof(packet)); }
	~CShadowViewData()
	{
		ReleaseLeases();
	}
	bool Idle() const { return !active && GetRefCount()==1; }
	void Lease( ShadowPage target )
	{
		VPROF_BUDGET( "ShadowMapsDX12::LeaseTarget", "Shadowmaps" );
		if ( !target || leasedTargets.HasElement( target ) ) return;
		target->AddRef();
		leasedTargets.AddToTail( target );
	}
	void ReleaseLeases()
	{
		VPROF_BUDGET( "ShadowMapsDX12::ReleaseTargetLeases", "Shadowmaps" );
		for ( ITexture *target : leasedTargets ) target->Release();
		leasedTargets.RemoveAll();
	}
	void Prepare()
	{
		active=true; ReleaseLeases();
		projectedCasterLight = nullptr;
		memset(&packet,0,sizeof(packet)); memset(&stats,0,sizeof(stats));
		// Freeze one finite setting for every local-light face in this receiver packet.
		proofs = &ownedProofs;
		ownedProofs.keys.RemoveAll(); ownedProofs.content.RemoveAll();
		immutable = &ownedImmutable;
		ownedImmutable.geometry.RemoveAll();
		ownedImmutable.blocks.Clear();
		localShadowNear=r_shadowmap_local_near.GetFloat();
		localShadowNear=ShadowMap_IsFiniteFloat(localShadowNear) ? clamp(localShadowNear,0.1f,64.0f) : 16.0f;
		leasedTargets.RemoveAll(); casters.RemoveAll(); volumes.RemoveAll(); relevant.RemoveAll();
		casterRanges.RemoveAll(); casterIndices.RemoveAll(); drawCandidateFirst=-1; drawCandidateCount=0;
		suppressedBeams.RemoveAll(); viewShadowSlots.RemoveAll(); viewLightSlots.RemoveAll();
	}
	bool active;
	ShadowMapReceiverViewKind_t kind;
	uint32 lastUsedFrame;
	CViewSetup receiver;
	ShadowMapDetailOrientation_t detail;
	bool hasDetails;
	bool shadowsEnabled;
	bool editorPreview;
	bool projectedShadows;
	bool staticSunOnly = false;	// Realtime shadows off: the sun samples only its static map (BuildSun).
	Vector detailMins,detailMaxs;
	float localShadowNear;
	float receiverMaxDepth; // Camera-forward distance bound of every receiver pixel (FLT_MAX: unbounded).
	DX12LightingViewPacketV2 packet;
	ShadowStats_t stats;
	CUtlVector<ShadowPage> leasedTargets;
	// Only the mutable stream needs per-chart keys, overlay selection and per-view body filtering.
	CUtlVector<ShadowMapSceneCaster_t> casters;
	CShadowCasterBlocks dynamicBlocks;
	// The producer consumes this before queueing the packet. Workers join before another view can replace it.
	ImmutableShadowSet_t ownedImmutable;
	const ImmutableShadowSet_t *immutable = &ownedImmutable;
	CUtlVector<ShadowMapSceneCaster_t> selfCasters; // Viewmodel renderables; drawn only into its private charts (DrawViewModelChart).
	bool excludeLocalBody;
	Vector selfReceiverMins, selfReceiverMaxs;		// World bounds of the viewmodel receivers (with selfCasters).
	CUtlVector<ShadowChartCaster_t> localFaceCasters;
	CUtlVector<int> dynamicFaceDrawOrder;
	ShadowFaceCandidates_t cubeFaces[6];
	ShadowCasterProofs_t ownedProofs;
	const ShadowCasterProofs_t *proofs = &ownedProofs;
	uint64 casterContentGeneration;
	CUtlVector<ShadowVolumeReport_t> volumes;
	CUtlVector<int> relevant;
	CUtlVector<unsigned char> realtimeLocals; // Indexed exactly like relevant/lights; frozen before depth work.
	CUtlVector<uint32> casterRanges;
	CUtlVector<int> casterIndices;
	CUtlVector<int> dynamicIndices, lightImmutableIndices;
	const ShadowMapInfluenceVolume_t *cleanLight = NULL;
	const LocalLight_t *projectedCasterLight = nullptr;
	Vector cleanLightOrigin;	// cleanLight's emitter: its housing fixture stays out of its clean depth (ShadowCasterHousesLight).
	ShadowCasterCull_t casterCull;	// The chart being collected (BuildLocal, BuildSun).
	bool cullCasters = false;
	int drawCandidateFirst, drawCandidateCount;
	CUtlVector<CHandle<C_Beam>> suppressedBeams; // §9 paired beams this main bracket replaces with the volume (empty for other kinds)
	uint32 volumeFirstWord, volumeWordCount; // Captured before another view can repack the light table.
	IDetailObjectSystem::ShadowReport_t detailReport;
	int sunSkyRegion;				// Receiver's sealed region for the sun sky clip (BuildSun).
	ProjectedSkyMesh_t skyMesh[5]; // Four cascades and the static sun.
	CUtlVector<int> viewModelCasters;	// Dynamic casters a viewmodel private chart redraws (DrawViewModelChart scratch).
	// S3 -> C4 handoff (DX12ViewShadowSlots): this view's chart slots, static region first then overlay, and one
	// DX12LightRecordV1::slots word per client light owner.
	CUtlVector<DX12ShadowSlotV1> viewShadowSlots;
	CUtlVector<uint32> viewLightSlots;
};
// S3 handoff source: the view whose chart placement is current (building or last published).
CShadowViewData *g_SlotView=NULL;
// S3: free every static chart slot and the atlas target. Chart caches live in the light records; the quadtree state is
// rebuilt empty, so the next wanted set re-places each chart at its level.
void ResetStaticCharts()
{
	DestroyTarget(g_StaticAtlas.target);
	DestroyTarget( g_StaticBaseDepth );
	DestroyTarget( g_StaticSample );
	DestroyTarget( g_StaticResolve );
	memset( g_StaticBases, 0, sizeof( g_StaticBases ) );
	ResetStaticAtlas();
	for ( int l=0;l<g_Locals.Count();++l ) for ( int f=0;f<6;++f ) g_Locals[l].staticChart[f]=StaticChart_t();
	for ( int l=0;l<g_Dynamic.Count();++l ) for ( int f=0;f<6;++f ) g_Dynamic[l].staticChart[f]=StaticChart_t();
	g_StaticJobs.RemoveAll();
	g_StaticVictims.RemoveAll();
	g_StaticMissingTexels = g_StaticEvictableTexels = 0;
	g_FrameStaticInvalidations=0; g_StaticRendersTotal=0; g_StaticInvalidationsTotal=0;
	g_StaticPrimed=false; g_SlotView=NULL;
}

float HybridNonnegativeSetting( const char *text, float fallback )
{
	char *end=NULL;
	const float value=(float)strtod(text,&end);
	return end!=text && end && !*end && ShadowMap_IsFiniteFloat(value) && value>=0 ? value : fallback;
}

int LightRankCompare( const ShadowLightRank_t *a, const ShadowLightRank_t *b )
{
	if ( a->score!=b->score ) return a->score>b->score ? -1 : 1;
	return a->lightId<b->lightId ? -1 : a->lightId>b->lightId ? 1 : 0;
}

void ReleaseBakedSlots();
void RetireDetachedPages();
bool LocalHasSlots( const LocalLight_t &local )
{
	for ( int f=0;f<local.faceCount;++f ) if ( local.page[f]>=0 ) return true;
	return false;
}

bool HybridCameraCut( const Vector &previous, const Vector &current )
{
	// Cuts are positional: rotation, FOV and projection mode must not clear hysteresis or restart an in-progress
	// handoff, even though a turn changes which lights the camera faces (those fade like any other exchange).
	return (current-previous).LengthSqr()>=256.0f*256.0f;
}

// Horizontal degrees added on each side of the main camera's FOV for residency: a light about to enter view is
// promoted (and its shadow faded in) before it reaches the screen edge during an ordinary turn.
static const float kSelectionFrustumPadDegrees=15.0f;
// A light whose influence reaches the padded view is faced when either its emitter or its one-time static spot
// aim point is inside that view. The aim point prevents a wall-mounted spotlight whose source is just outside the
// camera frustum from losing every chart slot to unrelated emitters that happen to be in front of the camera.
static const float kSelectionFacedPriority=1.0e6f;
// Above both tiers: lights whose shadow of a moving caster reaches the view. Only the overlay draws those casters
// (their static charts hold none), so the budget goes to the lights that actually ground characters.
static const float kSelectionMovingCasterPriority=1.0e12f;
bool LocalShadowsMovingCaster( const LocalLight_t &local );

bool SelectionFrustumVolume( const CViewSetup &setup, ShadowCasterVolume_t &volume )
{
	if ( setup.m_bOrtho || !(setup.fov>0) || setup.fov>=179.0f || !(setup.m_flAspectRatio>0) ) return false;
	CViewSetup padded=setup;
	padded.fov=MIN(setup.fov+2.0f*kSelectionFrustumPadDegrees,179.0f);
	VMatrix worldToView,projection,clip,worldToPixels;
	render->GetMatricesForView(padded,&worldToView,&projection,&clip,&worldToPixels);
	return ExtractVolume(clip,volume);
}
// A light whose finite influence never reaches the padded view frustum cannot shade a visible pixel: never resident.
bool LocalReachesView( const LocalLight_t &local, const ShadowCasterVolume_t *frustum )
{
	if ( !frustum || local.world.radius<=0 ) return true;
	return BoxInVolume(*frustum,local.influence.mins,local.influence.maxs) &&
		ShadowMapScene_VolumeIntersectsBox(local.influence,frustum->m_vecMins,frustum->m_vecMaxs);
}
// Static selected spotlights trace their axis once at map admission. A point spot can be outside the view while
// its first world blocker (the surface it actually illuminates) is inside it. Dynamic editor lights intentionally
// leave this invalid and retain emitter-only selection.
void BuildStaticSelectionAim( LocalLight_t &local )
{
	local.selectionAim=local.world.origin;
	local.selectionAimValid=false;
	if ( local.dynamic ) return;
	local.selectionAimValid=true;
	if ( local.world.type!=emit_spotlight ) return;
	Vector direction=local.world.normal;
	if ( !direction.IsValid() || VectorNormalize(direction)<=0 )
	{
		local.selectionAimValid=false;
		return;
	}
	float distance=local.world.radius;
	if ( !(distance>0) || !ShadowMap_IsFiniteFloat(distance) ) distance=4096.0f;
	Vector end=local.world.origin+direction*distance;
	trace_t trace;
	CTraceFilterWorldOnly filter;
	UTIL_TraceLine(local.world.origin,end,MASK_OPAQUE,&filter,&trace);
	local.selectionAim=trace.fraction<1.0f ? trace.endpos : end;
}
// The camera faces the emitter or the first static world surface on a spotlight's axis. This preserves the existing
// emitter tier for points and spots whose useful surface is not in the padded view.
bool LocalEmitterFaced( const LocalLight_t &local, const ShadowCasterVolume_t *frustum )
{
	return !frustum || BoxInVolume(*frustum,local.world.origin,local.world.origin) ||
		(local.selectionAimValid && BoxInVolume(*frustum,local.selectionAim,local.selectionAim));
}

// Select the smallest fitting cell up to the tier cap. Medium renders 768 inside a 1024 root.
int StaticLevelForPixels( float pixels )
{
	int level = 0;
	pixels = MIN( pixels, float( g_ShadowRes.local ) );
	while ( level + 1 < kStaticLevels && StaticSlotSize( level + 1 ) >= pixels ) ++level;
	return level;
}
float StaticProjectedDiameterPixels( const Vector &origin, float radius, const CViewSetup &setup )
{
	if ( setup.m_bOrtho || !(setup.fov>0) || setup.fov>=179.0f || !(setup.height>0) ) return 0;
	const float focal=setup.height/(2*tanf(DEG2RAD(0.5f*setup.fov)));
	const float distance=MAX((origin-setup.origin).Length()-radius,0.5f);
	return 2*radius*focal/distance;
}

void UpdateRealtimeSelection( const CViewSetup &setup )
{
	if ( g_SelectionFrame==(uint32)gpGlobals->framecount ) return;
	g_CameraPvs.UpdateCamera(setup.origin);
	g_SelectionFrame=(uint32)gpGlobals->framecount;
	g_FramePromotions=g_FrameDemotions=0;
	const bool preview=LightEditor::Active();
	if ( preview && !g_FrameEditorPreview )
	{
		// Preview has its own light set: don't spend its atlas budget on the map's previous charts.
		for ( LocalLight_t &light : g_Locals )
			light.resident=light.desired=light.shadowRelevant=light.staticWanted=false;
		ReleaseBakedSlots();
		if ( !g_Locals.IsEmpty() ) ResetStaticCharts();
		g_HaveSelectionView=false;
		g_FreeSlotSeconds.RemoveAll();
	}
	g_FrameEditorPreview=preview;
	// Ordinary maps don't transmit off-PVS casters; preview can still shadow the world and available entities.
	g_FrameShadowsEnabled=ShadowMapsDX12_ShadowsEnabled() && (g_TransmitReady || preview) && !g_ShadowsSuspended;
	ShadowCasterVolume_t frustumVolume;
	const ShadowCasterVolume_t *frustum=SelectionFrustumVolume(setup,frustumVolume) ? &frustumVolume : NULL;
	g_LightRanks.SetCount(preview ? 0 : g_Locals.Count());
	for ( int i=0;i<g_LightRanks.Count();++i )
	{
		LocalLight_t &local=g_Locals[i];
		// Lights whose influence misses the view are culled outright; of the rest, the ones behind the camera rank
		// below every faced light. PVS eligibility gates; the nearer of emitter and static aim orders each tier.
		const float styledRadiance=MAX(local.selected.radiance[0],MAX(local.selected.radiance[1],local.selected.radiance[2]))*
			engine->LightStyleValue(local.selected.style);
		const bool eligible=local.castShadow && LocalReachesView(local,frustum) && g_CameraPvs.Eligible(local.pvsClusters);
		local.score=local.selectionAimValid ?
			ShadowLocalProximityScore(setup.origin,local.world.origin,local.selectionAim,eligible,styledRadiance) :
			ShadowLocalProximityScore(setup.origin,local.world.origin,eligible,styledRadiance);
		if ( LocalEmitterFaced(local,frustum) ) local.score*=kSelectionFacedPriority;
		if ( local.score>0 && LocalShadowsMovingCaster(local) ) local.score*=kSelectionMovingCasterPriority;
		// S3: every PVS-eligible shadowed runtime light reaching the padded frustum wants a static chart, independent
		// of the top-N residency and of r_shadowmap_enable (4.3 keeps the static charts with shadows off).
		const float chartRadius=MAX(local.influence.zFar,1.0f);
		const float diameter=StaticProjectedDiameterPixels(local.world.origin,chartRadius,setup);
		local.staticWanted=eligible && diameter>=1.0f;
		local.staticWantedLevel=local.staticWanted ?
			StaticLevelForPixels( local.faceCount == 6 ? diameter * 0.5f : diameter ) : 0;
		local.staticImportance=styledRadiance*MAX(diameter,1.0f)*MAX(diameter,1.0f);
		local.staticDistanceSquared=( local.world.origin - setup.origin ).LengthSqr();
		ShadowLightRank_t &rank=g_LightRanks[i];
		rank.relevantIndex=i; rank.lightId=local.selected.lightId; rank.score=local.score;
	}
	g_LightRanks.Sort(LightRankCompare);
	// S3: editor lights are runtime lights too; their static charts are re-rendered when the light moves.
	for ( int i=0;i<g_Dynamic.Count();++i )
	{
		LocalLight_t &light=g_Dynamic[i];
		if ( light.projectedRow >= 0 || (preview && !g_FrameShadowsEnabled) )
		{
			light.staticWanted=false;
			continue;
		}
		const float styledRadiance=MAX(light.selected.radiance[0],MAX(light.selected.radiance[1],light.selected.radiance[2]))*
			(preview ? 1.0f : engine->LightStyleValue(light.selected.style));
		const bool eligible=light.castShadow && LocalReachesView(light,frustum);
		const float chartRadius=MAX(light.influence.zFar,1.0f);
		const float diameter=StaticProjectedDiameterPixels(light.world.origin,chartRadius,setup);
		light.staticWanted=eligible && diameter>=1.0f && (!preview || styledRadiance>0.0f);
		light.staticWantedLevel=light.staticWanted ?
			StaticLevelForPixels( light.faceCount == 6 ? diameter * 0.5f : diameter ) : 0;
		light.staticImportance=styledRadiance*MAX(diameter,1.0f)*MAX(diameter,1.0f);
		light.staticDistanceSquared=( light.world.origin - setup.origin ).LengthSqr();
	}
	if ( preview ) return;
	const float setting=HybridNonnegativeSetting(r_shadowmap_max_realtime_lights.GetString(),4.0f);
	const int cap=setting==0 ? 0 : setting>=INT_MAX ? INT_MAX : MAX((int)setting,1);
	const int limit=g_FrameShadowsEnabled ? (cap ? MIN(cap,g_Locals.Count()) : g_Locals.Count()) : 0;
	const float fadeSeconds=HybridNonnegativeSetting(r_shadowmap_realtime_fade_seconds.GetString(),0.5f);
	const float realDelta=gpGlobals->absoluteframetime;
	const float delta=ShadowMap_IsFiniteFloat(realDelta) ? MAX(realDelta,0.0f) : 0;
	const bool instantSelection=!g_HaveSelectionView || HybridCameraCut(g_LastSelectionOrigin,setup.origin);
	const int selected=ShadowHybridChoose(g_Locals,g_LightRanks,limit,instantSelection);
	ShadowHybridRetire(g_Locals,g_LightRanks,limit,instantSelection,fadeSeconds*0.5f,delta,g_FreeSlotSeconds,g_FrameDemotions);
	// Detach logical charts before replacement admission; old replay pixels
	// retain the existing lease/COW lifetime independent of the four-light cap.
	ReleaseBakedSlots();
	ShadowHybridPromote(g_Locals,g_LightRanks,instantSelection,fadeSeconds*0.5f,g_FreeSlotSeconds,g_FramePromotions);
	for ( int i=0;i<g_Locals.Count();++i ) g_Locals[i].shadowRelevant=g_Locals[i].resident;
	if ( g_HaveSelectionView || (g_FrameShadowsEnabled && selected>0) )
	{
		g_LastSelectionOrigin=setup.origin; g_HaveSelectionView=true;
	}
}

void SelectRealtimeLocals( CShadowViewData &data )
{
	data.realtimeLocals.SetCount(data.relevant.Count());
	data.stats.promotions=g_FramePromotions; data.stats.demotions=g_FrameDemotions;
	for ( int r=0;r<g_LightRanks.Count();++r )
	{
		const LocalLight_t &local=g_Locals[g_LightRanks[r].relevantIndex];
		if ( local.resident ) ++data.stats.overlayLights;
		if ( local.resident && (local.overlayWeight<1 || !local.desired) ) ++data.stats.transitioningOverlays;
	}
	for ( int i=0;i<data.relevant.Count();++i )
	{
		const LocalLight_t &local=g_Locals[data.relevant[i]];
		data.realtimeLocals[i] = data.shadowsEnabled && local.workSelected;
	}
}

bool SameReceiverGeometry( const CViewSetup &a, const CViewSetup &b )
{
	if ( a.origin!=b.origin || a.angles!=b.angles || a.fov!=b.fov || a.zNear!=b.zNear || a.zFar!=b.zFar ||
		a.width!=b.width || a.height!=b.height || a.m_flAspectRatio!=b.m_flAspectRatio ||
		a.m_bOrtho!=b.m_bOrtho || a.m_bOffCenter!=b.m_bOffCenter || a.m_bCustomProjMatrix!=b.m_bCustomProjMatrix ) return false;
	if ( a.m_bOrtho && (a.m_OrthoLeft!=b.m_OrthoLeft || a.m_OrthoRight!=b.m_OrthoRight || a.m_OrthoTop!=b.m_OrthoTop || a.m_OrthoBottom!=b.m_OrthoBottom) ) return false;
	if ( a.m_bOffCenter && (a.m_flOffCenterLeft!=b.m_flOffCenterLeft || a.m_flOffCenterRight!=b.m_flOffCenterRight || a.m_flOffCenterTop!=b.m_flOffCenterTop || a.m_flOffCenterBottom!=b.m_flOffCenterBottom) ) return false;
	return !a.m_bCustomProjMatrix || !memcmp(a.m_matCustomProjMatrix.Base(),b.m_matCustomProjMatrix.Base(),16*sizeof(float));
}

CShadowViewData *AcquireView( const CViewSetup &setup, ShadowMapReceiverViewKind_t kind )
{
	VPROF_BUDGET( "ShadowMapsDX12::AcquireView", "Shadowmaps" );
	CShadowViewData *candidate=NULL;
	uint32 frame=(uint32)gpGlobals->framecount;
	// Preserve per-camera caches even when several monitor/water views execute
	// sequentially. Moving cameras reuse a same-kind entry unused in this frame.
	// buildcubemaps renders every face of every sample inside one client frame and
	// reads each face back before the next; reuse completed CPU views while the
	// shared sun targets prevent physical resources growing per face.
	const bool capture=building_cubemaps.GetBool();
	for ( int i=0;i<g_ViewPool.Count();++i )
	{
		CShadowViewData *data=g_ViewPool[i];
		if ( !data->Idle() || data->kind!=kind ) continue;
		if ( SameReceiverGeometry(data->receiver,setup) ) { candidate=data; break; }
		if ( !candidate && (capture || data->lastUsedFrame!=frame) ) candidate=data;
	}
	if ( !candidate ) { candidate=new CShadowViewData; g_ViewPool.AddToTail(candidate); }
	candidate->lastUsedFrame=frame; candidate->Prepare(); return candidate;
}

bool PollCompletedViews()
{
	VPROF_BUDGET( "ShadowMapsDX12::PollCompletedViews", "Shadowmaps" );
	// Device recreation erased old lighting statuses. Do not interpret them as
	// failed views, release their CPU leases, or readmit before native restoration.
	if ( g_DeviceResetPending ) return !g_Error[0];
	if ( !g_Lighting ) return !g_Error[0];
	char error[256]={0};
	if ( g_State.nativeMapGeneration && g_Admitted && g_Highres && !g_ClientLevelShutdown && !g_Error[0] )
	{
		VPROF_BUDGET( "ShadowMapsDX12::PollCompletedViews.HighresStatus", "Shadowmaps" );
		DX12HighresMapStatus native={};
		g_Highres->GetStatus(native,error,sizeof(error));
		if ( native.state==DX12_HIGHRES_REJECTED || native.nativeMapGeneration!=g_State.nativeMapGeneration )
			Fail(error[0]?error:"Highres lightmaps: active native generation changed");
		else if ( native.state==DX12_HIGHRES_ORDINARY )
		{
			DropReceiverGeneration( false );
			g_State.runtimeActive=false;
			g_Admitted=false;
		}
	}
	{
		VPROF_BUDGET( "ShadowMapsDX12::PollCompletedViews.MapStatus", "Shadowmaps" );
		if ( g_MapGeneration && !g_Error[0] && g_Lighting->GetStatus(g_MapGeneration,0,error,sizeof(error))==DX12_LIGHTING_STATUS_FAILED ) Fail(error);
	}
	int pending=0;
	{
		VPROF_BUDGET( "ShadowMapsDX12::PollCompletedViews.PendingViews", "Shadowmaps" );
		for ( int i=0;i<g_PendingViews.Count();++i )
		{
			CShadowViewData *data=g_PendingViews[i];
			DX12LightingStatus status=g_Lighting->GetStatus(data->packet.mapGeneration,data->packet.viewGeneration,error,sizeof(error));
			if ( status==DX12_LIGHTING_STATUS_PENDING )
			{
				if ( pending!=i ) g_PendingViews[pending]=data;
				++pending; continue;
			}
			if ( data->packet.mapGeneration==g_MapGeneration )
			{
				if ( status==DX12_LIGHTING_STATUS_FAILED && !g_Error[0] ) NoteViewFailure(error,data->kind==SHADOWMAP_VIEW_MAIN);
				else if ( status==DX12_LIGHTING_STATUS_READY && data->kind==SHADOWMAP_VIEW_MAIN ) g_FailedMainViews=0;
				if ( status==DX12_LIGHTING_STATUS_READY )
				{
					g_LastStats=data->stats;
					if ( data->kind==SHADOWMAP_VIEW_MAIN )
					{
						data->AddRef();
						if ( g_LastMain ) g_LastMain->Release();
						g_LastMain=data;
					}
				}
			}
			data->ReleaseLeases(); data->Release();
		}
		g_PendingViews.SetCountNonDestructively(pending);
	}
	RetireDetachedPages();
	return !g_Error[0];
}

void CloseReceiverScopes()
{
	// Close in stack order before draining. Do not restore parent detail/leaf
	// orientation: no new receiver work may enter once teardown starts.
	while ( g_ViewStack.Count() )
	{
		CShadowViewData *data=g_ViewStack.Tail();
		g_ViewStack.Remove(g_ViewStack.Count()-1);
		g_Lighting->EndView(); data->active=false;
		data->AddRef(); g_PendingViews.AddToTail(data);
	}
}

bool AbortView( CShadowViewData &data )
{
	// Backend packets already own every target they recorded; no delayed client
	// callback is needed to unwind a failed CPU view.
	data.ReleaseLeases();
	data.active=false;
	if ( g_SlotView==&data ) g_SlotView=NULL;
	return false;
}
void DrawShadowTriangle( IMatRenderContext *context, IMaterial *material )
{
	IMesh *mesh = context->GetDynamicMesh( true, nullptr, nullptr, material );
	CMeshBuilder builder;
	builder.Begin( mesh, MATERIAL_TRIANGLES, 1 );
	builder.Position3f( -1.f, 1.f, 0.f );
	builder.AdvanceVertex();
	builder.Position3f( 3.f, 1.f, 0.f );
	builder.AdvanceVertex();
	builder.Position3f( -1.f, -3.f, 0.f );
	builder.AdvanceVertex();
	builder.End();
	mesh->Draw();
}
// One submission for a union of disjoint, pixel-aligned, chart-local rectangles.
struct ShadowRestoreBatch_t
{
	static constexpr int kGrid = ShadowMapDepthMask_t::kSide;
	ShadowTileRect_t rects[kGrid * ( kGrid / 2 )];
	int count = 0, pixels = 0;

	void Add( int x0, int y0, int x1, int y1 )
	{
		if ( x0 >= x1 || y0 >= y1 ) return;
		Assert( count < ARRAYSIZE( rects ) );
		rects[count++] = { x0, y0, x1, y1 };
		pixels += ( x1 - x0 ) * ( y1 - y0 );
	}

	void Dirty( const ShadowMapDepthMask_t &mask, int side, const ShadowTileRect_t &bounds )
	{
		const int cell = side / kGrid;
		for ( int row = 0; row < kGrid; )
		{
			const uint32 bits = mask.rows[row];
			int next = row + 1;
			while ( next < kGrid && mask.rows[next] == bits ) ++next;
			for ( int i = 0; ( bits >> i ) != 0; )
			{
				while ( !( bits & ( 1u << i ) ) ) ++i;
				const int first = i;
				while ( bits & ( 1u << i ) ) ++i;
				Add( MAX( first * cell, bounds.x0 ), MAX( row * cell, bounds.y0 ),
					MIN( i * cell, bounds.x1 ), MIN( next * cell, bounds.y1 ) );
			}
			row = next;
		}
	}

	void Wrapped( const ShadowTileRect_t &rect, int side, ShadowRing_t ring )
	{
		// A logical rectangle crosses each physical seam at most once.
		int y = ( rect.y0 + ring.y ) % side;
		for ( int h = rect.y1 - rect.y0; h > 0; y = 0 )
		{
			const int rows = MIN( h, side - y );
			int x = ( rect.x0 + ring.x ) % side;
			for ( int w = rect.x1 - rect.x0; w > 0; x = 0 )
			{
				const int columns = MIN( w, side - x );
				Add( x, y, x + columns, y + rows );
				w -= columns;
			}
			h -= rows;
		}
	}

	void Draw( IMatRenderContext *context, int side ) const
	{
		IMesh *mesh = context->GetDynamicMesh( true, nullptr, nullptr, g_DepthRestore );
		CMeshBuilder builder;
		builder.Begin( mesh, MATERIAL_QUADS, count );
		const float scale = 2.f / side;
		for ( int i = 0; i < count; ++i )
		{
			const ShadowTileRect_t &r = rects[i];
			const float l = r.x0 * scale - 1.f, t = 1.f - r.y0 * scale;
			const float right = r.x1 * scale - 1.f, b = 1.f - r.y1 * scale;
			builder.Position3f( l, t, 0.f ); builder.AdvanceVertex();
			builder.Position3f( right, t, 0.f ); builder.AdvanceVertex();
			builder.Position3f( right, b, 0.f ); builder.AdvanceVertex();
			builder.Position3f( l, b, 0.f ); builder.AdvanceVertex();
		}
		builder.End();
		mesh->Draw();
	}
};

void DrawDepthRestore( ITexture *dst, int dstX, int dstY, ITexture *src, int srcX, int srcY, int width, int height,
	const ShadowTileRect_t *chart = nullptr, const ShadowRestoreBatch_t *batch = nullptr )
{
	CMatRenderContextPtr context( materials );
	// Both pages come from CreateShadowDepthPage. Only a whole D32 subresource is a legal native copy.
	if ( !chart && !batch && !dstX && !dstY && !srcX && !srcY &&
		width == dst->GetActualWidth() && width == src->GetActualWidth() &&
		height == dst->GetActualHeight() && height == src->GetActualHeight() )
	{
		PIXEVENT( context, "Shadow native depth copy" );
		context->PushRenderTargetAndViewport( dst, dst, 0, 0, width, height );
		context->CopyTextureToRenderTargetEx( 0, src, nullptr, nullptr );
		context->PopRenderTargetAndViewport();
		return;
	}
	PIXEVENT( context, "Shadow depth rect copy" );
	context->PushRenderTargetAndViewport( dst, dst, dstX, dstY, width, height );
	g_RestoreSource->SetTextureValue( src );
	g_RestoreOffset->SetVecValue( float( srcX - dstX ), float( srcY - dstY ), 0.f, 0.f );
	if ( chart )
		g_RestoreWrap->SetVecValue( float( chart->x1 ), float( chart->y1 ), float( chart->x1 - chart->x0 ), 0.f );
	else
		g_RestoreWrap->SetVecValue( 0.f, 0.f, 0.f, 0.f );
	if ( batch ) batch->Draw( context, width );
	else DrawShadowTriangle( context, g_DepthRestore );
	context->PopRenderTargetAndViewport();
}
// Fills the `size`-square destination rect at (dstX,dstY) from a source chart of texels whose first texel is
// (originX,originY), `texel` source texels per destination texel: the static atlas chart into a work slot, scaled to
// the work resolution. The shader clamps outside sourceRect, so a chart that does not span the work rect stays valid.
void DrawDepthResampleTo( ITexture *dst, int dstX, int dstY, int size, ITexture *src,
	const Vector2D &texel, const Vector2D &origin, const uint32 rect[4], float bias = 0, float slope = 0,
	ShadowRing_t ring = {} )
{
	CMatRenderContextPtr context( materials );
	PIXEVENT( context, "Shadow depth chart resample" );
	context->PushRenderTargetAndViewport( dst, dst, dstX, dstY, size, size );
	g_ResampleSource->SetTextureValue( src );
	// SV_Position is absolute in the destination target: the destination's corner in source texels is origin.
	g_ResampleTexel->SetVecValue( texel.x, texel.y, origin.x-texel.x*dstX, origin.y-texel.y*dstY );
	g_ResampleRect->SetVecValue( float( rect[0] ), float( rect[1] ), float( rect[0] + rect[2] - 1 ), float( rect[1] + rect[2] - 1 ) );
	g_ResampleBias->SetVecValue( bias, slope, float( ring.x ), float( ring.y ) );
	DrawShadowTriangle( context, g_DepthResample );
	context->PopRenderTargetAndViewport();
}

void CopyDepthRectTo( CShadowViewData &data, ShadowPage dst, int dstX, int dstY, ShadowPage src, int srcX,
	int srcY, int width, int height, const ShadowTileRect_t *chart = nullptr, const ShadowRestoreBatch_t *batch = nullptr )
{
	VPROF_BUDGET( "ShadowMapsDX12::CopyDepthRect", "Shadowmaps" );
	data.Lease( dst );
	data.Lease( src );
	DrawDepthRestore( dst, dstX, dstY, src, srcX, srcY, width, height, chart, batch );
	const uint64 pixels = batch ? batch->pixels : width * height;
	++data.stats.depthCopies;
	data.stats.depthCopyPixels += pixels;
	g_FrameDepthCopyPixels += pixels;
}
void CopyDepthRect( CShadowViewData &data, ShadowPage dst, ShadowPage src, int x, int y, int width, int height = 0 )
{
	CopyDepthRectTo(data,dst,x,y,src,x,y,width,height ? height : width);
}

// Exact bytes, not a hash: no collision can retain an obsolete silhouette.
// Scratch and committed byte arrays retain capacity; collection is the only
// model/material visit, irrespective of the number of intersecting charts.
struct ShadowRigidEntityKey_t
{
	const model_t *model;
	matrix3x4_t renderToWorld;
	Vector renderOrigin, absOrigin;
	QAngle renderAngles, absAngles;
	float modulation[3];
	int entitySerial, renderHandle, skin, body, mode, fx, blend, effects, ready;
	int drawEntities, drawOtherModels, drawBrushModels, lod, rootLod, physicsLighting;
	color32 color;
};
struct ShadowRigidMaterialKey_t
{
	IMaterial *material;
	int noCull, noDraw, shader;
};
// Model-level half of clean-depth admission: rigid static-prop studio geometry with no flex, material proxy or
// $treesway. Rereading every material each frame cost ~20 ms on c1m1, so it is cached per model across frames.
// ShadowMapsDX12_InvalidateStatic advances g_StaticGeneration (revalidating every entry); level shutdown, which a
// device restore also runs, purges the map.
struct ShadowModelImmutability_t
{
	uint32 staticGeneration;
	bool immutable;
};
CUtlHashtable<const model_t *, ShadowModelImmutability_t, PointerHashFunctor> g_ShadowModelImmutability;
bool ShadowModelImmutable( const model_t *model )
{
	if ( !model ) return false;
	auto index=g_ShadowModelImmutability.Find(model);
	if ( index!=g_ShadowModelImmutability.InvalidHandle() && g_ShadowModelImmutability[index].staticGeneration==g_StaticGeneration )
		return g_ShadowModelImmutability[index].immutable;
	studiohdr_t *studio=modelinfo->GetModelType(model)==mod_studio ? modelinfo->GetStudiomodel(model) : NULL;
	bool immutable=studio && (studio->flags&STUDIOHDR_FLAGS_STATIC_PROP) && studio->numflexdesc==0 && !modelinfo->ModelHasMaterialProxy(model);
	if ( immutable )
	{
		static CUtlVector<IMaterial *> casterMaterials;
		int count=modelinfo->GetModelMaterialCount(model);
		casterMaterials.SetCount(count); modelinfo->GetModelMaterials(model,count,casterMaterials.Base());
		for ( int i=0;i<count;++i )
		{
			IMaterial *material=casterMaterials[i];
			bool found=false;
			IMaterialVar *sway=material->FindVar("$treesway",&found,false);
			if ( material->HasProxy() || (found && sway->GetIntValue()!=0) ) { immutable=false; break; }
		}
	}
	if ( index==g_ShadowModelImmutability.InvalidHandle() ) index=g_ShadowModelImmutability.Insert(model);
	g_ShadowModelImmutability[index].staticGeneration=g_StaticGeneration; g_ShadowModelImmutability[index].immutable=immutable;
	return immutable;
}
template<class T> void AppendRigidKey( CUtlVector<unsigned char> &bytes, const T &key )
{
	int first=bytes.AddMultipleToTail(sizeof(key));
	memcpy(bytes.Base()+first,&key,sizeof(key));
}
enum RigidDrawClass_t { RIGID_OTHER, RIGID_STUDIO, RIGID_PHYSICS, RIGID_BRUSH };

RigidDrawClass_t RigidDrawClass( const std::type_info &type )
{
	// MSVC compares RTTI names for equality. Class identity, unlike draw
	// state, is constant for the lifetime of a type descriptor in client.dll.
	struct Entry { const std::type_info *type; RigidDrawClass_t result; };
	static Entry entries[128];
	Entry &entry=entries[(reinterpret_cast<uintp>(&type)>>4)%ARRAYSIZE(entries)];
	if ( entry.type!=&type )
	{
		entry.type=&type;
		if ( type==typeid(C_BaseAnimating) || type==typeid(C_BreakableProp) ||
			type==typeid(C_DynamicProp) || type==typeid(CShadowMapFixtureRenderable) ) entry.result=RIGID_STUDIO;
		else if ( type==typeid(C_PhysicsProp) ) entry.result=RIGID_PHYSICS;
		else if ( type==typeid(C_BaseEntity) || type==typeid(C_BaseDoor)
#if defined( L4D2 )
			|| type==typeid(C_FuncBrush)
#endif
			) entry.result=RIGID_BRUSH;
		else entry.result=RIGID_OTHER;
	}
	return entry.result;
}

// Model material lists are shared by instances. Sample once per collection, not across frames or redraws.
// Offsets address already certified bytes in the same collection, even if its vector subsequently grows.
struct RigidMaterialSample_t
{
	const model_t *model;
	int first, bytes;
};

bool BuildRigidCasterContent( CUtlVector<unsigned char> &content, ShadowMapSceneCaster_t &caster,
	RigidMaterialSample_t ( &samples )[256] )
{
	IClientRenderable *renderable=caster.renderable;
	IClientUnknown *unknown=renderable->GetIClientUnknown();
	C_BaseEntity *entity=unknown ? unknown->GetBaseEntity() : NULL;
	if ( !entity ) return false;
	const RigidDrawClass_t drawClass=RigidDrawClass(typeid(*entity));
	if ( drawClass==RIGID_OTHER ) return false;
	const model_t *model=renderable->GetModel();
	// Engine static props not admitted to clean depth, custom renderables,
	// ropes, particles and details have no certified standard entity draw.
	// A plain move parent only composes the entity's own transform, which the key records (and whose change
	// reaches this entity through the hierarchy's invalidation like its own movement). An attachment parent or a
	// bone merge takes the pose from the parent's bones, which no key field covers.
	if ( !model || renderable!=entity->GetClientRenderable() ||
		renderable->GetRenderClipPlane() || entity->IsFollowingEntity() ||
		( entity->GetMoveParent() && ( entity->GetParentAttachment() || entity->IsEffectActive(EF_BONEMERGE) ) ) ||
		entity->GetRenderFX()!=kRenderFxNone || entity->GetRenderMode()!=kRenderNormal ) return false;
	// Handle resolution makes post-draw proof safe across arbitrary removal.
	EHANDLE entityHandle(entity);
	if ( entityHandle.Get()!=entity ) return false;
	static ConVarRef collisionWireframe("vcollide_wireframe"), materialWireframe("mat_wireframe"), renderBoxes("r_drawrenderboxes");
	if ( collisionWireframe.GetBool() || materialWireframe.GetInt() || renderBoxes.GetInt() ) return false;
	int modelType=modelinfo->GetModelType(model);
	C_BaseAnimating *animating=NULL;
	if ( modelType==mod_studio )
	{
		// Exact runtime types, never an inherited opt-in: derived flex/ragdoll,
		// custom DrawModel/SetupBones/OnInternalDrawModel implementations fail.
		if ( drawClass!=RIGID_STUDIO && drawClass!=RIGID_PHYSICS ) return false;
		animating=static_cast<C_BaseAnimating *>(entity);
		CStudioHdr *drawStudio=animating->GetModelPtr();
		if ( !drawStudio || !drawStudio->SequencesAvailable() ) return false;
		studiohdr_t *studio=modelinfo->GetStudiomodel(model);
		// The static-prop SetupBones branch writes only the rigid root transform;
		// frozen cycles alone do NOT prove IK/transitions/layers/jiggle immutable.
		if ( !studio || !(studio->flags&STUDIOHDR_FLAGS_STATIC_PROP) || studio->numbones!=1 ||
			studio->numflexdesc || studio->numflexcontrollers || studio->numflexrules ||
			animating->IsRagdoll() || animating->GetModelScale()!=1.0f ) return false;
		// This one audited OnInternalDrawModel override changes lighting only,
		// except its sleep transition can reject the draw; never certify it then.
		if ( drawClass==RIGID_PHYSICS && !static_cast<C_PhysicsProp *>(entity)->CanReuseRigidShadowDepth() ) return false;
	}
	// C_FuncBrush (L4D2) adds only physics-shadow updates to C_BaseEntity; its brush draw is the base draw.
	else if ( modelType!=mod_brush || drawClass!=RIGID_BRUSH )
		return false;

	RigidMaterialSample_t &sample = samples[( reinterpret_cast<uintp>( model ) >> 5 ) % ARRAYSIZE( samples )];
	if ( sample.model == model && sample.bytes < 0 ) return false;
	ShadowRigidEntityKey_t key;
	memset(&key,0,sizeof(key));
	key.model=model; memcpy(&key.renderToWorld,&renderable->RenderableToWorldTransform(),sizeof(key.renderToWorld));
	key.renderOrigin=renderable->GetRenderOrigin(); key.renderAngles=renderable->GetRenderAngles();
	key.absOrigin=entity->GetAbsOrigin(); key.absAngles=entity->GetAbsAngles();
	renderable->GetColorModulation(key.modulation);
	key.entitySerial=entity->GetRefEHandle().ToInt(); key.renderHandle=renderable->RenderHandle();
	key.skin=renderable->GetSkin(); key.body=renderable->GetBody();
	key.mode=entity->GetRenderMode(); key.fx=entity->GetRenderFX(); key.blend=entity->GetRenderAlpha();
	const color24 renderColor=entity->GetRenderColor(); key.color.r=renderColor.r; key.color.g=renderColor.g; key.color.b=renderColor.b; key.effects=entity->GetEffects(); key.ready=entity->m_bReadyToDraw;
	static ConVarRef drawEntities("r_drawentities"), drawOtherModels("r_drawothermodels"), drawBrushModels("r_drawbrushmodels");
	static ConVarRef lod("r_lod"), rootLod("r_rootlod"), physicsLighting("r_PhysPropStaticLighting");
	key.drawEntities=drawEntities.GetInt(); key.drawOtherModels=drawOtherModels.GetInt(); key.drawBrushModels=drawBrushModels.GetInt();
	key.lod=lod.GetInt(); key.rootLod=rootLod.GetInt(); key.physicsLighting=physicsLighting.GetInt();
	// STATIC_PROP SetupBones copies only the render root (c_baseanimating.cpp).
	// Sequence/cycle/pose/controllers/hitbox state cannot deform this geometry.
	// Including those unrelated clocks would spuriously invalidate rigid depth.
	AppendRigidKey(content,key);
	// The draw path must check the live model against the one whose geometry we inspected.
	caster.standardRigidStudio = animating ? model : nullptr;
	if ( sample.model == model )
	{
		if ( sample.bytes )
		{
			const int dest = content.AddMultipleToTail( sample.bytes );
			memcpy( content.Base() + dest, content.Base() + sample.first, sample.bytes );
		}
		return true;
	}
	sample = { model, content.Count(), -1 };
	static CUtlVector<IMaterial *> modelMaterials;
	int count=modelinfo->GetModelMaterialCount(model);
	modelMaterials.SetCount(count);
	if ( count ) modelinfo->GetModelMaterials(model,count,modelMaterials.Base());
	for ( int i=0;i<count;++i )
	{
		IMaterial *material=modelMaterials[i];
		// Texture pixels have no mutation revision; even equal frame/reference can't certify a cutout.
		if ( !material || material->HasProxy() || material->IsAlphaTested() || material->IsTranslucent() )
			return false;
		bool found=false;
		IMaterialVar *sway=material->FindVar("$treesway",&found,false);
		if ( found && sway->GetIntValue()!=0 ) return false;
		ShadowRigidMaterialKey_t m;
		memset(&m,0,sizeof(m)); m.material=material;
		const char *shader=material->GetShaderName();
		if ( !V_stricmp(shader,"VertexLitGeneric") ) m.shader=1;
		else if ( !V_stricmp(shader,"LightmappedGeneric") ) m.shader=2;
		else if ( !V_stricmp(shader,"UnlitGeneric") ) m.shader=3;
		// DX12 routes these through the PBR shaders with the original parameters and geometry (l4d2_pbr_route.h).
		// A distinct id keeps a route change from reusing depth certified under the other shader.
		else if ( !V_stricmp(shader,"PBR_VertexLitGeneric") ) m.shader=4;
		else if ( !V_stricmp(shader,"PBR_LightmappedGeneric") ) m.shader=5;
		else if ( !V_stricmp(shader,"Black") ) m.shader=6; // Opaque flat black (tools/toolsblack); no deformation.
		else return false; // Unversioned custom/deforming shader geometry.
		m.noCull=material->IsTwoSided(); m.noDraw=material->GetMaterialVarFlag(MATERIAL_VAR_NO_DRAW);
		AppendRigidKey(content,m);
	}
	sample.bytes = content.Count() - sample.first;
	return true;
}
void CollectRigidCasterContent( CShadowViewData &data, ShadowMapSceneCaster_t &caster,
	RigidMaterialSample_t ( &samples )[256] )
{
	ShadowCasterProofs_t &proofs = data.ownedProofs;
	ShadowChartCaster_t &key = proofs.keys[proofs.keys.AddToTail()];
	key.renderable=caster.renderable; key.staticProp=caster.staticProp;
	key.casterIndex=data.casters.Count();
	key.contentFirst=proofs.content.Count(); key.contentBytes=0;
	key.certified = !caster.staticProp && BuildRigidCasterContent( proofs.content, caster, samples );
	key.stableAtCommit=false; key.layerRigid=false; key.culled=false; caster.rigid=false; caster.culled=false;
	C_BaseEntity *entity=key.certified ? caster.renderable->GetIClientUnknown()->GetBaseEntity() : NULL;
	key.entity=entity;
	key.notificationRevision=entity ? entity->GetShadowDepthRevision() : 0;
	key.registrationRevision=entity ? entity->GetShadowDepthRegistrationRevision() : 0;
	if ( key.certified ) key.contentBytes=proofs.content.Count()-key.contentFirst;
	else
	{
		caster.standardRigidStudio = nullptr;
		if ( proofs.content.Count() != key.contentFirst )
			proofs.content.SetCountNonDestructively(key.contentFirst);
		++data.stats.uncertifiedCasters;
	}
}

class CCollectCasters : public IShadowCasterSink
{
public:
	CCollectCasters( CShadowViewData &data ) : m_Data(data)
	{ m_Data.casterContentGeneration=g_CasterContentGeneration; }
	void ResetMaterials() { memset( m_Samples, 0, sizeof( m_Samples ) ); }
	void Add( IClientRenderable *renderable, bool isStaticProp, const Vector &mins, const Vector &maxs ) override
	{
		ShadowMapSceneCaster_t caster;
		caster.renderable=renderable; caster.staticProp=isStaticProp;
		caster.skyRegion=ShadowMapsDX12_CasterSkyRegion(renderable);
		caster.mins = mins;
		caster.maxs = maxs;
		// Only engine static props with immutable geometry AND opacity can enter
		// clean depth. Brush entities, skinned/morphed models and proxies always move.
		caster.immutable=isStaticProp && ShadowModelImmutable(renderable->GetModel());
		if ( caster.immutable )
		{
			caster.rigid = caster.culled = false;
			m_Data.ownedImmutable.geometry.AddToTail( caster );
			return;
		}
		CollectRigidCasterContent( m_Data, caster, m_Samples );
		m_Data.casters.AddToTail(caster);
	}
private:
	CShadowViewData &m_Data;
	RigidMaterialSample_t m_Samples[256] = {};
};

struct ShadowCasterSnapshot_t
{
	ShadowCasterSnapshot_t() : frame(-1), mapGeneration(0), staticGeneration(0), uncertifiedCasters(0), registrationGeneration(0), contentGeneration(0) {}
	int frame;
	uint32 mapGeneration, staticGeneration, uncertifiedCasters;
	uint64 registrationGeneration, contentGeneration;
	ShadowCasterVolume_t query;
	CUtlVector<ShadowMapSceneCaster_t> casters, partialGeometry;
	bool sharedGeometry = false;
	uint64 staticRevision = 0;
	ShadowCasterProofs_t proofs;
};
ShadowCasterSnapshot_t g_CasterSnapshot;
// Certified rigid casters of the last main-view query, i.e. the casters a static chart can draw. A move only dirties
// static charts for one of these: bounds callbacks fire for every renderable each frame, identical bounds included.
CUtlHashtable<IClientRenderable *, uint8> g_StaticLayerCasters;
// Bumped only by a registration change of one of those casters, so animated casters that relink their leaves every
// frame do not dirty every static chart.
uint32 g_StaticLayerGeneration=1;

// World-volume sun queries all share one static input stream. Keep engine
// props with mutable geometry, and initially rejected registrations, live.
// Their handles retain the cold walk's order independently of moving actors.
struct StaticCasterStream_t
{
	uint32 map=0, generation=0;
	uint64 revision=0;
	ImmutableShadowSet_t props;
	CUtlVector<ClientRenderHandle_t> exceptions;
};
StaticCasterStream_t g_StaticCasterStream;

void CollectSpatialCasters( CShadowViewData &data, const ShadowCasterVolume_t &query, bool validate )
{
	IClientLeafSystem *leaf=ClientLeafSystem();
	Vector worldMin( MIN_COORD_FLOAT, MIN_COORD_FLOAT, MIN_COORD_FLOAT );
	Vector worldMax( MAX_COORD_FLOAT, MAX_COORD_FLOAT, MAX_COORD_FLOAT );
	// Refining static charts can expand the query beyond the world without changing the BSP walk.
	const bool whole = !validate && !query.m_nPlaneCount && worldMin.WithinAABox( query.m_vecMins, query.m_vecMaxs ) &&
		worldMax.WithinAABox( query.m_vecMins, query.m_vecMaxs );
	const uint64 revision=leaf->StaticCasterRevision();
	const uint32 generation=g_StaticGeneration;
	StaticCasterStream_t &stream=g_StaticCasterStream;
	CCollectCasters sink(data);
	if ( whole && stream.map==g_MapGeneration && stream.generation==generation && stream.revision==revision )
	{
		leaf->EnumerateDynamicShadowCasters(query,sink,stream.exceptions);
		// A callback can remove or reclassify a prop. Don't consume even a
		// single retained pointer if the generation moved during collection.
		if ( revision == leaf->StaticCasterRevision() && generation == g_StaticGeneration &&
			data.ownedImmutable.geometry.IsEmpty() )
		{
			data.immutable = &stream.props;
			return;
		}
		data.ownedImmutable.geometry.RemoveAll();
		data.casters.RemoveAll(); data.ownedProofs.keys.RemoveAll(); data.ownedProofs.content.RemoveAll();
		data.stats.uncertifiedCasters=0; data.casterContentGeneration=g_CasterContentGeneration;
		sink.ResetMaterials();
	}
	leaf->EnumerateShadowCasters(query,sink);
	if ( !whole || generation!=g_StaticGeneration || revision!=leaf->StaticCasterRevision() ) return;
	stream.map = 0;
	CLargeVarBitVec retained;
	retained.Resize(INVALID_CLIENT_RENDER_HANDLE+1,true);
	for ( const auto &caster : data.ownedImmutable.geometry )
	{
		// Only retain geometry common to every world-covering query. Out-of-world registrations
		// must still pass the exact volume test, even when a later query shrinks back to the world.
		for ( int axis = 0; axis < 3; ++axis )
			if ( caster.maxs[axis] < worldMin[axis] || caster.mins[axis] > worldMax[axis] )
				return;
		retained.Set( caster.renderable->RenderHandle() );
	}
	stream.props.geometry.Swap( data.ownedImmutable.geometry );
	stream.props.blocks.Build( stream.props.geometry );
	data.immutable = &stream.props;
	leaf->GetShadowPropCandidates(stream.exceptions);
	int n=0;
	for ( int i=0;i<stream.exceptions.Count();++i )
		if ( !retained.Get(stream.exceptions[i]) ) stream.exceptions[n++]=stream.exceptions[i];
	stream.exceptions.SetCountNonDestructively(n);
	stream.map=g_MapGeneration; stream.generation=generation; stream.revision=revision;
}

void CollectReceiverCasters( CShadowViewData &data, const ShadowCasterVolume_t &query )
{
	ShadowCasterSnapshot_t &snapshot=g_CasterSnapshot;
	static ConVarRef validateCasters("r_shadowmap_validate_casters");
	bool reuse=snapshot.frame==gpGlobals->framecount && snapshot.mapGeneration==g_MapGeneration &&
		snapshot.staticGeneration==g_StaticGeneration && snapshot.registrationGeneration==g_CasterRegistrationGeneration &&
		snapshot.staticRevision == ClientLeafSystem()->StaticCasterRevision() &&
		snapshot.contentGeneration==g_CasterContentGeneration &&
		snapshot.query.m_vecMins==query.m_vecMins && snapshot.query.m_vecMaxs==query.m_vecMaxs &&
		snapshot.query.m_nPlaneCount==query.m_nPlaneCount && !validateCasters.GetBool();
	for ( int p=0;reuse && p<query.m_nPlaneCount;++p )
		reuse=snapshot.query.m_Planes[p].m_Normal==query.m_Planes[p].m_Normal &&
			snapshot.query.m_Planes[p].m_Dist==query.m_Planes[p].m_Dist;
	if ( reuse )
	{
		VPROF_BUDGET( "ShadowMapsDX12::ReuseFrameCasters", "Shadowmaps" );
		data.casters.CopyArray(snapshot.casters.Base(),snapshot.casters.Count());
		if ( snapshot.sharedGeometry )
			data.immutable = &g_StaticCasterStream.props;
		else
		{
			data.ownedImmutable.geometry.CopyArray( snapshot.partialGeometry.Base(), snapshot.partialGeometry.Count() );
			data.ownedImmutable.blocks.Build( data.ownedImmutable.geometry );
		}
		data.proofs = &snapshot.proofs;
		data.casterContentGeneration=snapshot.contentGeneration;
		data.stats.uncertifiedCasters=snapshot.uncertifiedCasters;
		return;
	}
	snapshot.frame=-1;
	const uint64 registrationGeneration=g_CasterRegistrationGeneration;
	const uint32 staticGeneration=g_StaticGeneration;
	CollectSpatialCasters(data,query,validateCasters.GetBool());
	if ( data.immutable == &data.ownedImmutable )
		data.ownedImmutable.blocks.Build( data.ownedImmutable.geometry );
	// Bounds callbacks can invalidate the proof during enumeration. Never
	// publish a partial snapshot under the newer generation.
	if ( data.casterContentGeneration!=g_CasterContentGeneration ||
		registrationGeneration!=g_CasterRegistrationGeneration || staticGeneration!=g_StaticGeneration ) return;
	// Source's chart state is already shared within one frame. Freeze this
	// same-frame input tuple too, but always reread eligibility/materials on
	// the next frame. Copy before any chart assigns receiver-specific rigid flags.
	snapshot.query=query; snapshot.mapGeneration=g_MapGeneration; snapshot.staticGeneration=staticGeneration;
	snapshot.registrationGeneration=registrationGeneration; snapshot.contentGeneration=g_CasterContentGeneration;
	snapshot.uncertifiedCasters=data.stats.uncertifiedCasters;
	snapshot.casters.CopyArray(data.casters.Base(),data.casters.Count());
	snapshot.staticRevision = ClientLeafSystem()->StaticCasterRevision();
	snapshot.sharedGeometry = data.immutable == &g_StaticCasterStream.props;
	if ( !snapshot.sharedGeometry )
		snapshot.partialGeometry.CopyArray( data.immutable->geometry.Base(), data.immutable->geometry.Count() );
	// All face consumers finish on the producer before the next view replaces the snapshot.
	// Publish by swapping buffers, so neither main nor viewmodel copies the map's rigid keys.
	snapshot.proofs.keys.Swap( data.ownedProofs.keys );
	snapshot.proofs.content.Swap( data.ownedProofs.content );
	data.proofs = &snapshot.proofs;
	snapshot.frame=gpGlobals->framecount;
	g_StaticLayerCasters.RemoveAll();
	for ( int i=0;i<data.casters.Count();++i )
		if ( data.proofs->keys[i].certified )
			g_StaticLayerCasters.Insert(data.casters[i].renderable,0);
}

// Native depth ignores authored disableshadows on props (clientleafsystem.cpp IsEligibleShadowCaster). A prop authored
// that way whose bounds enclose the emitter is the light's own fixture (lamp housing, bulb cage): retail and the bake
// let that light through it, so it never occludes the light it houses. It still shadows every other light. Props over
// 64 units on an axis (facades, skybox geometry) are never fixtures; the bake uses the same limits (RESTIR_FIXTURE_*).
const float kShadowFixtureMargin=8.0f, kShadowFixtureMaxExtent=64.0f;
bool ShadowCasterHousesLight( const ShadowMapSceneCaster_t &caster, const Vector &origin )
{
	for ( int a=0;a<3;++a )
		if ( caster.maxs[a]-caster.mins[a]>kShadowFixtureMaxExtent ||
			origin[a]<caster.mins[a]-kShadowFixtureMargin || origin[a]>caster.maxs[a]+kShadowFixtureMargin ) return false;
	if ( caster.staticProp )
	{
		const auto found=g_StaticPropReceivers.Find(caster.renderable);
		return found!=g_StaticPropReceivers.InvalidHandle() && (g_StaticPropReceivers[found].authored.m_Flags&STATIC_PROP_NO_SHADOW);
	}
	IClientUnknown *unknown=caster.renderable->GetIClientUnknown();
	C_BaseEntity *entity=unknown ? unknown->GetBaseEntity() : NULL;
	return entity && entity->IsEffectActive(EF_NOSHADOW);
}

bool ProjectedCasterSkipped( const LocalLight_t &local, const ShadowMapSceneCaster_t &caster )
{
	if ( local.ownerEntIndex > 0 && !caster.staticProp )
	{
		IClientUnknown *unknown = caster.renderable->GetIClientUnknown();
		C_BaseEntity *entity = unknown ? unknown->GetBaseEntity() : nullptr;
		if ( entity && ( entity->entindex() == local.ownerEntIndex ||
			entity->GetRootMoveParent()->entindex() == local.ownerEntIndex ) ) return true;
	}
	if ( local.casterCutoff <= 0 ) return false;
	Vector nearest;
	for ( int i = 0; i < 3; ++i ) nearest[i] = clamp( local.world.origin[i], caster.mins[i], caster.maxs[i] );
	return nearest.DistToSqr( local.world.origin ) > local.casterCutoff * local.casterCutoff;
}

bool DistributeCasters( CShadowViewData &data )
{
	VPROF_BUDGET( "ShadowMapsDX12::DistributeCasters", "Shadowmaps" );
	data.casterRanges.SetCount(data.relevant.Count()*2);
	data.dynamicIndices.RemoveAll();
	// A plane-free influence containing the aggregate caster AABB accepts
	// every caster using exactly the original per-axis intersection predicate.
	Vector casterMins(FLT_MAX,FLT_MAX,FLT_MAX), casterMaxs(-FLT_MAX,-FLT_MAX,-FLT_MAX);
	bool validBounds=true;
	// Filter before building face keys, so a world chart containing the body can't be reused for the weapon.
	C_BasePlayer *owner = data.kind == SHADOWMAP_VIEW_VIEWMODEL ? C_BasePlayer::GetLocalPlayer() : nullptr;
	data.excludeLocalBody = owner && !owner->ShouldDrawLocalPlayer();
	for ( int c=0;c<data.casters.Count();++c )
	{
		const ShadowMapSceneCaster_t &caster=data.casters[c];
		if ( data.excludeLocalBody && !caster.staticProp )
		{
			IClientUnknown *unknown = caster.renderable->GetIClientUnknown();
			C_BaseEntity *entity = unknown ? unknown->GetBaseEntity() : nullptr;
			if ( entity && ( entity == owner || entity->GetRootMoveParent() == owner ) )
				continue;
		}
		data.dynamicIndices.AddToTail(c);
		validBounds=validBounds && caster.mins.IsValid() && caster.maxs.IsValid();
		for ( int a=0;a<3 && validBounds;++a ) validBounds=caster.mins[a]<=caster.maxs[a];
		AddBounds(casterMins,casterMaxs,caster.mins,caster.maxs);
	}
	data.dynamicBlocks.Build( data.casters, &data.dynamicIndices );
	int completeFirst=-1;
	for ( int l=0;l<data.relevant.Count();++l )
	{
		if ( !data.realtimeLocals[l] )
		{
			data.casterRanges[2*l]=data.casterIndices.Count(); data.casterRanges[2*l+1]=0;
			continue;
		}
		const LocalLight_t &local=LightByOwner(data.relevant[l]);
		const ShadowMapInfluenceVolume_t &volume=local.influence;
		const Vector origin(local.selected.origin[0],local.selected.origin[1],local.selected.origin[2]);
		bool complete = local.projectedRow < 0 && validBounds && volume.planeCount == 0;
		for ( int a=0;a<3 && complete;++a )
			complete=casterMins[a]>=volume.mins[a] && casterMaxs[a]<=volume.maxs[a];
		// Immutable fixtures are filtered separately in RenderDepth. Only test the dynamic
		// candidates here, after volume rejection unless we can reuse the entire list.
		for ( int i = 0; complete && i < data.dynamicIndices.Count(); ++i )
			complete = !ShadowCasterHousesLight( data.casters[data.dynamicIndices[i]], origin );
		if ( complete )
		{
			int count=data.dynamicIndices.Count(), first=completeFirst;
			if ( first<0 )
			{
				first=completeFirst=data.casterIndices.Count();
				if ( count>INT_MAX-first ) return Fail(SHADOWMAP_ERR_RESIDENCY);
				data.casterIndices.AddMultipleToTail(count);
				if ( count ) memcpy(data.casterIndices.Base()+first,data.dynamicIndices.Base(),count*sizeof(int));
			}
			data.casterRanges[2*l]=first; data.casterRanges[2*l+1]=count;
			continue;
		}
		uint32 first=data.casterIndices.Count();
		// Cube candidates are gathered once here, then classified into expanded
		// face frusta by HasDynamic and the scene draw, not re-enumerated six times.
		if ( data.dynamicIndices.Count() > INT_MAX - data.casterIndices.Count() )
			return Fail( SHADOWMAP_ERR_RESIDENCY );
		data.dynamicBlocks.Query( CasterVolume( volume ), data.dynamicIndices.Count(), [&]( int i )
		{
			const int c = data.dynamicIndices[i];
			const auto &caster = data.casters[c];
			if ( !ShadowMapScene_VolumeIntersectsBox( volume, caster.mins, caster.maxs ) ) return;
			if ( local.projectedRow >= 0 && ProjectedCasterSkipped( local, caster ) ) return;
			if ( !ShadowCasterHousesLight( caster, origin ) ) data.casterIndices.AddToTail( c );
		} );
		data.casterRanges[2*l]=first;
		data.casterRanges[2*l+1] = data.casterIndices.Count() - first;
	}
	return true;
}

// Producer leases cover active and queued receiver packets until terminal status.
bool TargetIdle( ShadowPage target )
{
	if ( !target ) return true;
	for ( const CShadowViewData *pooled : g_ViewPool )
		if ( pooled->leasedTargets.HasElement( target ) ) return false;
	return true;
}
// A lighting view can be READY before its queued render-target and material references are
// released by CFrameSlot::Recycle. Keep the owner reference until it is the only one left.
void RetireDetachedPages()
{
	for ( int i = 0; i < g_RetiredPages.Count(); )
	{
		ShadowPage page = g_RetiredPages[i];
		if ( page->GetReferenceCount() != 1 )
		{
			++i;
			continue;
		}
		ReleaseShadowPage( page );
		g_RetiredPages.FastRemove( i );
	}
}
bool ShadowResolutionTargetsIdle()
{
	if ( g_ViewStack.Count() ) return false;
	if ( !TargetIdle(g_WorkPage.target) ) return false;
	for ( const WorkPageSpare_t &spare : g_WorkPagePool )
		if ( !TargetIdle(spare.page) ) return false;
	if ( !TargetIdle(g_SunCascades.clean) || !TargetIdle(g_SunCascades.work) || !TargetIdle(g_SunCascades.rigid) ) return false;
	if ( !TargetIdle(g_StaticSunWork) || !TargetIdle(g_StaticSunClean) || !TargetIdle(g_ViewModelSun) ) return false;
	if ( !TargetIdle(g_StaticAtlas.target) ) return false;
	if ( !TargetIdle( g_StaticBaseDepth ) ) return false;
	if ( !TargetIdle( g_StaticSample ) || !TargetIdle( g_StaticResolve ) ) return false;
	for ( int s=0;s<g_SunSpares.Count();++s ) if ( !TargetIdle(g_SunSpares[s].target) ) return false;
	if ( !TargetIdle(g_SunSkyTarget) ) return false;
	return true;
}
void ResetCascadeTargets( SunCascadeTargets_t &sun )
{
	DestroyTarget(sun.clean); DestroyTarget(sun.work); DestroyTarget(sun.rigid); sun.size=0;
	for ( int c=0;c<4;++c ) { sun.caches[c]=ShadowCache_t(); sun.fits[c]=SunCascadeFit_t(); sun.volumes[c]=ShadowCasterVolume_t(); }
	for ( auto &storage : sun.storage ) storage = CascadeStorage_t();
}
void ResetSunTargets()
{
	ResetCascadeTargets(g_SunCascades);
	DestroyTarget( g_StaticSunClean );
	DestroyTarget( g_StaticSunWork );
	DestroyTarget( g_ViewModelSun );
	g_SunSkyTile.target = nullptr;
	g_StaticSunCache=ShadowCache_t();
	for ( int s=0;s<g_SunSpares.Count();++s ) DestroyTarget(g_SunSpares[s].target);
	g_SunSpares.RemoveAll();
}

// The flashlight band shares the work page with local lights.
int BandSlotSize( const ShadowMapResolution_t &r )
{
	return r_flashlightdepthres.GetInt() < r.projected ? r.projectorCap : r.projected;
}
int WorkSlotSize( const LocalLight_t &local )
{
	if ( local.projectedRow < 0 ) return g_WorkCellSize;
	int size = local.reservedSlot >= 0 ? BandSlotSize( g_ShadowRes ) : g_ShadowRes.projectorCap;
	if ( local.reservedSlot < 0 && size > g_WorkCellSize ) size /= 2;
	while ( size > local.requestedSide && size > DX12_SHADOW_STATIC_SLOT_MIN ) size /= 2;
	return size;
}
int BandHeight( int side, int bandSlot )
{
	int perRow = side / bandSlot;
	return ( ( DX12_PBR_RESERVED_FLASHLIGHTS + perRow - 1 ) / perRow ) * bandSlot;
}
int WorkCapacity( int side, int slot, int band )
{
	return ( side / slot ) * ( ( side - BandHeight( side, band ) ) / slot );
}
int WorkPageSide( int slotSize, int bandSlot, int needed )
{
	int side = 2048;
	while ( side < g_ShadowRes.page && WorkCapacity( side, slotSize, bandSlot ) < needed ) side *= 2;
	return side;
}

uint64 ShadowLevelBytes( int level )
{
	const ShadowMapResolution_t &r=kShadowResolution[level];
	const uint64 atlas=uint64(r.atlas)*r.atlas, sun=uint64(r.sun)*r.sun, local=uint64(r.local)*r.local;
	const uint64 viewModel=uint64(kViewModelSunSize)*kViewModelSunSize;
	const uint64 staticAtlas = uint64( r.page ) * r.page;
	const uint64 sunSkyTile = uint64( r.sun ) * ( r.sun / 4 );
	const uint64 skyClipSide = MAX( r.csm, r.sun );
	// Include the lazy rigid cascade, static billboard clean layer and separate sky clip depth target.
	const uint64 sunTargets = 3 * atlas + viewModel + 2 * sun + sunSkyTile + skyClipSide * skyClipSide;
	const uint64 localBytes = r_shadowmap_temporal.GetBool() ?
		8 * staticAtlas + 12 * local : 4 * ( staticAtlas + kStaticChartsPerFrame * local );
	return 4 * ( sunTargets + staticAtlas ) + localBytes;
}

int AllowedShadowResolution( int requested )
{
	uint64 usage = 0, budget = 0, dedicated = 0;
	const float limit = r_shadowmap_vram_limit.GetFloat();
	if ( limit <= 0 || !g_ShaderAPIDX12 || !g_ShaderAPIDX12->GetVideoMemory( usage, budget, dedicated ) )
		return requested;
	// DXGI's local budget can be well below physical VRAM. Leave the configured headroom for streaming
	// and other allocations made after the first shadow view.
	const uint64 capacity = budget && dedicated ? MIN( budget, dedicated ) : MAX( budget, dedicated );
	if ( !capacity )
		return requested;
	const uint64 available = uint64( limit * double( capacity ) );

	// Released pages remain committed until their GPU fences retire. Budget both sets during a switch;
	// keeping the current level needs no replacement pages.
	const bool allocated = g_SunCascades.work || g_WorkPage.target || g_StaticAtlas.target;
	int level = requested;
	while ( level > 0 && !( allocated && level == g_ShadowResLevel ) && usage + ShadowLevelBytes( level ) > available )
		--level;
	if ( level != requested )
		Warning( "Shadowmaps: r_shadowmap_resolution %d needs ~%llu MiB of new targets "
		         "(DXGI local usage %llu MiB, budget %llu MiB, dedicated %llu MiB, r_shadowmap_vram_limit %.2f). "
		         "Using %d.\n",
		    requested, ShadowLevelBytes( requested ) >> 20, usage >> 20, budget >> 20, dedicated >> 20, limit, level );
	return level;
}
// Changing shadow target resolution or re-enabling shadows invalidates
// depth contents, not the model hardware/LOD identities prepared at signon.
void InvalidateShadowDepthCaches()
{
	++g_StaticGeneration; if ( !g_StaticGeneration ) ++g_StaticGeneration;
	++g_CasterContentGeneration;
	if ( !g_CasterContentGeneration ) ShadowMapsDX12_InvalidateCasterRegistration();
}
void ResetWorkPage()
{
	DestroyTarget(g_WorkPage.target);
	for ( WorkPageSpare_t &spare : g_WorkPagePool ) DestroyTarget(spare.page);
	g_WorkPagePool.RemoveAll();
	g_WorkPage=WorkPage_t(); g_WorkSlotsFree.RemoveAll();
}
void ApplyShadowResolution()
{
	int requested=r_shadowmap_resolution.GetInt();
	if ( requested<0 || requested>3 ) requested=2;
	const bool temporal = r_shadowmap_temporal.GetBool();
	if ( requested!=g_RequestedResLevel || temporal != g_TemporalCharts )
	{
		g_RequestedResLevel=requested;
		g_AllowedResLevel=AllowedShadowResolution(requested);
	}
	const int level=g_AllowedResLevel;
	if ( level==g_ShadowResLevel && temporal == g_TemporalCharts ) return;
	if ( !ShadowResolutionTargetsIdle() ) return;
	ResetWorkPage();
	ResetSunTargets();
	DestroyTarget(g_SunSkyTarget);
	g_TemporalCharts = temporal;
	g_ShadowResLevel=level; g_ShadowRes=kShadowResolution[level];
	ResetStaticCharts();
	InvalidateShadowDepthCaches();
}
// The band never participates in free-list allocation, even when all flashlights are off.
bool ReconfigureWorkPage( int slotSize, int bandSlot, int neededSlots )
{
	int side = WorkPageSide( slotSize, bandSlot, neededSlots );
	if ( g_WorkPage.target && g_WorkPage.bandSlot == bandSlot )
		side = MAX( side, g_WorkPage.side );
	const int columns = side / slotSize;
	// Turning changes the visible face count. Keep the high-water size until the layout changes.
	if ( g_WorkPage.target && g_WorkPage.slotSize == slotSize && g_WorkPage.side == side &&
		g_WorkPage.bandSlot == bandSlot ) return true;
	// Switching grids on a crowded page changes ownership, not the texture.
	const bool reuse = g_WorkPage.target && g_WorkPage.side == side;
	if ( !reuse )
	{
		DestroyTarget( g_WorkPage.target );
		for ( WorkPageSpare_t &spare : g_WorkPagePool ) DestroyTarget( spare.page );
		g_WorkPagePool.RemoveAll();
	}
	++g_WorkPage.generation;
	g_WorkPage.slotSize = slotSize;
	g_WorkPage.columns = columns;
	g_WorkPage.bandSlot = bandSlot;
	g_WorkPage.bandPerRow = side / bandSlot;
	g_WorkPage.bandHeight = BandHeight( side, bandSlot );
	g_WorkPage.rows = ( side - g_WorkPage.bandHeight ) / slotSize;
	g_WorkPage.capacity = columns * g_WorkPage.rows;
	g_WorkPage.side = side;
	g_WorkPage.ownershipChanged = reuse;
	if ( !reuse ) g_WorkPage.target = CreateShadowDepthPage( "shadow_work_page", side, side );
	if ( !g_WorkPage.target ) return false;
	g_WorkSlotsFree.RemoveAll();
	g_WorkSlotsFree.EnsureCapacity(g_WorkPage.capacity);
	for ( int s = g_WorkPage.capacity - 1; s >= 0; --s ) g_WorkSlotsFree.AddToTail( s );
	// The new free list contains every slot, including indices that fit both layouts.
	for ( int l=0;l<g_Locals.Count();++l ) for ( int f=0;f<6;++f )
	{
		g_Locals[l].cache[f].valid=false;
		g_Locals[l].page[f] = g_Locals[l].slot[f] = -1;
	}
	for ( int l=0;l<g_Dynamic.Count();++l ) for ( int f=0;f<6;++f )
	{
		g_Dynamic[l].cache[f].valid=false;
		g_Dynamic[l].page[f] = g_Dynamic[l].slot[f] = -1;
	}
	return true;
}
bool WorkSlotRect( int slot, int &x, int &y )
{
	if ( slot >= kReservedWorkSlot )
	{
		int k = slot - kReservedWorkSlot;
		x = ( k % g_WorkPage.bandPerRow ) * g_WorkPage.bandSlot;
		y = ( k / g_WorkPage.bandPerRow ) * g_WorkPage.bandSlot;
		return true;
	}
	if ( slot<0 || !g_WorkPage.target || slot>=g_WorkPage.capacity ) return false;
	x=(slot%g_WorkPage.columns)*g_WorkPage.slotSize;
	y=g_WorkPage.bandHeight+(slot/g_WorkPage.columns)*g_WorkPage.slotSize;
	return true;
}
void ReleaseWorkSlot( LocalLight_t &local, int face )
{
	if ( local.slot[face]>=0 )
	{
		if ( local.slot[face] < kReservedWorkSlot ) g_WorkSlotsFree.AddToTail( local.slot[face] );
		g_WorkPage.ownershipChanged=true;
	}
	local.page[face]=-1; local.slot[face]=-1; local.cache[face]=ShadowCache_t();
}
void ReleaseOwnerSlots( int owner )
{
	LocalLight_t &local=LightByOwner(owner);
	local.projectionNear=local.projectionFar=0;
	for ( int f=0;f<local.faceCount;++f ) ReleaseWorkSlot(local,f);
}
void ReleaseBakedSlots()
{
	// Frame-boundary metadata detachment does not touch leased pixels; reuse is protected by the work-page copy below.
	for ( int l=0;l<g_Locals.Count();++l )
	{
		LocalLight_t &local=g_Locals[l];
		if ( local.resident || !LocalHasSlots(local) ) continue;
		local.projectionNear=local.projectionFar=0;
		for ( int f=0;f<local.faceCount;++f ) ReleaseWorkSlot(local,f);
	}
}
bool AllocateSlot( int owner, int face )
{
	VPROF_BUDGET( "ShadowMapsDX12::AllocateSlot", "Shadowmaps" );
	LocalLight_t &light=LightByOwner(owner);
	if ( light.slot[face]>=0 ) return true;
	if ( light.reservedSlot >= 0 )
	{
		light.page[face] = 0;
		light.slot[face] = kReservedWorkSlot + light.reservedSlot;
		return true;
	}
	if ( !g_WorkPage.target || !g_WorkSlotsFree.Count() ) return false;
	light.page[face]=0;
	light.slot[face]=g_WorkSlotsFree.Tail();
	g_WorkSlotsFree.Remove(g_WorkSlotsFree.Count()-1);
	return true;
}
bool ParentSamples( ShadowPage target )
{
	for ( int v=0;v<g_ViewStack.Count();++v )
	{
		const CShadowViewData &parent=*g_ViewStack[v];
		if ( parent.packet.cascadeAtlasTarget==target || parent.packet.staticSunTarget==target ||
			parent.packet.workPageTarget==target || parent.packet.staticAtlasTarget==target ) return true;
	}
	return false;
}
void MoveWorkPageCaches( ShadowPage previous, ShadowPage next )
{
	for ( int l=0;l<g_Locals.Count();++l ) for ( int f=0;f<6;++f )
		if ( g_Locals[l].cache[f].workTarget==previous ) g_Locals[l].cache[f].workTarget=next;
	for ( int l=0;l<g_Dynamic.Count();++l ) for ( int f=0;f<6;++f )
		if ( g_Dynamic[l].cache[f].workTarget==previous ) g_Dynamic[l].cache[f].workTarget=next;
}
// The page copy protects every chart a queued parent packet still samples, and every slot detached while a packet
// could sample its old pixels.
bool WritableWorkPage( CShadowViewData &data )
{
	VPROF_BUDGET( "ShadowMapsDX12::WritableWorkPage", "Shadowmaps" );
	if ( !g_WorkPage.target ) return false;
	const bool copy=( g_WorkPage.ownershipChanged && !TargetIdle(g_WorkPage.target) ) || ParentSamples(g_WorkPage.target);
	if ( !copy ) { g_WorkPage.ownershipChanged=false; return true; }
	const int size = g_WorkPage.side;
	ShadowPage previous=g_WorkPage.target, next=nullptr;
	for ( int i = 0; i < g_WorkPagePool.Count(); ++i )
		if ( g_WorkPagePool[i].size == size && TargetIdle( g_WorkPagePool[i].page ) )
		{
			next = g_WorkPagePool[i].page;
			g_WorkPagePool.FastRemove( i );
			break;
		}
	if ( !next )
	{
		char name[80]; V_snprintf(name,sizeof(name),"shadow_work_page_copy_%u_%u",g_MapGeneration,data.packet.viewGeneration);
		next=CreateShadowDepthPage(name,size,size);
		if ( !next ) return false;
	}
	// A pooled page has the right dimensions, not the current contents. Migrate every cached face.
	CopyDepthRect( data, next, previous, 0, 0, size );
	if ( ShadowWorkFailed() )
	{
		DestroyTarget( next );
		return false;
	}
	// The page this copy replaced goes back to the pool instead of being dropped: queued views may still sample it,
	// and a released page is only deleted at level shutdown. The pool stays at the frame-in-flight depth.
	if ( previous )
	{
		WorkPageSpare_t spare;
		spare.page = previous;
		spare.size = size;
		g_WorkPagePool.AddToTail( spare );
	}
	if ( g_PageCopyFrame!=(uint32)gpGlobals->framecount )
	{
		g_PageCopyFrame=(uint32)gpGlobals->framecount;
		g_FramePageCopies=0;
	}
	++g_FramePageCopies; ++data.stats.pageCopies;
	g_WorkPage.target=next; g_WorkPage.ownershipChanged=false;
	MoveWorkPageCaches(previous,next);
	return true;
}

void SetupLightView( CViewSetup &setup, const Vector &origin, const Vector &forward, const Vector &up,
	const VMatrix &projection, float nearDepth, float farDepth, int size, bool ortho, float halfExtent, float tanHalfFov )
{
	setup=CViewSetup(); setup.origin=origin; VectorAngles(forward,up,setup.angles);
	setup.x=setup.y=setup.m_nUnscaledX=setup.m_nUnscaledY=0;
	setup.width=setup.height=setup.m_nUnscaledWidth=setup.m_nUnscaledHeight=size;
	setup.zNear=nearDepth; setup.zFar=farDepth; setup.zNearViewmodel=nearDepth; setup.zFarViewmodel=farDepth;
	setup.fov=setup.fovViewmodel=RAD2DEG(2*atanf(tanHalfFov)); setup.m_flAspectRatio=1;
	setup.m_bOrtho=ortho; setup.m_OrthoLeft=-halfExtent; setup.m_OrthoRight=halfExtent;
	setup.m_OrthoTop=-halfExtent; setup.m_OrthoBottom=halfExtent;
	setup.m_bDoBloomAndToneMapping=false;
	setup.m_bCustomProjMatrix=true; setup.m_matCustomProjMatrix=projection;
	// The engine camera convention is right/up/-forward, unlike the shared
	// +forward chart. Convert ONLY this engine projection; GPU records stay P*V.
	for ( int row=0;row<4;++row ) setup.m_matCustomProjMatrix[row][2]=-projection[row][2];
}
// S3: the frozen shadow camera range of a light, shared by its static chart, its work chart and its record so all
// three describe the same projection planes (the arithmetic of BuildLocal's gpu.shadowNear/shadowFar/nominalTan).
bool LocalShadowRange( const LocalLight_t &local, float localNear, float &nearDepth, float &farDepth, float &nominalTan )
{
	const DX12LightingSelectedLight &light=local.selected;
	farDepth=local.influence.zFar;
	if ( light.endFade>light.startFade ) farDepth=MIN(farDepth,light.endFade);
	if ( light.attenuationRadius>0 ) farDepth=MIN(farDepth,light.attenuationRadius);
	if ( local.cullRadius>0 ) farDepth=MIN(farDepth,local.cullRadius);
	farDepth=MAX(farDepth,local.influence.zNear+1.0f);
	if ( !ShadowMap_IsFiniteFloat(farDepth) || farDepth<=local.influence.zNear ) return false;
	nearDepth=MIN(localNear,MAX(local.influence.zNear,farDepth*0.5f));
	nominalTan=local.influence.tanRenderedHalfFov*float(DX12_SHADOW_LOCAL_SLOT_USEFUL)/float(DX12_SHADOW_LOCAL_SLOT_SIZE);
	return ShadowMap_IsFiniteFloat(nearDepth) && nearDepth>0 && nearDepth<farDepth &&
		ShadowMap_IsFiniteFloat(nominalTan) && nominalTan>0;
}
// One face's chart projection at `size` texels (U useful). The static chart and the work chart differ only in size.
bool LocalFaceProjection( const LocalLight_t &local, int face, int size, int useful, float nearDepth, float farDepth,
	VMatrix &clip, float &tanRenderedHalfFov, CViewSetup &viewSetup, ShadowCasterVolume_t &volume )
{
	VMatrix worldToView, projection;
	Vector forward, up, right;
	if ( local.projectedRow >= 0 )
	{
		forward = local.world.normal;
		up = local.chartUp;
		ShadowMapScene_BuildViewMatrix( local.world.origin, forward, up, worldToView );
		float tx = local.chartTanH * size / useful, ty = local.chartTanV * size / useful;
		float z = farDepth / ( farDepth - nearDepth );
		projection.Init( 1/tx,0,0,0, 0,1/ty,0,0, 0,0,z,-nearDepth*z, 0,0,1,0 );
		MatrixMultiply( projection, worldToView, clip );
		tanRenderedHalfFov = MAX( tx, ty );
	}
	else
	{
		ShadowMapScene_LocalFaceMatrices( local.world, face, nearDepth, farDepth, size, useful,
			worldToView, projection, clip, tanRenderedHalfFov );
		forward.Init( worldToView[2][0], worldToView[2][1], worldToView[2][2] );
		up.Init( worldToView[1][0], worldToView[1][1], worldToView[1][2] );
		if ( local.faceCount == 1 )
		{
			// Roll the grid inside the circular cone. A vertical silhouette then crosses columns
			// at a 1:2 slope instead of taking long, coherent single-texel steps. Keep the raster
			// camera and receiver matrix in lockstep, including for static-to-work depth copies.
			constexpr float sine = 0.4472135955f, cosine = 2.f * sine;
			right.Init( worldToView[0][0], worldToView[0][1], worldToView[0][2] );
			up = cosine * up + sine * right;
			for ( int i = 0; i < 4; ++i )
			{
				const float x = clip[0][i], y = clip[1][i];
				clip[0][i] = cosine * x - sine * y;
				clip[1][i] = sine * x + cosine * y;
			}
		}
	}
	SetupLightView(viewSetup,local.world.origin,forward,up,projection,nearDepth,farDepth,size,false,0,tanRenderedHalfFov);
	return ExtractVolume(clip,volume);
}
// Whether one of the last caster query's uncertified (animated, deforming) casters lies in the light's influence with
// a shadow that reaches the last main view's receiver region. Those casters exist only in the per-frame overlay.
bool LocalShadowsMovingCaster( const LocalLight_t &local )
{
	const ShadowCasterSnapshot_t &snapshot=g_CasterSnapshot;
	if ( snapshot.mapGeneration!=g_MapGeneration ) return false;
	ShadowCasterCull_t cull;
	float nearDepth,nominalTan;
	if ( !LocalShadowRange(local,0.1f,nearDepth,cull.farDistance,nominalTan) ) return false;
	cull.sun=false; cull.margin=kReceiverMargin; cull.origin=local.world.origin; cull.tanMargin=0;
	const bool region=g_ReceiverRegion.frame>=0;
	for ( int i=0;i<snapshot.casters.Count();++i )
	{
		const ShadowMapSceneCaster_t &caster=snapshot.casters[i];
		if ( snapshot.proofs.keys[i].certified ) continue;
		if ( !ShadowMapScene_VolumeIntersectsBox(local.influence,caster.mins,caster.maxs) ) continue;
		if ( !region || !CasterCulled(cull,caster) ) return true;
	}
	return false;
}
bool StaticChartSamplable( const LocalLight_t &local, int face, float nearDepth, float farDepth )
{
	const StaticChart_t &chart=local.staticChart[face];
	return chart.valid && chart.cell>=0 && !chart.dirty && chart.mapGeneration==g_MapGeneration &&
		chart.staticGeneration==g_StaticGeneration && chart.registrationGeneration==g_StaticLayerGeneration &&
		chart.nearDepth==nearDepth && chart.farDepth==farDepth;
}
int ChartCasterCompare( const ShadowChartCaster_t *a, const ShadowChartCaster_t *b )
{
	uintp x=(uintp)a->renderable,y=(uintp)b->renderable;
	if ( x!=y ) return x<y ? -1 : 1;
	return a->staticProp==b->staticProp ? 0 : a->staticProp ? 1 : -1;
}
struct ShadowFaceJob_t
{
	const CShadowViewData *data;
	const ShadowCasterVolume_t *volume;
	ShadowFaceCandidates_t *output;
};

void CollectFaceJob( ShadowFaceJob_t &job )
{
	const CShadowViewData &data=*job.data;
	ShadowFaceCandidates_t &out=*job.output;
	out.keys.RemoveAll();
	out.drawOrder.RemoveAll();
	int count=data.drawCandidateFirst>=0 ? data.drawCandidateCount : data.dynamicIndices.Count();
	bool ordered=true;
	auto collect = [&]( int i )
	{
		int index=data.drawCandidateFirst>=0 ? data.casterIndices[data.drawCandidateFirst+i] : data.dynamicIndices[i];
		const ShadowMapSceneCaster_t &caster=data.casters[index];
		if ( !BoxInVolume(*job.volume,caster.mins,caster.maxs) ) return;
		out.drawOrder.AddToTail(index);
		ShadowChartCaster_t entry=data.proofs->keys[index];
		entry.culled=data.cullCasters && CasterCulled(data.casterCull,caster);
		if ( out.keys.Count() && ChartCasterCompare(&out.keys.Tail(),&entry)>0 ) ordered=false;
		out.keys.AddToTail(entry);
	};
	if ( data.drawCandidateFirst < 0 )
		data.dynamicBlocks.Query( *job.volume, count, collect );
	else
		for ( int i = 0; i < count; ++i ) collect( i );
	if ( !ordered )
		std::sort( out.keys.Base(), out.keys.Base()+out.keys.Count(),
			[]( const ShadowChartCaster_t &a, const ShadowChartCaster_t &b ) { return ChartCasterCompare(&a,&b)<0; } );
}

void UseFaceCandidates( CShadowViewData &data, ShadowFaceCandidates_t &face )
{
	data.dynamicFaceDrawOrder.Swap(face.drawOrder);
	data.localFaceCasters.Swap(face.keys);
}
// Whether a chart's overlay has anything to draw without a rigid layer (sun overlays and the static sun).
bool AnyReceivedCaster( const CShadowViewData &data )
{
	for ( int i=0;i<data.localFaceCasters.Count();++i ) if ( !data.localFaceCasters[i].culled ) return true;
	return false;
}
void CollectLocalFaceCasters( CShadowViewData &data, const ShadowCasterVolume_t &volume )
{
	VPROF_BUDGET( "ShadowMapsDX12::CollectLocalFaceCasters", "Shadowmaps" );
	ShadowFaceJob_t job={ &data, &volume, &data.cubeFaces[0] };
	CollectFaceJob(job);
	UseFaceCandidates(data,*job.output);
}

bool SameDetailOrientation( const ShadowMapDetailOrientation_t &a, const ShadowMapDetailOrientation_t &b )
{
	return a.m_nGeneration==b.m_nGeneration && a.m_vecViewOrigin==b.m_vecViewOrigin &&
		a.m_vecViewForward==b.m_vecViewForward && a.m_vecViewRight==b.m_vecViewRight && a.m_vecViewUp==b.m_vecViewUp;
}
bool ReuseCommittedChart( const CShadowViewData &data, const ShadowCache_t &cache, ShadowPage work,
	uint32 slotGeneration, bool billboards, uint32 detailGeneration, bool projected = false )
{
	VPROF_BUDGET( "ShadowMapsDX12::ReuseCommittedChart", "Shadowmaps" );
	if ( !cache.valid || cache.pending || cache.committedFrame<0 || cache.committedFrame==gpGlobals->framecount || !cache.reusableContent ||
		cache.workTarget!=work || cache.staticGeneration!=g_StaticGeneration ||
		cache.slotGeneration!=slotGeneration || ( !projected && cache.registrationGeneration!=g_CasterRegistrationGeneration ) ||
		cache.detailGeneration!=detailGeneration || cache.hadBillboards!=billboards ||
		(billboards && !SameDetailOrientation(cache.detail,data.detail)) ||
		cache.dynamicCasters.Count()!=data.localFaceCasters.Count() ) return false;
	// The detail generation covers both the receiver orientation and animated grass in admitted sun charts.
	for ( int i=0;i<cache.dynamicCasters.Count();++i )
	{
		const ShadowChartCaster_t &old=cache.dynamicCasters[i], &now=data.localFaceCasters[i];
		if ( ChartCasterCompare(&old,&now) || !old.certified || !now.certified || old.culled!=now.culled ||
			( projected && ( old.notificationRevision != now.notificationRevision ||
				old.registrationRevision != now.registrationRevision ) ) ||
			old.contentBytes!=now.contentBytes ||
			memcmp(cache.content.Base()+old.contentFirst,data.proofs->content.Base()+now.contentFirst,now.contentBytes) ) return false;
	}
	return true;
}
void CaptureChartContent( CShadowViewData &data, ShadowCache_t &cache, ShadowPage work )
{
	cache.pendingDetail=data.detail; cache.pendingWorkTarget=work;
	cache.pendingContentGeneration=data.casterContentGeneration;
	cache.pendingDynamicCasters.RemoveAll(); cache.pendingContent.RemoveAll();
	cache.pendingRigidCasters=false; cache.pendingOverlayCasters=false;
	int oldIndex=0;
	for ( int i=0;i<data.localFaceCasters.Count();++i )
	{
		ShadowChartCaster_t key=data.localFaceCasters[i];
		int source=key.contentFirst;
		while ( oldIndex<cache.dynamicCasters.Count() && ChartCasterCompare(&cache.dynamicCasters[oldIndex],&key)<0 ) ++oldIndex;
		bool sameCaster=oldIndex<cache.dynamicCasters.Count() && !ChartCasterCompare(&cache.dynamicCasters[oldIndex],&key);
		key.stableAtCommit=false; key.layerRigid=false;
		if ( sameCaster )
		{
			const ShadowChartCaster_t &old=cache.dynamicCasters[oldIndex++];
			key.stableAtCommit=key.certified && old.certified && key.registrationRevision==old.registrationRevision &&
				key.contentBytes==old.contentBytes &&
				!memcmp(cache.content.Base()+old.contentFirst,data.proofs->content.Base()+source,key.contentBytes);
			// A key that changed at the previous commit is still an overlay
			// input, even if this one sample happens to coincide (tick cadence).
			key.layerRigid=key.stableAtCommit && old.stableAtCommit;
		}
		data.casters[key.casterIndex].rigid=key.layerRigid; data.casters[key.casterIndex].culled=key.culled;
		if ( key.layerRigid ) cache.pendingRigidCasters=true;
		else if ( !key.culled ) cache.pendingOverlayCasters=true;
		key.contentFirst=cache.pendingContent.Count();
		if ( key.contentBytes )
		{
			int first=cache.pendingContent.AddMultipleToTail(key.contentBytes);
			memcpy(cache.pendingContent.Base()+first,data.proofs->content.Base()+source,key.contentBytes);
		}
		cache.pendingDynamicCasters.AddToTail(key);
	}
}
void AddReportVolume( CShadowViewData &data, int id, const ShadowCasterVolume_t &volume, int cubeFace = -1 )
{
	VPROF_BUDGET( "ShadowMapsDX12::AddReportVolume", "Shadowmaps" );
	data.volumes.AddToTail( ShadowVolumeReport_t{ id, cubeFace, volume } );
}

// height 0: square. The static sun work target is taller: its sun-sky tile lies below the chart (UpdateSunSkyTile).
bool CreateSunTarget( ShadowPage &target, const char *name, int size, int height = 0 )
{
	if ( !target )
		target = CreateShadowDepthPage( name, size, height ? height : size );
	return target!=0;
}

bool WritableSunTarget( CShadowViewData &data, ShadowPage &work, int size, ShadowCache_t *caches, int count, int height = 0 )
{
	if ( !ParentSamples(work) ) return true;
	ShadowPage next=nullptr;
	for ( int i = 0; i < g_SunSpares.Count(); ++i )
		if ( g_SunSpares[i].size == size && g_SunSpares[i].height == height && TargetIdle( g_SunSpares[i].target ) )
		{
			next = g_SunSpares[i].target;
			g_SunSpares.FastRemove( i );
			break;
		}
	if ( !next )
	{
		char name[80]; V_snprintf(name,sizeof(name),"shadow_sun_nested_%u",data.packet.viewGeneration);
		next = CreateShadowDepthPage( name, size, height ? height : size );
	}
	if ( !next ) return false;
	const ShadowPage previous=work;
	// The single-cache caller is the whole static-sun target. A pending clean
	// rebuild overwrites every texel in RenderChart: either RenderDepth clears
	// work directly, or its rebuilt clean target is restored over all of work.
	// Preserve the old pixels for every other case (especially cascade atlases).
	const bool overwriteWholeTarget=count==1 && caches[0].pending && !caches[0].pendingReady && !caches[0].pendingClean;
	if ( !overwriteWholeTarget ) CopyDepthRect(data,next,previous,0,0,size);
	if ( ShadowWorkFailed() ) { DestroyTarget(next); return false; }
	for ( int c=0;c<count;++c )
	{
		ShadowCache_t &cache=caches[c];
		if ( cache.workTarget==previous ) cache.workTarget=next;
		if ( cache.pendingWorkTarget==previous ) cache.pendingWorkTarget=next;
		cache.footprintKnown=false; cache.pendingFootprintWorkTarget=0; cache.footprintCowInvalidated=true;
	}
	work=next;
	SpareSunTarget_t spare;
	spare.size = size;
	spare.height = height;
	spare.target = previous;
	g_SunSpares.AddToTail( spare );
	return true;
}
// The entry sky is map geometry. Dynamic caster movement requires another
// depth pass, not another projection of the same triangles.
void ProjectSunSkyMesh( ProjectedSkyMesh_t &mesh, const float matrix[16], int region )
{
	mesh.positions.RemoveAll();
	VMatrix clip; memcpy(&clip[0][0],matrix,sizeof(mesh.matrix));
	for ( int e=0;e<g_SunSky.entryFaces.Count();++e )
	{
		const SunSkyFace_t &face=g_SunSky.faces[g_SunSky.entryFaces[e]];
		if ( region>=0 && face.region!=region ) continue;
		const Vector *polygon=&g_SunSky.vertices[face.firstVertex];
		for ( int v=1;v+1<face.vertexCount;++v )
		{
			const Vector *corners[3]={ polygon, polygon+v, polygon+v+1 };
			for ( int c=0;c<3;++c )
			{
				Vector4D position; Vector4DMultiplyPosition(clip,*corners[c],position);
				const int first=mesh.positions.AddMultipleToTail(4);
				memcpy(mesh.positions.Base()+first,position.Base(),4*sizeof(float));
			}
		}
	}
	memcpy(mesh.matrix,matrix,sizeof(mesh.matrix));
	mesh.map=g_MapCounter; mesh.region=region; mesh.travel=g_SunSky.travel;
}
bool BuildSunSkyClip( CShadowViewData &data, const ShadowCache_t &cache, int chartLight, DX12ShadowSkyClip &skyClip )
{
	VPROF_BUDGET( "ShadowMapsDX12::BuildSunSkyClip", "Shadowmaps" );
	if ( data.sunSkyRegion==kSunSkyClipOff ) return false;
	ProjectedSkyMesh_t &mesh=data.skyMesh[~uint32(chartLight) % uint32(ARRAYSIZE(data.skyMesh))];
	if ( mesh.map!=g_MapCounter || mesh.region!=data.sunSkyRegion || mesh.travel!=g_SunSky.travel ||
		memcmp(mesh.matrix,cache.pendingMatrix,sizeof(mesh.matrix)) )
		ProjectSunSkyMesh(mesh,cache.pendingMatrix,data.sunSkyRegion);
	if ( !mesh.positions.Count() ) return false;
	if ( !g_SunSkyTarget )
	{
		const int size = MAX( g_ShadowRes.csm, g_ShadowRes.sun );
		// Created on the first shadowed view of a map; the startup allocation phase is closed by then.
		materials->ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly();
		materials->BeginRenderTargetAllocation();
		g_SunSkyTarget = g_PassMaterials->CreateRenderTarget( { "shadow_sun_sky_clip", size, size,
			RT_SIZE_LITERAL, IMAGE_FORMAT_R32F, MATERIAL_RT_DEPTH_ONLY, 0,
			0, RenderTargetDescDX12::ClearDepthZero } );
		if ( g_SunSkyTarget ) g_SunSkyTarget->AddRef();
		materials->EndRenderTargetAllocation();
		materials->FinishRenderTargetAllocation();
		if ( !g_SunSkyTarget ) return Fail( SHADOWMAP_ERR_RESIDENCY );
	}
	data.Lease( g_SunSkyTarget );
	skyClip.target=g_SunSkyTarget; skyClip.clipPositions=mesh.positions.Base(); skyClip.vertexCount=mesh.positions.Count()/4;
	skyClip.depthBias=kSunSkyClipBiasUnits/(cache.pendingDepth[1]-cache.pendingDepth[0]);
	return true;
}

// Clip-space triangles ( x, y, z, w per vertex ) with the sky depth material: depth only, FARTHER, no pixel stage.
void DrawSkyDepthTriangles( IMatRenderContext &context, const float *position, int vertexCount )
{
	for ( int remaining = vertexCount; remaining; )
	{
		IMesh *mesh = context.GetDynamicMesh( true, nullptr, nullptr, g_SkyDepth );
		int vertices, indices;
		context.GetMaxToRender( mesh, false, &vertices, &indices );
		const int triangles = MIN( remaining, MIN( vertices, indices ) ) / 3;
		Assert( triangles > 0 );
		CMeshBuilder builder;
		builder.Begin( mesh, MATERIAL_TRIANGLES, triangles );
		const int count = triangles * 3;
		for ( int i = 0; i < count; ++i, position += 4 )
		{
			builder.Position3fv( position );
			builder.TexCoord1f( 0, position[3] );
			builder.AdvanceVertex();
		}
		builder.End();
		mesh->Draw();
		remaining -= count;
	}
}

// Andrew's monotone chain: counter-clockwise, without collinear points.
void ConvexHull( CUtlVector<Vector2D> &points, CUtlVector<Vector2D> &hull )
{
	std::sort( points.Base(), points.Base() + points.Count(),
	    []( const Vector2D &a, const Vector2D &b )
	    {
		    return a.x < b.x || ( a.x == b.x && a.y < b.y );
	    } );
	const auto turn = []( const Vector2D &o, const Vector2D &a, const Vector2D &b )
	{
		return ( a.x - o.x ) * ( b.y - o.y ) - ( a.y - o.y ) * ( b.x - o.x );
	};
	hull.SetCount( 2 * points.Count() );
	int k = 0;
	for ( int i = 0; i < points.Count(); ++i )
	{
		while ( k >= 2 && turn( hull[k - 2], hull[k - 1], points[i] ) <= 0.f )
			--k;
		hull[k++] = points[i];
	}
	for ( int i = points.Count() - 2, lower = k + 1; i >= 0; --i )
	{
		while ( k >= lower && turn( hull[k - 2], hull[k - 1], points[i] ) <= 0.f )
			--k;
		hull[k++] = points[i];
	}
	hull.SetCountNonDestructively( MAX( k - 1, 0 ) );
}

// Every entry face dilated by 1.5 tile texels: the hull of its corners, each widened by an octagon around a disk of
// that radius, so the four texel centers around any column the face covers lie inside it. The depth extends the
// face's plane; a face too steep for that across the dilation keeps its nearest corner's depth.
void ProjectSunSkyTile( SunSkyTile_t &tile, const float matrix[16], int region )
{
	tile.positions.RemoveAll();
	memcpy( tile.matrix, matrix, sizeof( tile.matrix ) );
	tile.map = g_MapCounter;
	tile.region = region;
	tile.travel = g_SunSky.travel;
	if ( region == kSunSkyClipOff )
		return;
	VMatrix clip;
	memcpy( &clip[0][0], matrix, sizeof( tile.matrix ) );
	const float radius = 3.f / ( SunSkyTileSize() * cosf( M_PI_F / 8.f ) );
	for ( int e = 0; e < g_SunSky.entryFaces.Count(); ++e )
	{
		const SunSkyFace_t &face = g_SunSky.faces[g_SunSky.entryFaces[e]];
		if ( region >= 0 && face.region != region )
			continue;
		tile.corners.RemoveAll();
		tile.points.RemoveAll();
		Vector center( 0, 0, 0 ), normal( 0, 0, 0 );
		float nearest = FLT_MAX;
		for ( int v = 0; v < face.vertexCount; ++v )
		{
			Vector4D p;
			Vector4DMultiplyPosition( clip, g_SunSky.vertices[face.firstVertex + v], p );
			tile.corners.AddToTail( Vector( p.x, p.y, p.z ) );
			center += tile.corners.Tail();
			nearest = MIN( nearest, p.z );
			for ( int k = 0; k < 8; ++k )
			{
				const float angle = k * M_PI_F / 4.f;
				tile.points.AddToTail( Vector2D( p.x + radius * cosf( angle ), p.y + radius * sinf( angle ) ) );
			}
		}
		center /= face.vertexCount;
		// Newell's normal: depth = center.z - ( normal.x * dx + normal.y * dy ) / normal.z.
		for ( int v = 0; v < tile.corners.Count(); ++v )
		{
			const Vector &a = tile.corners[v], &b = tile.corners[( v + 1 ) % tile.corners.Count()];
			normal.x += ( a.y - b.y ) * ( a.z + b.z );
			normal.y += ( a.z - b.z ) * ( a.x + b.x );
			normal.z += ( a.x - b.x ) * ( a.y + b.y );
		}
		const bool planar = fabsf( normal.z ) * 0.25f > ( fabsf( normal.x ) + fabsf( normal.y ) ) * radius;
		ConvexHull( tile.points, tile.hull );
		for ( int v = 1; v + 1 < tile.hull.Count(); ++v )
		{
			const Vector2D *triangle[3] = { &tile.hull[0], &tile.hull[v], &tile.hull[v + 1] };
			for ( int c = 0; c < 3; ++c )
			{
				const Vector2D &p = *triangle[c];
				float z = nearest;
				if ( planar )
					z = center.z - ( normal.x * ( p.x - center.x ) + normal.y * ( p.y - center.y ) ) / normal.z;
				const int first = tile.positions.AddMultipleToTail( 4 );
				float *out = tile.positions.Base() + first;
				out[0] = p.x;
				out[1] = p.y;
				out[2] = clamp( 0.75f - 0.5f * z, 0.f, 1.f );
				out[3] = 1.f;
			}
		}
	}
}

// Draws the tile into the static work target when its mesh or that target changed. A target that a parent view on the
// stack still samples is replaced first, as for a chart. With the sky clip off the tile is cleared to "no test".
bool UpdateSunSkyTile( CShadowViewData &data, ShadowCache_t &cache )
{
	SunSkyTile_t &tile = g_SunSkyTile;
	if ( tile.map != g_MapCounter || tile.region != data.sunSkyRegion || tile.travel != g_SunSky.travel ||
	    memcmp( tile.matrix, cache.matrix, sizeof( tile.matrix ) ) )
	{
		ProjectSunSkyTile( tile, cache.matrix, data.sunSkyRegion );
		tile.target = nullptr;
	}
	if ( tile.target == g_StaticSunWork )
		return true;
	if ( !WritableSunTarget( data, g_StaticSunWork, g_ShadowRes.sun, &cache, 1, StaticSunHeight() ) )
		return Fail( SHADOWMAP_ERR_RESIDENCY );
	const int y = g_ShadowRes.sun, size = SunSkyTileSize();
	CMatRenderContextPtr context( materials );
	PIXEVENT( context, "Sun sky tile" );
	IMatRenderContextDX12 *native = g_PassMaterials->QueryRenderContext( context, MATRENDERCONTEXT_DX12_INTERFACE_VERSION );
	context->PushRenderTargetAndViewport( g_StaticSunWork, g_StaticSunWork, 0, y, size, size );
	native->ClearDepthRect( { 0, y, size, size }, tile.region == kSunSkyClipOff ? 1.f : 0.f );
	DrawSkyDepthTriangles( *context, tile.positions.Base(), tile.positions.Count() / 4 );
	context->PopRenderTargetAndViewport();
	tile.target = g_StaticSunWork;
	return true;
}
bool RenderDepth( CShadowViewData &data, ShadowPage target, int x, int y, int size,
	const CViewSetup &lightView, const ShadowCasterVolume_t &volume, bool clear, bool world, bool immutable, bool dynamic, bool detail,
	bool orientedDetail = false, ShadowMapDynamicLayer_t dynamicLayer = SHADOWMAP_DYNAMIC_ALL,
	ShadowMapDepthFootprint_t *footprint = NULL, CShadowMapRopeFootprint *ropeFootprint = NULL,
	const DX12ShadowSkyClip *skyClip = NULL, const ShadowTileRect_t *strip = NULL )
{
	VPROF_BUDGET( "ShadowMapsDX12::RenderDepth", "Shadowmaps" );
	data.Lease( target );
	++g_FrameDepthRenders;
	++data.stats.depthRenders;
	ShadowMapDepthScene_t scene;
	scene.lightView=lightView; scene.receiverView=data.receiver; scene.volume=volume; scene.detail=data.detail; scene.detail.m_nShadowSkyRegion=skyClip ? data.sunSkyRegion : -1;
	scene.casters=&data.casters; scene.passMaterials=g_PassMaterials; scene.casterDraw=g_CasterDraw; scene.target=target;
	// Immutable geometry is queried only on a clean miss, against the actual light face or sun cascade.
	Assert( !immutable || !dynamic );
	scene.candidateIndices=&data.dynamicFaceDrawOrder;
	if ( immutable )
	{
		scene.casters = &data.immutable->geometry;
		data.lightImmutableIndices.RemoveAll();
		data.immutable->blocks.Query( volume, scene.casters->Count(), [&]( int index )
		{
			const auto &caster = ( *scene.casters )[index];
			if ( !BoxInVolume( volume, caster.mins, caster.maxs ) ) return;
			if ( data.cleanLight )
			{
				if ( !ShadowMapScene_VolumeIntersectsBox( *data.cleanLight, caster.mins, caster.maxs ) ||
					ShadowCasterHousesLight( caster, data.cleanLightOrigin ) ) return;
				if ( data.projectedCasterLight && ProjectedCasterSkipped( *data.projectedCasterLight, caster ) ) return;
			}
			data.lightImmutableIndices.AddToTail( index );
		} );
		scene.candidateIndices = &data.lightImmutableIndices;
	}
	scene.candidateFirst=0;
	scene.candidateCount = scene.candidateIndices ? ( dynamic || immutable ? scene.candidateIndices->Count() : 0 ) :
		scene.casters->Count();
	scene.x=x; scene.y=y; scene.size=size; scene.clear=clear;
	if ( strip )
	{
		scene.stripX = strip->x0;
		scene.stripY = strip->y0;
		scene.stripWidth = strip->x1 - strip->x0;
		scene.stripHeight = strip->y1 - strip->y0;
		++data.stats.cascadeStrips;
		data.stats.cascadeStripCasters += data.lightImmutableIndices.Count();
	}
	scene.drawWorld=world; scene.drawStatic=immutable; scene.drawDynamic=dynamic; scene.drawDetail=detail; scene.orientedDetail=orientedDetail; scene.instanceCasters=r_shadowmap_instancing.GetBool();
	scene.dynamicLayer=dynamicLayer;
	scene.overlayCasterDraws=dynamic ? &data.stats.overlayCasterDraws : NULL;
	if ( dynamicLayer==SHADOWMAP_DYNAMIC_RIGID ) scene.overlayCasterDraws=NULL;
	scene.overlayFootprint=footprint;
	scene.overlayRopeFootprint=ropeFootprint;
	scene.skyClip=skyClip; scene.skyRegion=skyClip ? data.sunSkyRegion : -1;
	{
		VPROF_BUDGET( "ShadowMapsDX12::RenderDepth.DrawScene", "Shadowmaps" );
		ViewRender_DrawShadowMapScene(scene);
	}
	if ( world || immutable || (detail && !orientedDetail) ) ++data.stats.staticRedraws;
	if ( dynamic || (detail && orientedDetail) ) ++data.stats.dynamicRedraws;
	return true;
}

void StartChart( ShadowCache_t &cache, const float matrix[16], const float depth[4], const CViewSetup &setup,
	const ShadowCasterVolume_t &volume, bool rebuild, bool dynamic, bool billboards, uint32 detailGeneration, uint32 slotGeneration )
{
	cache.pending=true; cache.pendingReady=false; cache.pendingClean=!rebuild;
	cache.pendingRopeFootprint=NULL;
	cache.pendingDynamic=dynamic; cache.pendingBillboards=billboards;
	cache.pendingStaticGeneration=g_StaticGeneration; cache.pendingDetailGeneration=detailGeneration; cache.pendingSlotGeneration=slotGeneration;
	// Capture before any clean/overlay draw, including callbacks from DrawModel.
	cache.pendingNotifications=cache.notifications;
	cache.pendingWorkTarget=0;
	cache.pendingRigidReady=false; cache.pendingRigidInputsInvalidated=false; cache.pendingRigidTarget=0;
	cache.pendingRigidCasters=false; cache.pendingOverlayCasters=false;
	cache.pendingRegistrationGeneration=g_CasterRegistrationGeneration;
	memcpy(cache.pendingMatrix,matrix,sizeof(cache.pendingMatrix));
	if ( depth ) memcpy(cache.pendingDepth,depth,sizeof(cache.pendingDepth));
	cache.pendingView=setup; cache.pendingVolume=volume;
}

// Only retained-layer casters participate in this proof. An actor's draw-time
// notification must not invalidate an unrelated sleeping prop's rigid layer.
// Handle resolution and per-entity registration stamps protect removal/re-add
// without invalidating unchanged rigids when an uncertain actor is registered.
bool PendingRigidInputsUnchanged( const ShadowCache_t &cache, ShadowRigidChange_t *change = NULL )
{
	uint32 failure=cache.pendingRigidInputsInvalidated ? RIGID_PROOF_INVALIDATED :
		(cache.pendingStaticGeneration!=g_StaticGeneration ? RIGID_CLEAN_CHANGED : 0);
	for ( int i=0;i<cache.pendingDynamicCasters.Count() && !failure;++i )
	{
		const ShadowChartCaster_t &key=cache.pendingDynamicCasters[i];
		if ( !key.layerRigid ) continue;
		C_BaseEntity *entity=key.entity.Get();
		if ( !entity ) failure=RIGID_MEMBERSHIP_CHANGED;
		else if ( entity->GetShadowDepthRegistrationRevision()!=key.registrationRevision ) failure=RIGID_REGISTRATION_CHANGED;
		else if ( entity->GetShadowDepthRevision()!=key.notificationRevision ) failure=RIGID_DRAW_NOTIFICATION;
		if ( failure && change ) change->entity=key.entity;
	}
	if ( change ) change->flags|=failure;
	return failure==0;
}
uint32 RigidEntityChangedFields( const unsigned char *old, const unsigned char *now )
{
	uint32 fields=0;
	// Only executed after an actual key mismatch, never on the warm path.
	if ( memcmp(old+offsetof(ShadowRigidEntityKey_t,renderToWorld),now+offsetof(ShadowRigidEntityKey_t,renderToWorld),
		offsetof(ShadowRigidEntityKey_t,modulation)-offsetof(ShadowRigidEntityKey_t,renderToWorld)) ) fields|=1;
	if ( memcmp(old,now,sizeof(void *)) ||
		memcmp(old+offsetof(ShadowRigidEntityKey_t,entitySerial),now+offsetof(ShadowRigidEntityKey_t,entitySerial),4*sizeof(int)) ) fields|=4;
	if ( memcmp(old+offsetof(ShadowRigidEntityKey_t,modulation),now+offsetof(ShadowRigidEntityKey_t,modulation),3*sizeof(float)) ||
		memcmp(old+offsetof(ShadowRigidEntityKey_t,mode),now+offsetof(ShadowRigidEntityKey_t,mode),5*sizeof(int)) ||
		memcmp(old+offsetof(ShadowRigidEntityKey_t,color),now+offsetof(ShadowRigidEntityKey_t,color),sizeof(color32)) ) fields|=8;
	if ( memcmp(old+offsetof(ShadowRigidEntityKey_t,drawEntities),now+offsetof(ShadowRigidEntityKey_t,drawEntities),6*sizeof(int)) ) fields|=16;
	return fields;
}
bool RigidLayerMatches( const ShadowCache_t &cache, ShadowPage rigid, ShadowRigidChange_t &change )
{
	if ( !cache.rigidValid ) change.flags|=cache.rigidInvalidReason ? cache.rigidInvalidReason : RIGID_NO_LAYER;
	if ( cache.rigidTarget!=rigid ) change.flags|=RIGID_TARGET_CHANGED;
	if ( cache.staticGeneration!=cache.pendingStaticGeneration ) change.flags|=RIGID_CLEAN_CHANGED;
	if ( cache.slotGeneration!=cache.pendingSlotGeneration ) change.flags|=RIGID_SLOT_CHANGED;
	if ( memcmp(cache.matrix,cache.pendingMatrix,sizeof(cache.matrix)) ) change.flags|=RIGID_PROJECTION_CHANGED;
	if ( memcmp(cache.depth,cache.pendingDepth,sizeof(cache.depth)) ) change.flags|=RIGID_DEPTH_CHANGED;
	// A changing clean chart or rejected draw proof already requires the full
	// overlay; do not scan unchanged rigid keys merely to diagnose another reason.
	if ( change.flags & ~(RIGID_NO_LAYER|RIGID_TARGET_CHANGED) ) return false;
	int oldIndex=0, newIndex=0;
	for ( ;; )
	{
		while ( oldIndex<cache.dynamicCasters.Count() && !cache.dynamicCasters[oldIndex].layerRigid ) ++oldIndex;
		while ( newIndex<cache.pendingDynamicCasters.Count() && !cache.pendingDynamicCasters[newIndex].layerRigid ) ++newIndex;
		bool oldEnd=oldIndex==cache.dynamicCasters.Count(), newEnd=newIndex==cache.pendingDynamicCasters.Count();
		if ( oldEnd || newEnd )
		{
			if ( oldEnd!=newEnd )
			{
				change.flags|=RIGID_MEMBERSHIP_CHANGED;
				change.entity=oldEnd ? cache.pendingDynamicCasters[newIndex].entity : cache.dynamicCasters[oldIndex].entity;
			}
			return change.flags==0;
		}
		const ShadowChartCaster_t &old=cache.dynamicCasters[oldIndex++], &now=cache.pendingDynamicCasters[newIndex++];
		if ( ChartCasterCompare(&old,&now) || old.contentBytes!=now.contentBytes )
		{
			change.flags|=RIGID_MEMBERSHIP_CHANGED; change.entity=now.entity; return false;
		}
		if ( old.registrationRevision!=now.registrationRevision )
		{
			change.flags|=RIGID_REGISTRATION_CHANGED; change.entity=now.entity; return false;
		}
		const unsigned char *oldBytes=cache.content.Base()+old.contentFirst, *newBytes=cache.pendingContent.Base()+now.contentFirst;
		if ( memcmp(oldBytes,newBytes,now.contentBytes) )
		{
			if ( memcmp(oldBytes,newBytes,sizeof(ShadowRigidEntityKey_t)) )
			{
				change.flags|=RIGID_ENTITY_CHANGED; change.keyFields=RigidEntityChangedFields(oldBytes,newBytes);
			}
			if ( memcmp(oldBytes+sizeof(ShadowRigidEntityKey_t),newBytes+sizeof(ShadowRigidEntityKey_t),
				now.contentBytes-sizeof(ShadowRigidEntityKey_t)) ) change.flags|=RIGID_MATERIAL_CHANGED;
			change.entity=now.entity; return false;
		}
	}
}
void RecordRigidEvent( const CShadowViewData &data, int light, int face, int action, const ShadowRigidChange_t &change )
{
	ShadowRigidEvent_t event;
	event.kind=data.kind; event.light=light; event.face=face; event.action=action; event.change=change;
	g_FrameRigidEvents.AddToTail(event);
}
CShadowMapRopeFootprint *AcquireRopeFootprint( CUtlVector<CSmartPtr<CShadowMapRopeFootprint> > &pool, const float *matrix, int size )
{
	for ( int i=0;i<pool.Count();++i )
	{
		CShadowMapRopeFootprint *record=pool[i].GetObject();
		if ( record->CanReset() ) { record->Reset(matrix,size); return record; }
	}
	CShadowMapRopeFootprint *record=new CShadowMapRopeFootprint;
	pool[pool.AddToTail()]=record;
	record->Release(); // Transfer the initial reference to the sharing pool entry.
	record->Reset(matrix,size);
	return record;
}

// A clean tile is exclusively world, immutable props and fixed detail. Only translate it when the
// two orthographic projections agree in scale, orientation, depth and integer raster phase.
struct CascadeScroll_t
{
	int dx, dy;
	ShadowTileRect_t overlap;
};

bool PlanCascadeScroll( const ShadowCache_t &cache, const float *matrix, int side, CascadeScroll_t &scroll )
{
	for ( int i = 0; i < 16; ++i )
		if ( i != 3 && i != 7 && i != 11 && matrix[i] != cache.matrix[i] ) return false;
	// Changing the snapped XY center can perturb the dot product with travel by a few float ULPs.
	if ( fabsf( matrix[11] - cache.matrix[11] ) * cache.depth[1] > 0.01f ) return false;
	const float x = ( matrix[3] - cache.matrix[3] ) * ( 0.5f * side );
	const float y = ( cache.matrix[7] - matrix[7] ) * ( 0.5f * side );
	if ( !( fabsf( x ) < side && fabsf( y ) < side ) ) return false;
	// RoundFloatToInt truncates on Win64. A two-texel translation can arrive as ±1.99998.
	const int dx = int( roundf( x ) ), dy = int( roundf( y ) );
	if ( fabsf( x - dx ) > 0.125f || fabsf( y - dy ) > 0.125f || ( !dx && !dy ) ) return false;
	// Turns and teleports with little useful overlap are cheaper as a single new draw.
	if ( ( side - abs( dx ) ) * ( side - abs( dy ) ) < side * side / 2 ) return false;
	scroll.dx = dx;
	scroll.dy = dy;
	scroll.overlap = { MAX( dx, 0 ), MAX( dy, 0 ), side + MIN( dx, 0 ), side + MIN( dy, 0 ) };
	return true;
}

bool RenderCascadeStrip( CShadowViewData &data, const ShadowCache_t &cache, ShadowPage work, int x, int y,
	int side, const ShadowTileRect_t &rect, const DX12ShadowSkyClip *sky )
{
	// Crop the orthographic projection and viewport together. Depth and pixel centers are unchanged.
	// The engine's ortho frustum uses increasing light-space Y, but atlas rows run top to bottom.
	CViewSetup crop = cache.pendingView;
	const float texel = cache.pendingDepth[2];
	const float half = 0.5f * side;
	crop.width = crop.m_nUnscaledWidth = rect.x1 - rect.x0;
	crop.height = crop.m_nUnscaledHeight = rect.y1 - rect.y0;
	crop.m_flAspectRatio = float( crop.width ) / crop.height;
	VMatrix &projection = crop.m_matCustomProjMatrix;
	projection[0][0] *= float( side ) / crop.width;
	projection[1][1] *= float( side ) / crop.height;
	projection[0][3] = float( side - rect.x0 - rect.x1 ) / crop.width;
	projection[1][3] = float( rect.y0 + rect.y1 - side ) / crop.height;

	// Include a raster guard in both the BSP and block queries, not in the pixels we actually write.
	const int left = MAX( 0, rect.x0 - 2 ), right = MIN( side, rect.x1 + 2 );
	const int top = MAX( 0, rect.y0 - 2 ), bottom = MIN( side, rect.y1 + 2 );
	crop.m_OrthoLeft = ( left - half ) * texel;
	crop.m_OrthoRight = ( right - half ) * texel;
	crop.m_OrthoTop = ( half - bottom ) * texel;
	crop.m_OrthoBottom = ( half - top ) * texel;
	ShadowCasterVolume_t volume = cache.pendingVolume;
	volume.m_Planes[0].m_Dist += left * texel;
	volume.m_Planes[1].m_Dist += ( side - right ) * texel;
	volume.m_Planes[2].m_Dist += ( side - bottom ) * texel;
	volume.m_Planes[3].m_Dist += top * texel;
	const Vector &u = volume.m_Planes[0].m_Normal, &v = volume.m_Planes[2].m_Normal;
	const Vector &w = volume.m_Planes[4].m_Normal;
	volume.m_vecMins.Init( FLT_MAX, FLT_MAX, FLT_MAX );
	volume.m_vecMaxs.Init( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	for ( int k = 0; k < 8; ++k )
	{
		const Vector corner = crop.origin + u * ( k & 1 ? crop.m_OrthoRight : crop.m_OrthoLeft ) +
			v * ( k & 2 ? crop.m_OrthoBottom : crop.m_OrthoTop ) + w * ( k & 4 ? crop.zFar : crop.zNear );
		AddBounds( volume.m_vecMins, volume.m_vecMaxs, corner, corner );
	}
	const Vector slack( 0.02f, 0.02f, 0.02f );
	volume.m_vecMins -= slack;
	volume.m_vecMaxs += slack;
	AddReportVolume( data, -6, volume );
	return RenderDepth( data, work, x, y, side, crop, volume, true, true, true, false,
		DetailObjectSystem()->HasShadowCasters( volume, false ), false, SHADOWMAP_DYNAMIC_ALL, NULL, NULL, sky, &rect );
}

bool ScrollCascade( CShadowViewData &data, const ShadowCache_t &cache, ShadowPage clean, ShadowPage work,
	int x, int y, int side, const CascadeScroll_t &scroll, const DX12ShadowSkyClip *sky, ShadowRing_t &ring )
{
	VPROF_BUDGET( "ShadowMapsDX12::ScrollCascade", "Shadowmaps" );
	const ShadowTileRect_t &r = scroll.overlap;
	const bool toroidal = r_shadowmap_csm_ring.GetBool();
	const ShadowTileRect_t chart = { x, y, x + side, y + side };
	const int width = r.x1 - r.x0, height = r.y1 - r.y0;
	if ( toroidal )
	{
		ring.x = ( ring.x + side - scroll.dx ) % side;
		ring.y = ( ring.y + side - scroll.dy ) % side;
		CopyDepthRectTo( data, work, x + r.x0, y + r.y0, clean, x + r.x0 + ring.x, y + r.y0 + ring.y,
			width, height, &chart );
	}
	else
	{
		Assert( !ring.Active() );
		CopyDepthRectTo( data, work, x + r.x0, y + r.y0, clean, x + r.x0 - scroll.dx, y + r.y0 - scroll.dy,
			width, height );
	}
	ShadowRestoreBatch_t exposed;
	if ( scroll.dx )
	{
		const ShadowTileRect_t vertical = { r.x0 ? 0 : r.x1, 0, r.x0 ? r.x0 : side, side };
		if ( !RenderCascadeStrip( data, cache, work, x, y, side, vertical, sky ) ) return false;
		if ( toroidal ) exposed.Wrapped( vertical, side, ring );
	}
	if ( scroll.dy )
	{
		const ShadowTileRect_t horizontal = { r.x0, r.y0 ? 0 : r.y1, r.x1, r.y0 ? r.y0 : side };
		if ( !RenderCascadeStrip( data, cache, work, x, y, side, horizontal, sky ) ) return false;
		if ( toroidal ) exposed.Wrapped( horizontal, side, ring );
	}
	if ( ShadowWorkFailed() ) return false;
	// Rasterize once in logical space (including sky clipping). Publish only the exposed pixels
	// at their physical addresses before any moving caster touches work.
	if ( toroidal )
	{
		Assert( exposed.pixels + width * height == side * side );
		CopyDepthRectTo( data, clean, x, y, work, x + ( side - ring.x ) % side, y + ( side - ring.y ) % side,
			side, side, &chart, &exposed );
		data.stats.ringSavedPixels += uint64( width ) * height;
	}
	else
		CopyDepthRect( data, clean, work, x, y, side );
	++data.stats.cascadeScroll;
	data.stats.cascadeReusePixels += uint64( r.x1 - r.x0 ) * ( r.y1 - r.y0 );
	return !ShadowWorkFailed();
}

bool RenderChart( CShadowViewData &data, ShadowCache_t &cache, ShadowPage clean, ShadowPage work,
	int x, int y, int size, ShadowPage *rigid, int rigidWidth, int rigidHeight, const char *rigidName,
	int chartLight = -5, int chartFace = 0, const CascadeScroll_t *scroll = nullptr, CascadeStorage_t *storage = nullptr )
{
	VPROF_BUDGET( "ShadowMapsDX12::RenderChart", "Shadowmaps" );
	if ( !cache.pending || cache.pendingReady ) return true;
	bool baseRebuilt=!cache.pendingClean;
	ShadowRing_t ring = storage && cache.pendingClean ? storage->ring : ShadowRing_t();
	const ShadowTileRect_t chart = { x, y, x + size, y + size };
	// Every caster pass of a sun chart (clean, rigid, overlay) is clipped by the same sky map.
	DX12ShadowSkyClip skyClip, *sunSkyClip=NULL;
	if ( chartLight<0 && BuildSunSkyClip(data,cache,chartLight,skyClip) ) sunSkyClip=&skyClip;
	if ( ShadowWorkFailed() ) return false;
	// Required work is synchronous; no throttling or deferred visible updates.
	if ( scroll )
	{
		Assert( !cache.pendingClean && clean != work );
		cache.rigidValid = false;
		ring = storage->ring;
		if ( !ScrollCascade( data, cache, clean, work, x, y, size, *scroll, sunSkyClip, ring ) ) return false;
		cache.pendingClean = true;
	}
	else if ( !cache.pendingClean )
	{
		VPROF_BUDGET( "ShadowMapsDX12::RenderChart.CleanDepth", "Shadowmaps" );
		if ( chartLight >= -4 && chartLight < 0 ) ++data.stats.cascadeFull;
		cache.rigidValid=false;
		// Moving casters belong to the work overlay, never to its reusable clean source.
		if ( !RenderDepth(data,clean,x,y,size,cache.pendingView,cache.pendingVolume,true,true,true,false,
			DetailObjectSystem()->HasShadowCasters(cache.pendingVolume,false),false,SHADOWMAP_DYNAMIC_ALL,NULL,NULL,sunSkyClip) ) return false;
		cache.pendingClean=true;
	}
	ShadowPage source=clean;
	ShadowMapDynamicLayer_t overlayLayer=SHADOWMAP_DYNAMIC_RECEIVED;
	bool overlayDynamic=cache.pendingDynamic;
	ShadowPage rigidTarget=rigid ? *rigid : nullptr;
	cache.pendingRigidTarget=rigidTarget;
	ShadowRigidChange_t change;
	bool inputsUnchanged = rigid && !scroll && PendingRigidInputsUnchanged( cache, &change );
	bool matches=inputsUnchanged && rigidTarget && RigidLayerMatches(cache,rigidTarget,change);
	// Do not build an extra layer for a currently changing chart. The normal
	// complete overlay commits current keys while stable peers qualify for the
	// intermediate. All changing inputs still draw in the current overlay.
	uint32 warmingFlags=RIGID_NO_LAYER|RIGID_TARGET_CHANGED;
	if ( !cache.rigidValid ) warmingFlags|=RIGID_MEMBERSHIP_CHANGED;
	bool stableInputs=cache.valid && !(change.flags & ~warmingFlags);
	if ( inputsUnchanged && cache.pendingRigidCasters && (matches || stableInputs) )
	{
		if ( !matches )
		{
			VPROF_BUDGET( "ShadowMapsDX12::RenderChart.RigidDepth", "Shadowmaps" );
			if ( !rigidTarget )
			{
				*rigid=CreateShadowDepthPage(rigidName,rigidWidth,rigidHeight);
				rigidTarget=*rigid;
				if ( !rigidTarget ) return Fail(SHADOWMAP_ERR_RESIDENCY);
			}
			baseRebuilt=true;
			CopyDepthRectTo( data, rigidTarget, x, y, clean, x + ring.x, y + ring.y, size, size,
				ring.Active() ? &chart : nullptr );
			if ( ShadowWorkFailed() ) return false;
			if ( cache.pendingRigidCasters && !RenderDepth(data,rigidTarget,x,y,size,cache.pendingView,cache.pendingVolume,
				false,false,false,true,false,false,SHADOWMAP_DYNAMIC_RIGID,NULL,NULL,sunSkyClip) ) return false;
			++data.stats.rigidLayerRebuilds;
			++g_FrameRigidLayerRebuilds;
			RecordRigidEvent(data,chartLight,chartFace,0,change);
		}
		// Private PSOs force D32 <=/write, fixed bias, no color or stencil:
		// min(clean,rigid,uncertain) is identical to the original draw union.
		// The persistent intermediate is clean + certified rigid casters only.
		// Receiver packets never sample it; their independently protected work
		// chart is restored before the ordinary dynamic/detail overlay.
		source=rigidTarget; overlayLayer=SHADOWMAP_DYNAMIC_OVERLAY;
		overlayDynamic=cache.pendingOverlayCasters;
		cache.pendingRigidTarget=rigidTarget; cache.pendingRigidReady=true;
	}
	else if ( rigid )
	{
		if ( !cache.pendingRigidCasters ) change.flags|=RIGID_NO_CASTERS;
		++data.stats.rigidLayerBypasses;
		RecordRigidEvent(data,chartLight,chartFace,1,change);
	}
	// Work outside the previous overlay is already identical to this unchanged
	// clean/rigid base. Restore ONLY old pixels, then draw the whole new overlay.
	const bool ropePending=cache.ropeFootprint.GetObject() && !cache.ropeFootprint->IsComplete();
	ShadowTileRect_t previous={0,0,size,size};
	ShadowMapDepthMask_t mask = {};
	if ( storage ) mask = storage->mask;
	if ( cache.footprintKnown ) previous=cache.footprint;
	uint32 previousReasons=cache.footprintReasons;
	bool ropeCovered=!ropePending;
	if ( cache.footprintKnown && cache.ropeFootprint.GetObject() && !ropePending )
	{
		const ShadowMapDepthFootprint_t &rope=cache.ropeFootprint->GetFootprint();
		previous.x0=MIN(previous.x0,rope.x0); previous.y0=MIN(previous.y0,rope.y0);
		previous.x1=MAX(previous.x1,rope.x1); previous.y1=MAX(previous.y1,rope.y1);
		previousReasons|=rope.reasons;
		if ( storage ) mask.Include( size, rope.x0, rope.y0, rope.x1, rope.y1 );
	}
	else if ( ropePending )
	{
		int rx0,ry0,rx1,ry1; bool ropeFull; uint32 ropeReasons=0;
		if ( cache.ropeFootprint->CopyConservative(rx0,ry0,rx1,ry1,ropeFull,ropeReasons) )
		{
			previous.x0=MIN(previous.x0,rx0); previous.y0=MIN(previous.y0,ry0);
			previous.x1=MAX(previous.x1,rx1); previous.y1=MAX(previous.y1,ry1);
			previousReasons|=ropeReasons|SHADOWMAP_FOOTPRINT_QUEUED_ROPE|(ropeFull?SHADOWMAP_FOOTPRINT_QUEUED_ROPE:0);
			ropeCovered=true;
			if ( storage ) mask.Include( size, rx0, ry0, rx1, ry1 );
		}
		else previousReasons|=SHADOWMAP_FOOTPRINT_ROPE|SHADOWMAP_FOOTPRINT_QUEUED_ROPE;
	}
	const bool unknownPrev=!cache.valid || !cache.footprintKnown || !ropeCovered;
	const bool changedMatrix=memcmp(cache.matrix,cache.pendingMatrix,sizeof(cache.matrix))!=0;
	const bool changedDepth=memcmp(cache.depth,cache.pendingDepth,sizeof(cache.depth))!=0;
	const bool changedSlot=cache.slotGeneration!=cache.pendingSlotGeneration || (cache.footprintKnown &&
		(cache.footprintChart.x0!=x || cache.footprintChart.y0!=y || cache.footprintChart.x1!=x+size || cache.footprintChart.y1!=y+size));
	const bool changedTarget=cache.footprintWorkTarget!=work, changedSource=cache.footprintSource!=source;
	const bool rebuilt=baseRebuilt || cache.staticGeneration!=cache.pendingStaticGeneration;
	const bool partial=!(unknownPrev || rebuilt || changedMatrix || changedDepth || changedSlot || changedTarget || changedSource);
	ShadowTileRect_t restore={0,0,size,size};
	if ( partial ) restore=previous;
	const int width=restore.x1-restore.x0, height=restore.y1-restore.y0;
	Assert(source!=work || (!overlayDynamic && !cache.pendingBillboards));
	if ( !scroll && width > 0 && height > 0 && source != work )
	{
		const ShadowRing_t offset = source == clean ? ring : ShadowRing_t();
		const ShadowTileRect_t *wrap = offset.Active() ? &chart : nullptr;
		const int area = width * height;
		ShadowRestoreBatch_t batch;
		if ( partial && storage && r_shadowmap_sparse_restore.GetBool() && area >= 65536 )
			batch.Dirty( mask, size, restore );
		const bool sparse = batch.count && batch.pixels < area - area / 16;
		if ( sparse )
		{
			CopyDepthRectTo( data, work, x, y, source, x + offset.x, y + offset.y, size, size, wrap, &batch );
			data.stats.sparseSavedPixels += area - batch.pixels;
		}
		else
			CopyDepthRectTo( data, work, x + restore.x0, y + restore.y0, source,
				x + restore.x0 + offset.x, y + restore.y0 + offset.y, width, height, wrap );
		data.stats.footprintRestorePixels += sparse ? batch.pixels : area;
		if ( !sparse && width == size && height == size )
		{
			++data.stats.fullRestores;
			ShadowFullRestoreReasons_t &r=data.stats.fullRestoreReasons;
			r.unknownPrev+=unknownPrev; r.rebuild+=rebuilt; r.matrix+=changedMatrix; r.depth+=changedDepth;
			r.slot+=changedSlot; r.target+=changedTarget; r.source+=changedSource; r.cow+=cache.footprintCowInvalidated;
			const uint32 why=previousReasons;
			r.rope+=(why&SHADOWMAP_FOOTPRINT_ROPE)!=0; r.customDraw+=(why&SHADOWMAP_FOOTPRINT_CUSTOM_DRAW)!=0;
			r.nonfinite+=(why&SHADOWMAP_FOOTPRINT_NONFINITE)!=0; r.wNonPositive+=(why&SHADOWMAP_FOOTPRINT_W_NONPOSITIVE)!=0;
			r.invalidBounds+=(why&SHADOWMAP_FOOTPRINT_INVALID_BOUNDS)!=0; r.unknownGeometry+=(why&SHADOWMAP_FOOTPRINT_UNKNOWN)!=0;
			r.queuedRope+=(why&SHADOWMAP_FOOTPRINT_QUEUED_ROPE)!=0;
			r.boundsCoverChart+=partial && !why;
		}
	}
	if ( ShadowWorkFailed() ) return false;
	ShadowMapDepthFootprint_t footprint;
	footprint.Reset(cache.pendingMatrix,size);
	if ( overlayDynamic ) cache.pendingRopeFootprint=AcquireRopeFootprint(cache.ropeFootprintPool,cache.pendingMatrix,size);
	if ( storage )
	{
		mask = {};
		footprint.mask = &mask;
	}
	if ( overlayDynamic || cache.pendingBillboards )
	{
		VPROF_BUDGET( "ShadowMapsDX12::RenderChart.OverlayDepth", "Shadowmaps" );
		if ( !RenderDepth(data,work,x,y,size,cache.pendingView,cache.pendingVolume,false,false,false,
			overlayDynamic,cache.pendingBillboards,true,overlayLayer,&footprint,cache.pendingRopeFootprint.GetObject(),sunSkyClip) ) return false;
	}
	if ( ShadowWorkFailed() ) return false;
	if ( storage )
	{
		storage->ring = ring;
		storage->mask = mask;
	}
	cache.pendingFootprint.x0=footprint.x0; cache.pendingFootprint.y0=footprint.y0;
	cache.pendingFootprint.x1=footprint.x1; cache.pendingFootprint.y1=footprint.y1;
	cache.pendingFootprintReasons=footprint.reasons;
	cache.pendingFootprintChart.x0=x; cache.pendingFootprintChart.y0=y;
	cache.pendingFootprintChart.x1=x+size; cache.pendingFootprintChart.y1=y+size;
	cache.pendingFootprintWorkTarget=work; cache.pendingFootprintSource=source;
	cache.pendingReady=true; return true;
}

void CommitChart( CShadowViewData &data, ShadowCache_t &cache, int chartLight = -5, int chartFace = 0 )
{
	Assert(cache.pending && cache.pendingReady);
	memcpy(cache.matrix,cache.pendingMatrix,sizeof(cache.matrix)); memcpy(cache.depth,cache.pendingDepth,sizeof(cache.depth));
	cache.view=cache.pendingView;
	cache.staticGeneration=cache.pendingStaticGeneration; cache.slotGeneration=cache.pendingSlotGeneration; cache.skyRegion=cache.pendingSkyRegion;
	cache.hadDynamic=cache.pendingDynamic; cache.detailGeneration=cache.pendingDetailGeneration;
	cache.dirty=cache.pendingNotifications!=cache.notifications;
	cache.committedNotifications=cache.pendingNotifications;
	cache.valid=true; cache.pending=false;
	cache.footprint=cache.pendingFootprint; cache.footprintChart=cache.pendingFootprintChart;
	cache.footprintWorkTarget=cache.pendingFootprintWorkTarget; cache.footprintSource=cache.pendingFootprintSource;
	cache.footprintKnown=cache.footprintWorkTarget!=0;
	cache.footprintReasons=cache.pendingFootprintReasons;
	cache.ropeFootprint=cache.pendingRopeFootprint;
	cache.pendingRopeFootprint=NULL;
	if ( cache.footprintKnown ) cache.footprintCowInvalidated=false;
	if ( cache.pendingWorkTarget )
	{
		cache.rigidTarget=cache.pendingRigidTarget;
		ShadowRigidChange_t change;
		bool unchanged=PendingRigidInputsUnchanged(cache,&change);
		cache.rigidValid=cache.pendingRigidReady && unchanged;
		cache.rigidInvalidReason=unchanged ? 0 : change.flags;
		if ( cache.pendingRigidTarget && !unchanged )
		{
			if ( cache.pendingRigidReady ) ++data.stats.invalidRigidLayers;
			RecordRigidEvent(data,chartLight,chartFace,2,change);
		}
		cache.workTarget=cache.pendingWorkTarget;
		cache.registrationGeneration=cache.pendingRegistrationGeneration;
		cache.committedFrame=cache.dirty ? -1 : gpGlobals->framecount;
		cache.reusableContent=!cache.dirty && cache.pendingContentGeneration==g_CasterContentGeneration &&
			cache.pendingRegistrationGeneration==g_CasterRegistrationGeneration && cache.pendingStaticGeneration==g_StaticGeneration;
		cache.hadBillboards=cache.pendingBillboards;
		cache.detail=cache.pendingDetail;
		cache.dynamicCasters.Swap(cache.pendingDynamicCasters);
		cache.content.Swap(cache.pendingContent);
	}
}

// Static cube shadows publish only once all their faces are present. Keep old charts until either a receiver needs
// the space or a replacement can actually render; planning a chart must not discard its history.
uint32 VolumetricLightFlags( const LocalLight_t &local );
void ReleaseStaticChart( LocalLight_t &local, int face )
{
	StaticChart_t &chart=local.staticChart[face];
	if ( chart.cell>=0 ) FreeStaticCell(chart.level,chart.cell);
	chart.cell=-1; chart.size=0; chart.valid=false; chart.dirty=true;
}
int StaticJobCompare( const StaticChartJob_t *a, const StaticChartJob_t *b )
{
	if ( a->kind != b->kind ) return a->kind - b->kind;
	if ( a->kind == STATIC_UPDATE && a->cold != b->cold ) return a->cold ? -1 : 1;
	if ( ( a->kind == STATIC_UPDATE || a->kind == STATIC_PREFETCH ) && ( a->missing == 0 ) != ( b->missing == 0 ) )
		return a->missing == 0 ? -1 : 1;
	if ( a->kind == STATIC_REFINE && a->samples != b->samples ) return a->samples - b->samples;
	if ( a->importance != b->importance )
		return ( a->importance > b->importance ) == ( a->kind != STATIC_SHRINK ) ? -1 : 1;
	if ( a->distanceSquared != b->distanceSquared ) return a->distanceSquared < b->distanceSquared ? -1 : 1;
	if ( a->lightId != b->lightId ) return a->lightId < b->lightId ? -1 : 1;
	if ( a->owner != b->owner ) return a->owner < b->owner ? -1 : 1;
	return a->face - b->face;
}

int StaticVictimCompare( const StaticAtlasVictim_t *a, const StaticAtlasVictim_t *b )
{
	if ( a->lastReceiver != b->lastReceiver ) return a->lastReceiver < b->lastReceiver ? -1 : 1;
	if ( a->lastWanted != b->lastWanted ) return a->lastWanted < b->lastWanted ? -1 : 1;
	if ( a->lightId != b->lightId ) return a->lightId < b->lightId ? -1 : 1;
	return a->owner < b->owner ? -1 : a->owner > b->owner ? 1 : 0;
}
bool CreateStaticAtlasTarget()
{
	if ( g_StaticAtlas.target ) return !g_TemporalCharts || ( g_StaticSample && g_StaticResolve );
	// Created on the first shadowed view of a map; the startup allocation phase is closed by then.
	materials->ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly();
	materials->BeginRenderTargetAllocation();
	const int side = g_ShadowRes.page;
	const int local = g_ShadowRes.local;
	if ( g_TemporalCharts )
	{
		g_StaticAtlas.target = g_PassMaterials->CreateRenderTarget( { "shadow_static_history", side, side,
			RT_SIZE_LITERAL, IMAGE_FORMAT_RGBA16161616, MATERIAL_RT_DEPTH_NONE, 0, 0 } );
		g_StaticResolve = g_PassMaterials->CreateRenderTarget( { "shadow_static_resolve", local, local,
			RT_SIZE_LITERAL, IMAGE_FORMAT_RGBA16161616, MATERIAL_RT_DEPTH_NONE, 0, 0 } );
		g_StaticSample = g_PassMaterials->CreateRenderTarget( { "shadow_static_sample", local, local,
			RT_SIZE_LITERAL, IMAGE_FORMAT_R32F, MATERIAL_RT_DEPTH_ONLY, 0,
			0, RenderTargetDescDX12::ClearDepthZero } );
		if ( g_StaticResolve ) g_StaticResolve->AddRef();
		if ( g_StaticSample ) g_StaticSample->AddRef();
	}
	else
		g_StaticAtlas.target = g_PassMaterials->CreateRenderTarget( { "shadow_static_atlas", side, side,
			RT_SIZE_LITERAL, IMAGE_FORMAT_R32F, MATERIAL_RT_DEPTH_ONLY, 0,
			0, RenderTargetDescDX12::ClearDepthZero } );
	if ( g_StaticAtlas.target ) g_StaticAtlas.target->AddRef();
	if ( !g_TemporalCharts && g_StaticAtlas.target )
	{
		g_StaticBaseDepth = g_PassMaterials->CreateRenderTarget( { "shadow_static_base",
			kStaticChartsPerFrame * g_ShadowRes.local, g_ShadowRes.local, RT_SIZE_LITERAL, IMAGE_FORMAT_R32F,
			MATERIAL_RT_DEPTH_ONLY, 0, 0, RenderTargetDescDX12::ClearDepthZero } );
		if ( g_StaticBaseDepth )
			g_StaticBaseDepth->AddRef();
	}
	materials->EndRenderTargetAllocation();
	materials->FinishRenderTargetAllocation();
	return g_StaticAtlas.target && ( !g_TemporalCharts || ( g_StaticSample && g_StaticResolve ) );
}

// A stratified 4x4 cycle. Jitter only the raster projection: culling and receiving use the stable chart.
// Perspective clip.w is -view.z, so pixel offsets multiply the third column instead of the translation.
void JitterLocalChart( CViewSetup &setup, int sample, int size )
{
	// Each prefix of four visits every quadrant and a different quartile of the alpha distribution.
	static const int order[kChartSamples] = { 6, 4, 15, 13, 8, 10, 3, 1, 11, 9, 0, 2, 12, 14, 5, 7 };
	const int tap = order[sample];
	setup.m_matCustomProjMatrix[0][2] -= ( tap % 4 - 1.5f ) * 0.5f / size;
	setup.m_matCustomProjMatrix[1][2] += ( tap / 4 - 1.5f ) * 0.5f / size;
}

void ResolveStaticChart( CShadowViewData &data, const StaticChart_t &chart, float tanHalfFov )
{
	CMatRenderContextPtr context( materials );
	PIXEVENT( context, "Local shadow history" );
	data.Lease( g_StaticResolve );
	context->PushRenderTargetAndViewport( g_StaticResolve, nullptr, 0, 0, chart.size, chart.size );
	g_HistoryClean->SetTextureValue( g_StaticSample );
	g_HistoryPrevious->SetTextureValue( g_StaticAtlas.target );
	g_HistoryChart->SetVecValue( float( chart.x ), float( chart.y ), float( chart.samples ),
		8.f * tanHalfFov / chart.size );
	DrawShadowTriangle( context, g_ShadowHistory );
	Rect_t src = { 0, 0, chart.size, chart.size }, dst = { chart.x, chart.y, chart.size, chart.size };
	context->CopyRenderTargetToTextureEx( g_StaticAtlas.target, 0, &src, &dst );
	context->PopRenderTargetAndViewport();
}

// One chart's static layer: world, static props, the certified rigid (unanimated) casters and fixed detail.
bool RenderStaticChart( CShadowViewData &data, int owner, int face, int slot )
{
	LocalLight_t &local=LightByOwner(owner);
	StaticChart_t &chart=local.staticChart[face];
	if ( chart.cell<0 ) return true;
	if ( !CreateStaticAtlasTarget() ) return Fail(SHADOWMAP_ERR_RESIDENCY);
	float nearDepth,farDepth,nominalTan;
	if ( !LocalShadowRange(local,data.localShadowNear,nearDepth,farDepth,nominalTan) ) return true;
	VMatrix clip; CViewSetup lightView; ShadowCasterVolume_t volume; float tanRendered;
	if ( !LocalFaceProjection(local,face,chart.size,chart.size-2*DX12_SHADOW_GUARD_TEXELS,nearDepth,farDepth,
		clip,tanRendered,lightView,volume) ) return true;
	AddReportVolume(data,(int)local.selected.lightId,volume);
	data.cleanLight=&local.influence;
	data.cleanLightOrigin=local.world.origin;
	data.cullCasters=false;
	data.drawCandidateFirst=-1; data.drawCandidateCount=0;
	CollectLocalFaceCasters(data,volume);
	for ( int c : data.dynamicFaceDrawOrder )
		data.casters[c].rigid = data.proofs->keys[c].certified;
	data.Lease( g_StaticAtlas.target );
	ShadowPage target = g_TemporalCharts ? g_StaticSample : g_StaticAtlas.target;
	const int x = g_TemporalCharts ? 0 : chart.x, y = g_TemporalCharts ? 0 : chart.y;
	if ( g_TemporalCharts )
	{
		if ( !StaticChartSamplable( local, face, nearDepth, farDepth ) ||
			memcmp( chart.matrix, &clip[0][0], sizeof( chart.matrix ) ) )
			chart.samples = 0;
		JitterLocalChart( lightView, chart.samples, chart.size );
	}
	// Only cache a refresh. Cold placements, budget overflow at prime time and larger charts draw directly.
	// A version identifies the previous commit of this exact face. A placement change clears chart.valid.
	const bool refresh = slot < kStaticChartsPerFrame && g_StaticBaseDepth && chart.size <= g_ShadowRes.local &&
		owner < g_Locals.Count() && chart.valid && chart.staticGeneration == g_StaticGeneration &&
		chart.mapGeneration == g_MapGeneration && chart.registrationGeneration == g_StaticLayerGeneration &&
		chart.nearDepth == nearDepth && chart.farDepth == farDepth &&
		!memcmp( chart.matrix, &clip[0][0], sizeof( chart.matrix ) );
	const int baseX = slot * g_ShadowRes.local;
	if ( refresh && g_StaticBases[slot].owner == owner && g_StaticBases[slot].face == face &&
		g_StaticBases[slot].version == chart.version )
	{
		CopyDepthRectTo( data, g_StaticAtlas.target, chart.x, chart.y, g_StaticBaseDepth, baseX, 0,
			chart.size, chart.size );
	}
	else
	{
		const bool fixedDetail = DetailObjectSystem()->HasShadowCasters( volume, false );
		if ( !RenderDepth( data, target, x, y, chart.size, lightView, volume, true, true, true,
			false, fixedDetail ) )
			return false;
		if ( refresh )
			CopyDepthRectTo( data, g_StaticBaseDepth, baseX, 0, g_StaticAtlas.target, chart.x, chart.y,
				chart.size, chart.size );
	}
	if ( !RenderDepth(data,target,x,y,chart.size,lightView,volume,false,false,false,true,
		false,false,SHADOWMAP_DYNAMIC_RIGID,NULL,NULL,NULL) ) return false;
	if ( g_TemporalCharts )
	{
		ResolveStaticChart( data, chart, tanRendered );
		++chart.samples;
	}
	memcpy(chart.matrix,&clip[0][0],sizeof(chart.matrix));
	chart.nearDepth=nearDepth; chart.farDepth=farDepth;
	chart.planeToTexel=float(chart.size-2*DX12_SHADOW_GUARD_TEXELS)/(2*nominalTan);
	chart.view=lightView; chart.volume=volume;
	chart.valid=true; chart.dirty=false; chart.mapGeneration=g_MapGeneration;
	chart.staticGeneration=g_StaticGeneration; chart.registrationGeneration=g_StaticLayerGeneration;
	// A separated work tile never reads the static history. Only a new chart, not each refinement,
	// invalidates its cache key.
	if ( chart.samples <= 1 && !++chart.version ) ++chart.version;
	if ( refresh )
		g_StaticBases[slot] = { owner, face, chart.version };
	++data.stats.staticChartRenders; ++g_StaticRendersTotal;
	return true;
}

void PlaceStaticChart( StaticChart_t &chart, int level, int cell )
{
	chart.cell = cell;
	chart.level = level;
	const int stride = StaticSlotSize( level );
	chart.size = MIN( stride, g_ShadowRes.local );
	chart.x = ( cell % g_StaticAtlas.cellsX[level] ) * stride;
	chart.y = ( cell / g_StaticAtlas.cellsX[level] ) * stride;
	chart.valid = false;
	chart.dirty = true;
	chart.samples = 0;
}

uint64 StaticFreeTexels()
{
	return uint64( g_ShadowRes.page ) * g_ShadowRes.page - g_StaticAtlas.texels;
}

bool StaticNeedsRoom()
{
	return g_StaticMissingTexels > StaticFreeTexels() + g_StaticEvictableTexels;
}

bool PlanStaticCharts( CShadowViewData &data )
{
	VPROF_BUDGET( "ShadowMapsDX12::PlanStaticCharts", "Shadowmaps" );
	g_StaticJobs.RemoveAll();
	g_StaticVictims.RemoveAll();
	g_StaticMissingTexels = g_StaticEvictableTexels = 0;
	data.stats.staticInvalidations = g_FrameStaticInvalidations;
	g_FrameStaticInvalidations = 0;
	const int frame = gpGlobals->framecount;
	for ( int owner : data.relevant )
	{
		LocalLight_t &local = LightByOwner( owner );
		local.staticReceiverFrame = frame;
		local.staticReceiverView = data.packet.viewGeneration;
	}

	const int ownerCount = g_Locals.Count() + g_Dynamic.Count();
	const uint64 minTexels = StaticSlotTexels( kStaticLevels - 1 );
	for ( int i = 0; i < ownerCount; ++i )
	{
		const int owner = i < g_Locals.Count() ? i : ( i - g_Locals.Count() ) | kDynamicOwnerBit;
		LocalLight_t &local = LightByOwner( owner );
		const bool receiver = local.staticReceiverView == data.packet.viewGeneration;
		if ( local.staticWanted ) local.staticWantedFrame = frame;
		const bool expired = !receiver && frame - local.staticWantedFrame > kStaticIdleFrames;
		int missing = 0;
		bool cold = false, previouslyRendered = false;
		uint64 residentTexels = 0;
		for ( int f = 0; f < local.faceCount; ++f )
		{
			StaticChart_t &chart = local.staticChart[f];
			if ( chart.cell >= 0 && ( expired || !local.castShadow ) )
			{
				ReleaseStaticChart( local, f );
				++data.stats.staticExpired;
			}
			if ( chart.cell < 0 ) ++missing;
			else residentTexels += StaticSlotTexels( chart.level );
			cold |= !chart.valid;
			previouslyRendered |= chart.version != 0;
		}
		if ( !receiver && residentTexels )
		{
			g_StaticVictims.AddToTail( { owner, local.staticReceiverFrame, local.staticWantedFrame,
				local.selected.lightId } );
			g_StaticEvictableTexels += residentTexels;
		}
		if ( !local.staticWanted ) continue;

		const float distance = local.selectionAimValid ?
			MIN( local.staticDistanceSquared, ( local.selectionAim - data.receiver.origin ).LengthSqr() ) :
			local.staticDistanceSquared;
		const StaticChartJob_t job = { receiver ? STATIC_UPDATE : STATIC_PREFETCH, owner, -1, missing, 0, 0, cold,
			local.selected.lightId, local.staticImportance, distance };
		if ( !receiver )
		{
			// Prime a new light in spare space, but never evict for it or prefetch a light reclaimed under pressure.
			if ( cold && ( !missing || !previouslyRendered ) ) g_StaticJobs.AddToTail( job );
			continue;
		}

		float nearDepth, farDepth, nominalTan;
		if ( !LocalShadowRange( local, data.localShadowNear, nearDepth, farDepth, nominalTan ) ) continue;
		bool update = false;
		for ( int f = 0; f < local.faceCount; ++f )
			update |= !StaticChartSamplable( local, f, nearDepth, farDepth );
		if ( update )
		{
			g_StaticMissingTexels += missing * minTexels;
			g_StaticJobs.AddToTail( job );
			continue;
		}
		for ( int f = 0; f < local.faceCount; ++f )
		{
			const StaticChart_t &chart = local.staticChart[f];
			StaticChartJob_t faceJob = job;
			faceJob.face = f;
			faceJob.level = chart.level;
			if ( chart.level < local.staticWantedLevel )
			{
				// Keep the larger shadow unless another receiver cannot get a slot. In that case use the size
				// already requested by the projection/detail policy, and only change it in the draw budget.
				faceJob.kind = STATIC_SHRINK;
				g_StaticJobs.AddToTail( faceJob );
			}
			if ( chart.level > local.staticWantedLevel && StaticFreeSlotsAt( local.staticWantedLevel ) )
			{
				faceJob.kind = STATIC_UPGRADE;
				g_StaticJobs.AddToTail( faceJob );
			}
			if ( g_TemporalCharts && chart.samples < kChartSamples )
			{
				faceJob.kind = STATIC_REFINE;
				faceJob.samples = chart.samples;
				g_StaticJobs.AddToTail( faceJob );
			}
		}
	}

	// Do not wake the caster path every frame just to rediscover that the same atlas is full.
	const uint64 available = StaticFreeTexels() + g_StaticEvictableTexels;
	for ( const StaticChartJob_t &job : g_StaticJobs )
	{
		switch ( job.kind )
		{
		case STATIC_UPDATE: if ( job.missing * minTexels <= available ) return true; break;
		case STATIC_SHRINK: if ( StaticNeedsRoom() ) return true; break;
		case STATIC_REFINE: return true;
		case STATIC_UPGRADE: if ( !g_StaticMissingTexels ) return true; break;
		case STATIC_PREFETCH:
			if ( !g_StaticMissingTexels && job.missing <= StaticFreeSlotsAt( LightByOwner( job.owner ).staticWantedLevel ) )
				return true;
			break;
		}
	}
	return false;
}

bool AdmitStaticLight( CShadowViewData &data, LocalLight_t &local, bool prefetch, int &nextVictim )
{
	int missing = 0;
	for ( int f = 0; f < local.faceCount; ++f ) missing += local.staticChart[f].cell < 0;
	if ( !missing ) return true;

	const uint64 minTexels = StaticSlotTexels( kStaticLevels - 1 );
	const uint64 needed = missing * minTexels;
	if ( prefetch )
	{
		if ( missing > StaticFreeSlotsAt( local.staticWantedLevel ) ) return false;
	}
	else
	{
		if ( needed > StaticFreeTexels() + g_StaticEvictableTexels ) return false;
		if ( needed > StaticFreeTexels() && nextVictim == 0 ) g_StaticVictims.Sort( StaticVictimCompare );
		while ( needed > StaticFreeTexels() )
		{
			LocalLight_t &victim = LightByOwner( g_StaticVictims[nextVictim++].owner );
			for ( int f = 0; f < victim.faceCount; ++f )
			{
				const StaticChart_t &chart = victim.staticChart[f];
				if ( chart.cell < 0 ) continue;
				g_StaticEvictableTexels -= StaticSlotTexels( chart.level );
				ReleaseStaticChart( victim, f );
				++data.stats.staticEvicted;
			}
		}
		g_StaticMissingTexels -= needed;
	}
	// Reserve the whole cube before starting one face. Each allocation leaves at least one of the existing
	// minimum cells per remaining face, so a partial cube cannot strand space with no way to publish.
	for ( int f = 0; f < local.faceCount; ++f )
	{
		StaticChart_t &chart = local.staticChart[f];
		if ( chart.cell >= 0 ) continue;
		const uint64 available = StaticFreeTexels() - ( --missing ) * minTexels;
		int level = local.staticWantedLevel, cell = -1;
		while ( level < kStaticLevels && ( StaticSlotTexels( level ) > available || !AllocateStaticSlot( level, cell ) ) )
			++level;
		Assert( cell >= 0 );
		PlaceStaticChart( chart, level, cell );
	}
	return true;
}

bool RenderStaticCharts( CShadowViewData &data, bool prime )
{
	VPROF_BUDGET( "ShadowMapsDX12::RenderStaticCharts", "Shadowmaps" );
	g_StaticJobs.Sort( StaticJobCompare );
	const int budget = prime ? kStaticPrimeCharts : kStaticChartsPerFrame;
	int rendered = 0, nextVictim = 0;
	for ( const StaticChartJob_t &job : g_StaticJobs )
	{
		LocalLight_t &local = LightByOwner( job.owner );
		if ( job.kind == STATIC_UPDATE || job.kind == STATIC_PREFETCH )
		{
			const bool prefetch = job.kind == STATIC_PREFETCH;
			if ( prefetch && g_StaticMissingTexels ) continue;
			float nearDepth, farDepth, nominalTan;
			if ( !LocalShadowRange( local, data.localShadowNear, nearDepth, farDepth, nominalTan ) ||
				!AdmitStaticLight( data, local, prefetch, nextVictim ) )
				continue;
			for ( int f = 0; f < local.faceCount && rendered < budget; ++f )
			{
				if ( prefetch ? local.staticChart[f].valid : StaticChartSamplable( local, f, nearDepth, farDepth ) )
					continue;
				if ( !RenderStaticChart( data, job.owner, f, rendered++ ) ) return false;
				if ( prefetch ) ++data.stats.staticPrefetchRenders;
			}
		}
		else
		{
			StaticChart_t &chart = local.staticChart[job.face];
			if ( job.kind == STATIC_REFINE )
			{
				// A resize earlier in this batch already supplied the first sample of the new chart.
				if ( chart.level != job.level ) continue;
			}
			else
			{
				const int level = local.staticWantedLevel;
				int cell = -1;
				if ( job.kind == STATIC_SHRINK )
				{
					if ( !StaticNeedsRoom() ) continue;
					FreeStaticCell( chart.level, chart.cell );
					const bool allocated = AllocateStaticSlot( level, cell );
					Assert( allocated );
					( void )allocated;
				}
				else
				{
					if ( g_StaticMissingTexels || !AllocateStaticSlot( level, cell ) ) continue;
					FreeStaticCell( chart.level, chart.cell );
				}
				PlaceStaticChart( chart, level, cell );
				++data.stats.staticResized;
			}
			if ( !RenderStaticChart( data, job.owner, job.face, rendered++ ) ) return false;
		}
		if ( rendered == budget ) break;
	}
	if ( prime ) g_StaticPrimed = true;
	return true;
}

void RecordStaticAtlasStats( CShadowViewData &data )
{
	ShadowStats_t &stats = data.stats;
	stats.staticTexels = g_StaticAtlas.texels;
	const int ownerCount = g_Locals.Count() + g_Dynamic.Count();
	for ( int i = 0; i < ownerCount; ++i )
	{
		const LocalLight_t &local = LightByOwner( i < g_Locals.Count() ? i : ( i - g_Locals.Count() ) | kDynamicOwnerBit );
		const bool receiver = local.staticReceiverView == data.packet.viewGeneration;
		float nearDepth = 0, farDepth = 0, nominalTan;
		if ( receiver && local.staticWanted )
			LocalShadowRange( local, data.localShadowNear, nearDepth, farDepth, nominalTan );
		bool ready = receiver && local.staticWanted;
		for ( int f = 0; f < local.faceCount; ++f )
		{
			const StaticChart_t &chart = local.staticChart[f];
			const bool placed = chart.cell >= 0;
			if ( placed && !receiver ) ++stats.staticSleeping;
			if ( !local.staticWanted ) continue;
			++stats.staticWanted;
			if ( placed ) ++stats.staticPlaced;
			else ++stats.staticUnplaced;
			if ( !receiver ) continue;
			++stats.staticReceiverWanted;
			const bool current = StaticChartSamplable( local, f, nearDepth, farDepth );
			ready &= current;
			if ( !placed ) ++stats.staticReceiverUnplaced;
			else if ( !chart.valid ) ++stats.staticInitial;
			else if ( !current )
			{
				++stats.staticRefresh;
				if ( chart.mapGeneration != g_MapGeneration || chart.staticGeneration != g_StaticGeneration )
					++stats.staticRefreshGeneration;
				else if ( chart.registrationGeneration != g_StaticLayerGeneration ) ++stats.staticRefreshRegistration;
				else if ( chart.dirty ) ++stats.staticRefreshMoved;
				else ++stats.staticRefreshRange;
			}
			else if ( g_TemporalCharts && chart.samples < kChartSamples ) ++stats.staticRefine;
		}
		if ( ready ) stats.staticReceiverReady += local.faceCount;
	}
	stats.staticPending = stats.staticInitial + stats.staticRefresh + stats.staticRefine;
}
DX12ShadowSlotV1 MakeStaticShadowSlot( const StaticChart_t &chart )
{
	DX12ShadowSlotV1 slot; memset(&slot,0,sizeof(slot));
	memcpy(slot.worldToClip,chart.matrix,sizeof(slot.worldToClip));
	slot.rect[0]=(uint32)chart.x; slot.rect[1]=(uint32)chart.y; slot.rect[2]=(uint32)chart.size; slot.rect[3]=0;
	slot.depthNear=chart.nearDepth; slot.depthFar=chart.farDepth; slot.planeToTexel=chart.planeToTexel; slot.weight=1.0f;
	return slot;
}
// S3 -> C4 handoff: this view's chart slots (static region first, then the top-N overlay) and, per client light owner,
// the DX12LightRecordV1::slots word. Owner index = g_Locals index, or g_Locals.Count() + editor-light index.
void BuildViewShadowSlots( CShadowViewData &data )
{
	VPROF_BUDGET( "ShadowMapsDX12::BuildViewShadowSlots", "Shadowmaps" );
	const int ownerCount=g_Locals.Count()+g_Dynamic.Count();
	data.viewLightSlots.SetCount(ownerCount);
	for ( int i=0;i<ownerCount;++i ) data.viewLightSlots[i]=DX12_LIGHT_SLOTS(DX12_LIGHT_SLOT_NONE,DX12_LIGHT_SLOT_NONE,0);
	if ( data.editorPreview )
	{
		const int first=data.viewLightSlots.AddMultipleToTail(g_EditorDirectionals.Count());
		for ( int i=0; i<g_EditorDirectionals.Count(); ++i )
		{
			const uint32 flags=g_VolumeScope && g_EditorDirectionals[i].volumetric ? DX12_LIGHT_SLOT_VOLUMETRIC : 0;
			data.viewLightSlots[first+i]=DX12_LIGHT_SLOTS(DX12_LIGHT_SLOT_NONE,DX12_LIGHT_SLOT_NONE,flags);
		}
	}
	int slotCount=0;
	for ( int l=0;l<data.relevant.Count();++l )
	{
		const LocalLight_t &local=LightByOwner(data.relevant[l]);
		if ( local.faceCount<=0 ) continue;
		bool staticReady=data.shadowsEnabled && (!data.editorPreview || local.castShadow);
		for ( int f=0;f<local.faceCount;++f ) staticReady=staticReady && local.staticChart[f].valid && local.staticChart[f].cell>=0;
		const bool overlay=data.realtimeLocals[l] && local.overlayWeight>0 && local.slot[0]>=0;
		if ( staticReady ) slotCount+=local.faceCount;
		if ( overlay ) slotCount+=local.faceCount;
	}
	data.viewShadowSlots.SetCount(slotCount);
	int at=0;
	for ( int l=0;l<data.relevant.Count();++l )
	{
		const int owner=data.relevant[l];
		const LocalLight_t &local=LightByOwner(owner);
		if ( local.faceCount<=0 ) continue;
		bool staticReady=data.shadowsEnabled && (!data.editorPreview || local.castShadow);
		for ( int f=0;f<local.faceCount;++f ) staticReady=staticReady && local.staticChart[f].valid && local.staticChart[f].cell>=0;
		const bool overlay=data.realtimeLocals[l] && local.overlayWeight>0 && local.slot[0]>=0;
		uint32 staticSlot=DX12_LIGHT_SLOT_NONE, overlaySlot=DX12_LIGHT_SLOT_NONE;
		if ( staticReady )
		{
			staticSlot=(uint32)at;
			for ( int f=0;f<local.faceCount;++f ) data.viewShadowSlots[at++]=MakeStaticShadowSlot(local.staticChart[f]);
		}
		if ( overlay )
		{
			overlaySlot=(uint32)at;
			for ( int f=0;f<local.faceCount;++f )
			{
				DX12ShadowSlotV1 &slot=data.viewShadowSlots[at++];
				memset(&slot,0,sizeof(slot));
				memcpy(slot.worldToClip,local.cache[f].matrix,sizeof(slot.worldToClip));
				int sx=0,sy=0;
				if ( !WorkSlotRect(local.slot[f],sx,sy) ) { memset(&slot,0,sizeof(slot)); continue; }
				slot.rect[0]=(uint32)sx; slot.rect[1]=(uint32)sy;
				slot.rect[2]=WorkSlotSize( local ); slot.rect[3]=0;
				slot.depthNear=local.shadowNear; slot.depthFar=local.shadowFar;
				slot.planeToTexel=local.planeToTexel; slot.weight=local.overlayWeight;
			}
		}
		uint32 flags=local.faceCount==6 ? DX12_LIGHT_SLOT_CUBE : 0;
		flags|=VolumetricLightFlags(local);
		if ( local.projectedRow >= 0 ) flags |= DX12_LIGHT_SLOT_PROJECTED;
		const int ownerIndex=(owner&kDynamicOwnerBit) ? g_Locals.Count()+(owner&~kDynamicOwnerBit) : owner;
		if ( ownerIndex>=0 && ownerIndex<data.viewLightSlots.Count() )
			data.viewLightSlots[ownerIndex]=DX12_LIGHT_SLOTS(staticSlot,overlaySlot,flags);
	}
	g_SlotView=&data;
}

// Explicit map/editor opt-ins use the ordinary medium. A map light_spot without an explicit setting uses the
// beam medium only while a live fake beam baked to it (.hspot) is at its authored pose. Residency is not required:
// a published light without sampled charts is marched unshadowed. Returns DX12LightRecordV1::slots flag bits.
uint32 VolumetricLightFlags( const LocalLight_t &local )
{
	if ( !g_VolumeScope || !ScreenSpaceDX12_Available() ) return 0;
	if ( local.dynamic ) return local.volumetric ? DX12_LIGHT_SLOT_VOLUMETRIC : 0;
	if ( local.bakedLightIndex>=(uint32)g_LightEntities.Count() ) return 0;
	const MapLightEntity_t &entity=g_LightEntities[local.bakedLightIndex];
	if ( entity.volumetric>=0 ) return entity.volumetric==1 ? DX12_LIGHT_SLOT_VOLUMETRIC : 0;
	return entity.classname==MAPLIGHT_SPOT && local.spotlightPaired ?
		DX12_LIGHT_SLOT_VOLUMETRIC | DX12_LIGHT_SLOT_VOLUMETRIC_BEAM : 0;
}

bool ProjectedMirrorsWanted()
{
	return !ShadowMapsDX12_Active();
}

bool BuildLocal( CShadowViewData &data, int index, int relevantIndex )
{
	VPROF_BUDGET( "ShadowMapsDX12::BuildLocal", "Shadowmaps" );
	LocalLight_t &local=LightByOwner(index);
	const bool projected = local.projectedRow >= 0;
	if ( data.editorPreview && !data.realtimeLocals[relevantIndex] ) return true;
	const int size = WorkSlotSize( local ), useful = size - 2 * DX12_SHADOW_GUARD_TEXELS;
	if ( data.realtimeLocals[relevantIndex] )
	{
		data.drawCandidateFirst=data.casterRanges[relevantIndex*2]; data.drawCandidateCount=data.casterRanges[relevantIndex*2+1];
		data.cleanLight=&local.influence;
		data.projectedCasterLight = projected ? &local : nullptr;
		data.cleanLightOrigin.Init(local.selected.origin[0],local.selected.origin[1],local.selected.origin[2]);
	}
	const DX12LightingSelectedLight &light=local.selected;
	float nominalTan;
	if ( projected )
	{
		local.shadowNear = local.chartNear;
		local.shadowFar = local.cullRadius;
		nominalTan = MAX( local.chartTanH, local.chartTanV );
	}
	else if ( !LocalShadowRange( local, data.localShadowNear, local.shadowNear, local.shadowFar, nominalTan ) )
		return Fail( SHADOWMAP_ERR_INVALID_METADATA );
	local.planeToTexel = float( useful ) / ( 2 * nominalTan );
	// Keep valid identity/radiometry/projection ranges, but zero faces/matrices
	// and no target references when runtime depth sampling is bypassed.
	if ( !data.realtimeLocals[relevantIndex] ) return true;
	// The frame's main and viewmodel views cull against the same region and so share the chart.
	data.cullCasters=g_ReceiverRegion.frame==gpGlobals->framecount;
	data.casterCull.sun=false; data.casterCull.margin=kReceiverMargin;
	data.casterCull.origin=local.world.origin; data.casterCull.farDistance=local.shadowFar;
	// The cubic kernel and a seam tap reach two texels, the bias half of one.
	data.casterCull.tanMargin=4.0f/local.planeToTexel;
	AddReportVolume(data,(int)light.lightId,CasterVolume(local.influence));
	// Cube slots publish atomically. Until every face is ready, each work face still needs the full caster set.
	bool staticReady = !projected;
	for ( int face = 0; face < local.faceCount && staticReady; ++face )
		staticReady = StaticChartSamplable( local, face, local.shadowNear, local.shadowFar );
	for ( int f=0;f<local.faceCount;++f )
	{
		if ( local.slot[f]<0 ) return Fail(SHADOWMAP_ERR_RESIDENCY);
		ShadowCache_t &cache=local.cache[f];
		const int slot=local.slot[f];
		int x=0,y=0;
		if ( !WorkSlotRect(slot,x,y) ) return Fail(SHADOWMAP_ERR_RESIDENCY);
		const uint32 workGeneration=g_WorkPage.generation;
		VMatrix clip;
		float tanHalfFov;
		CViewSetup lightView;
		ShadowCasterVolume_t volume;
		if ( !LocalFaceProjection( local, f, size, useful, local.shadowNear, local.shadowFar,
			clip, tanHalfFov, lightView, volume ) ) return false;
		if ( local.faceCount == 6 ) AddReportVolume( data, local.world.owner, volume, f );
		float matrix[16]; CopyMatrix(clip,matrix);
		const bool billboards=DetailObjectSystem()->HasShadowCasters(volume,true);
		const uint32 detailGeneration=billboards ? data.detail.m_nGeneration : 0;
		const StaticChart_t &chart=local.staticChart[f];
		// A muzzle flash creates non-casting particles. Key the immutable set by the leaf system's static
		// revision and dynamic casters by the exact frame snapshot, not unrelated renderable registrations.
		if ( projected && local.staticCasterRevision != ClientLeafSystem()->StaticCasterRevision() )
			cache.valid = false;
		if ( cache.valid && ( cache.slotGeneration!=workGeneration || cache.workTarget!=g_WorkPage.target ||
			memcmp(cache.matrix,matrix,sizeof(matrix)) || cache.view.zNear!=local.shadowNear ||
			cache.view.zFar!=local.shadowFar || cache.staticVersion!=(staticReady ? chart.version : 0) ) )
			cache.valid=false;
		CollectLocalFaceCasters(data,volume);
		bool reused=false;
		if ( cache.valid && !cache.dirty && cache.committedFrame==gpGlobals->framecount && cache.reusableContent &&
			cache.hadBillboards==billboards && (!billboards || SameDetailOrientation(cache.detail,data.detail)) &&
			cache.dynamicCasters.Count()==data.localFaceCasters.Count() )
		{
			reused=true;
			for ( int i=0;i<cache.dynamicCasters.Count() && reused;++i )
			{
				const ShadowChartCaster_t &old=cache.dynamicCasters[i], &now=data.localFaceCasters[i];
				reused=!ChartCasterCompare(&old,&now) && old.culled==now.culled && old.contentBytes==now.contentBytes &&
					( !now.contentBytes || !memcmp(cache.content.Base()+old.contentFirst,data.proofs->content.Base()+now.contentFirst,now.contentBytes) );
			}
			if ( reused ) ++data.stats.reusedCharts;
		}
		if ( !reused && cache.valid && !cache.dirty &&
			ReuseCommittedChart( data, cache, g_WorkPage.target, workGeneration, billboards, detailGeneration, projected ) )
		{
			reused=true; ++data.stats.crossFrameReusedCharts;
		}
		if ( !reused )
		{
			// Protect any parent receiver and queued packet pixels before the first write.
			if ( !WritableWorkPage(data) ) return Fail(SHADOWMAP_ERR_RESIDENCY);
			// Copy-on-write can replace the page. Draw and commit to the page the receiver will sample.
			const ShadowPage workPage = g_WorkPage.target;
			CMatRenderContextPtr pRenderContext( materials );
			PIXEVENT( pRenderContext, projected ? "Projected light shadow chart" : "Local light shadow chart" );
			// Layered static visibility is compared independently. Restoring binary depth into the moving
			// overlay would put the aliased shadow back via min(static, overlay) in PBR_LocalVisibility.
			const bool separate = g_TemporalCharts && staticReady;
			const bool drawOverlay = billboards || data.localFaceCasters.Count();
			if ( separate && !drawOverlay )
			{
				auto *native = g_PassMaterials->QueryRenderContext( pRenderContext, MATRENDERCONTEXT_DX12_INTERFACE_VERSION );
				pRenderContext->PushRenderTargetAndViewport( workPage, workPage, x, y, size, size );
				native->ClearDepthRect( { x, y, size, size }, 1.f );
				pRenderContext->PopRenderTargetAndViewport();
			}
			else if ( !separate && staticReady )
			{
				// S3: restore the light's static chart into its work slot, then draw the moving casters and billboards the
				// static chart cannot hold. Both charts render the same nominal cone plus a guard, so their useful
				// regions (not their full textures) are the ones that correspond.
				const int staticUseful=chart.size-2*DX12_SHADOW_GUARD_TEXELS;
				const float texel=float(staticUseful)/float(useful);
				// The work slot's corner in atlas texels: the chart's own corner plus the guard difference.
				const float origin=(float(chart.size)-float(size)*texel)*0.5f;
				const uint32 sourceRect[4]={ (uint32)chart.x, (uint32)chart.y, (uint32)chart.size, 0 };
				const uint64 pixels=uint64(size)*size;
				data.Lease( workPage ); data.Lease( g_StaticAtlas.target );
				DrawDepthResampleTo(workPage,x,y,size,g_StaticAtlas.target,Vector2D(texel,texel),
					Vector2D(chart.x+origin,chart.y+origin),sourceRect);
				++data.stats.depthCopies; data.stats.depthCopyPixels+=pixels; g_FrameDepthCopyPixels+=pixels;
			}
			else if ( !staticReady && !RenderDepth( data, workPage, x, y, size, lightView, volume, true, true, true, false,
				DetailObjectSystem()->HasShadowCasters( volume, false ) ) ) return false;
			// Work depth always includes the dynamic casters, even while its static chart is pending and no
			// view-oriented detail intersects the light.
			if ( drawOverlay &&
				!RenderDepth( data, workPage, x, y, size, lightView, volume, separate, false, false, true,
					billboards, true, SHADOWMAP_DYNAMIC_RECEIVED ) ) return false;
			if ( projected )
			{
				local.staticCasterRevision = ClientLeafSystem()->StaticCasterRevision();
				local.chartSerial = ++g_ChartSerial;
			}
			cache.valid=true; cache.pending=false; cache.dirty=false;
			cache.workTarget=workPage; cache.slotGeneration=workGeneration;
			cache.staticGeneration=g_StaticGeneration; cache.registrationGeneration=g_CasterRegistrationGeneration;
			cache.detailGeneration=detailGeneration; cache.hadBillboards=billboards; cache.detail=data.detail;
			cache.committedFrame=gpGlobals->framecount; cache.reusableContent=true;
			cache.staticVersion=staticReady ? chart.version : 0;
			memcpy(cache.matrix,matrix,sizeof(matrix)); cache.view=lightView;
			cache.dynamicCasters.CopyArray(data.localFaceCasters.Base(),data.localFaceCasters.Count());
			// Cache only this face's bytes; offsets in the frozen collection are map-wide.
			cache.content.RemoveAll();
			for ( auto &key : cache.dynamicCasters )
			{
				if ( !key.contentBytes ) continue;
				const int source = key.contentFirst;
				key.contentFirst = cache.content.AddMultipleToTail( key.contentBytes );
				memcpy( cache.content.Base() + key.contentFirst, data.proofs->content.Base() + source, key.contentBytes );
			}
		}
		if ( projected && data.kind == SHADOWMAP_VIEW_MAIN && ProjectedMirrorsWanted() )
		{
			ProjectedMirror_t &mirror = g_ProjectedMirrors[local.projectedRow];
			if ( mirror.page && mirror.serial != local.chartSerial )
			{
				const int g = DX12_SHADOW_GUARD_TEXELS;
				const uint32 rect[4] = { uint32( x + g ), uint32( y + g ), uint32( useful ), 0 };
				data.Lease( g_WorkPage.target );
				DrawDepthResampleTo( mirror.page, 0, 0, useful, g_WorkPage.target, Vector2D( 1, 1 ),
					Vector2D( x + g, y + g ), rect, local.mirrorDepthBias, local.mirrorSlopeBias );
				mirror.serial = local.chartSerial;
				++data.stats.depthCopies;
				data.stats.depthCopyPixels += useful * useful;
				g_FrameDepthCopyPixels += useful * useful;
			}
		}
		local.faceVolumes[f]=volume;
	}
	local.projectionNear=local.shadowNear; local.projectionFar=local.shadowFar;
	bool valid=true;
	for ( int f=0;f<local.faceCount;++f )
		if ( !local.cache[f].valid || local.cache[f].slotGeneration!=g_WorkPage.generation ) valid=false;
	if ( !valid )
	{
		data.stats.initializingCharts+=local.faceCount;
		return Fail("Shadowmaps: visible local chart not initialized after required update");
	}
	return true;
}

void ReceiverCorners( const CViewSetup &setup, VMatrix clip, const VMatrix &projection, const Vector &forward,
	bool relative, ShadowCsmView_t &frustum )
{
	// Subtracting two near-plane corners one unit apart at a large world coordinate loses enough bits
	// to resize a distant cascade every frame. Invert the translation-free camera for ordinary views.
	if ( relative )
		for ( int row = 0; row < 4; ++row ) clip[row][3] = projection[row][3];
	VMatrix inverse; MatrixInverseGeneral(clip,inverse);
	for ( int i=0;i<4;++i )
	{
		Vector a=Unproject(inverse,i&1?1:-1,i&2?1:-1,0), b=Unproject(inverse,i&1?1:-1,i&2?1:-1,1);
		const Vector eye = relative ? vec3_origin : setup.origin;
		const float da = DotProduct( a - eye, forward ), db = DotProduct( b - eye, forward );
		const Vector step = ( b - a ) / ( db - da );
		const Vector nearPoint = a + step * ( setup.zNear - da );
		frustum.nearCorners[i] = nearPoint;
		frustum.rays[i] = relative ? step : ( a + step * ( setup.zNear + 1 - da ) ) - nearPoint;
	}
}
Vector SnapSunCenter( const Vector &center, float nominalRadius, const Vector &basisX, const Vector &basisY, int useful )
{
	float units=2*nominalRadius/useful, x=DotProduct(center,basisX), y=DotProduct(center,basisY);
	return center+basisX*(floorf(x/units+0.5f)*units-x)+basisY*(floorf(y/units+0.5f)*units-y);
}

bool SunBoxOverlapsSquare( const ShadowMapSceneCaster_t &caster, const Vector &center, float halfExtent, const Vector &basisX, const Vector &basisY )
{
	Vector offset=(caster.mins+caster.maxs)*0.5f-center, extent=(caster.maxs-caster.mins)*0.5f;
	float xRadius=fabsf(basisX.x)*extent.x+fabsf(basisX.y)*extent.y+fabsf(basisX.z)*extent.z;
	float yRadius=fabsf(basisY.x)*extent.x+fabsf(basisY.y)*extent.y+fabsf(basisY.z)*extent.z;
	return fabsf(DotProduct(offset,basisX))<=halfExtent+xRadius+0.01f && fabsf(DotProduct(offset,basisY))<=halfExtent+yRadius+0.01f;
}

void SunTravelRange( const Vector &mins, const Vector &maxs, const Vector &travel, float &lo, float &hi )
{
	lo=FLT_MAX; hi=-FLT_MAX;
	for ( int i=0;i<8;++i ) { float d=DotProduct(BoxCorner(mins,maxs,i),travel); lo=MIN(lo,d); hi=MAX(hi,d); }
}

// Orthographic sun chart over [lo, hi] along travel, centered on snapped in the light-space plane.
void SunProjection( float lo, float hi, const Vector &snapped, float nominalRadius,
	const Vector &travel, const Vector &basisX, const Vector &basisY, int S, int U,
	VMatrix &clip, VMatrix &clipToWorld, CViewSetup &setup, float depth[4] )
{
	VMatrix viewMatrix,projection;
	const Vector origin=ShadowMapScene_SunChart(lo,hi,snapped,nominalRadius,travel,basisX,basisY,S,U,viewMatrix,projection,clip,depth);
	const float rendered=ShadowMapScene_RenderedOrthoHalfExtent(nominalRadius,S,U);
	// Invert the known orthographic camera analytically. The general inverse's
	// absolute 1e-5 pivot cutoff rejects valid wide cutscene cascades.
	viewMatrix.InverseTR( clipToWorld );
	for ( int row = 0; row < 3; ++row )
	{
		clipToWorld[row][3] += clipToWorld[row][2] * depth[0];
		clipToWorld[row][0] *= rendered;
		clipToWorld[row][1] *= rendered;
		clipToWorld[row][2] *= depth[1] - depth[0];
	}
	SetupLightView(setup,origin,travel,basisY,projection,depth[0],depth[1],S,true,rendered,1);
}
// The viewmodel starts from clean world depth. Redraw dynamic casters without the local body and its
// attachments, then optionally add the viewmodel's own arms and weapon.
static bool s_bInViewModelDepthView=false;
void DrawViewModelChart( CShadowViewData &data, ShadowPage target, int x, int y, int size, const CViewSetup &lightView,
	const ShadowCasterVolume_t &volume, ShadowMapDepthFootprint_t *footprint = NULL, CShadowMapRopeFootprint *ropeFootprint = NULL )
{
	ShadowMapDepthScene_t scene;
	scene.lightView=lightView; scene.receiverView=data.receiver; scene.volume=volume;
	scene.detail=data.detail; scene.detail.m_nShadowSkyRegion=-1;
	scene.passMaterials=g_PassMaterials; scene.casterDraw=g_CasterDraw; scene.target=target;
	scene.x=x; scene.y=y; scene.size=size; scene.clear=false;
	scene.drawWorld=false; scene.drawStatic=false; scene.drawDynamic=true; scene.orientedDetail=true;
	scene.dynamicLayer=SHADOWMAP_DYNAMIC_ALL;
	scene.overlayCasterDraws=NULL; scene.overlayFootprint=footprint; scene.overlayRopeFootprint=ropeFootprint;
	scene.skyClip=NULL; scene.skyRegion=-1;
	s_bInViewModelDepthView=true;
	// Camera-facing detail billboards are not in the clean depth; the shared charts draw them in their overlay.
	const bool billboards=DetailObjectSystem()->HasShadowCasters(volume,true);
	if ( data.viewModelCasters.Count() || billboards )
	{
		scene.casters=&data.casters; scene.candidateIndices=&data.viewModelCasters;
		scene.candidateFirst=0; scene.candidateCount=data.viewModelCasters.Count();
		scene.drawDetail=billboards; scene.instanceCasters=r_shadowmap_instancing.GetBool();
		++g_FrameDepthRenders; ++data.stats.depthRenders; ++data.stats.dynamicRedraws;
		ViewRender_DrawShadowMapScene(scene);
	}
	if ( data.selfCasters.Count() )
	{
		scene.casters=&data.selfCasters; scene.candidateIndices=NULL; scene.candidateFirst=0; scene.candidateCount=0;
		scene.overlayRopeFootprint=NULL;
		scene.drawDetail=false; scene.instanceCasters=r_shadowmap_instancing.GetBool();
		++g_FrameDepthRenders; ++data.stats.depthRenders; ++data.stats.dynamicRedraws;
		ViewRender_DrawShadowMapScene(scene);
	}
	s_bInViewModelDepthView=false;
}
// Sun shadow of the viewmodel: one kViewModelSunSize chart fitted to the viewmodel's bounds
// along the sun. The world and static props come from the main view's first cascade: the chart takes that cascade's sun
// basis and depth range, so the cascade's clean layer is resampled into it without a depth remap, and their shadow on
// the weapon keeps the main view's texel size. Over it go every dynamic caster of the column, in the viewmodel depth
// view, and the viewmodel itself (DrawViewModelChart) at the chart's own resolution. Nothing is retained and no world
// is drawn. Only this packet samples the chart: the world never receives a viewmodel shadow and no shared chart holds
// viewmodel depth. Returns false without a failure when the cascade is absent: the caller samples the main cascades.
bool BuildViewModelSun( CShadowViewData &data, const Vector &travel, const Vector &basisX, const Vector &basisY )
{
	VPROF_BUDGET( "ShadowMapsDX12::ViewModelSun", "Shadowmaps" );
	DX12LightingViewConstantsV1 &constants=data.packet.constants;
	const MainSunCascades_t &main=g_MainSunCascades;
	const ShadowCache_t &source=g_SunCascades.caches[0];
	const SunCascadeFit_t &sourceFit=g_SunCascades.fits[0];
	if ( !main.rects[0][2] || !source.valid || !sourceFit.valid || memcmp(source.matrix,main.worldToClip[0],sizeof(source.matrix)) )
		return false;
	const int size=kViewModelSunSize, useful=size-2*DX12_SHADOW_GUARD_TEXELS;
	const Vector receiverCenter=(data.selfReceiverMins+data.selfReceiverMaxs)*0.5f;
	// Steps of eight units, so the texel grid holds while the animated bounds breathe.
	float radius=ceilf((data.selfReceiverMaxs-data.selfReceiverMins).Length()*0.5f/8.0f)*8.0f;
	if ( !receiverCenter.IsValid() || !ShadowMap_IsFiniteFloat(radius) || radius<=0 ) return false;
	// Include half-texel snapping slack in the nominal square itself.
	radius+=2*radius/useful;
	const Vector snapped=SnapSunCenter(receiverCenter,radius,basisX,basisY,useful);
	VMatrix clip, clipToWorld; CViewSetup lightView; float depth[4],matrix[16];
	SunProjection(sourceFit.depthLo,sourceFit.depthHi,snapped,radius,travel,basisX,basisY,size,useful,clip,clipToWorld,lightView,depth);
	CopyMatrix(clip,matrix);
	ShadowCasterVolume_t volume; if ( !ExtractVolume(clip,volume,&clipToWorld) ) return false;
	AddReportVolume(data,-1,volume);
	// The chart's corners in the cascade's atlas texels.
	VMatrix sourceClip; memcpy(&sourceClip[0][0],source.matrix,sizeof(source.matrix));
	auto sourceTexel=[&]( float x, float y )
	{
		Vector4D position; Vector4DMultiplyPosition(sourceClip,Unproject(clipToWorld,x,y,0),position);
		return Vector2D( main.rects[0][0]+(position.x/position.w*0.5f+0.5f)*main.rects[0][2],
			main.rects[0][1]+(0.5f-position.y/position.w*0.5f)*main.rects[0][2] );
	};
	const Vector2D first=sourceTexel(-1,1), last=sourceTexel(1,-1);
	// Dynamic casters of the column that start before the farthest receiver.
	const float halfExtent=ShadowMapScene_RenderedOrthoHalfExtent(radius,size,useful);
	float receiverFar=-FLT_MAX;
	for ( int c=0;c<8;++c ) receiverFar=MAX(receiverFar,DotProduct(BoxCorner(data.selfReceiverMins,data.selfReceiverMaxs,c),travel));
	data.viewModelCasters.RemoveAll();
	for ( int c : data.dynamicIndices )
	{
		const ShadowMapSceneCaster_t &caster=data.casters[c];
		if ( !SunBoxOverlapsSquare(caster,snapped,halfExtent,basisX,basisY) ) continue;
		float nearest=FLT_MAX;
		for ( int k=0;k<8;++k ) nearest=MIN(nearest,DotProduct(BoxCorner(caster.mins,caster.maxs,k),travel));
		if ( nearest<=receiverFar ) data.viewModelCasters.AddToTail(c);
	}
	if ( !CreateSunTarget(g_ViewModelSun,"shadow_cascade_viewmodel",size) ) return Fail(SHADOWMAP_ERR_RESIDENCY);
	data.Lease( g_ViewModelSun );
	data.Lease( g_SunCascades.clean );
	CMatRenderContextPtr pRenderContext( materials );
	PIXEVENT( pRenderContext, "Viewmodel self shadow" );
	DrawDepthResampleTo( g_ViewModelSun, 0, 0, size, g_SunCascades.clean, ( last - first ) * ( 1.f / size ),
		first, main.rects[0], 0, 0, g_SunCascades.storage[0].ring );
	DrawViewModelChart(data,g_ViewModelSun,0,0,size,lightView,volume);
	if ( ShadowWorkFailed() ) return false;
	// The main view's radial fade; the viewmodel lies well inside it.
	constants.cSunTravel[3]=main.fadeEnd; constants.cSunBasisX[3]=main.fadeStart;
	ShadowMapsCSM_WriteViewModelBias(constants);
	// DX12Position in the studio depth shader moves clip.xy by (+1,-1)/viewportSize
	// for D3D9 raster compatibility. Match its texel centers in the private receiver
	// chart: a half-texel XY error becomes a signed, face-dependent depth error
	// in a receiver-plane comparison.
	const float halfPixelClip=1.0f/size;
	matrix[3]+=halfPixelClip;
	matrix[7]-=halfPixelClip;
	// Every cascade entry holds the chart, as CS:GO's viewmodel cascade sets all cascades to its first: the shader's
	// blend toward the next cascade then stays on it.
	for ( int i=0;i<DX12_SHADOW_CSM_CASCADES;++i )
	{
		memcpy(constants.cSunWorldToClip[i],matrix,sizeof(matrix));
		memcpy(constants.cShadowDepthRecords[i],depth,sizeof(depth));
		constants.cCascadeRects[i][0]=0; constants.cCascadeRects[i][1]=0; constants.cCascadeRects[i][2]=size;
	}
	data.packet.cascadeAtlasTarget=g_ViewModelSun; constants.cShadowView1[3]|=DX12_SHADOW_VIEW_CSM_VALID;
	return true;
}
// Keep a common outward-rounded depth slab. Recenter when the fit escapes, or after a large turn
// that would otherwise leave a permanently over-wide range. The contact tile keeps its own near cut.
void StabilizeCascadeDepth( ShadowCsmFit_t &fit, const SunCascadeFit_t &last )
{
	const float step = 64.0f;
	if ( last.valid && last.depthLo <= fit.depthLo && last.depthHi >= fit.depthHi &&
		fit.depthLo - last.depthLo <= 2 * step && last.depthHi - fit.depthHi <= 2 * step )
	{
		fit.depthLo = last.depthLo;
		fit.depthHi = last.depthHi;
		return;
	}
	fit.depthLo = floorf( fit.depthLo / step ) * step - 0.5f * step;
	fit.depthHi = ceilf( fit.depthHi / step ) * step + 0.5f * step;
}

bool BuildSun( CShadowViewData &data, const CViewSetup &setup, const VMatrix &receiverClip, const Vector &forward,
	const VMatrix &projection, const DX12LightingSelectedLight &sun, bool castShadow )
{
	VPROF_BUDGET( "ShadowMapsDX12::BuildSun", "Shadowmaps" );
	data.drawCandidateFirst=-1; data.drawCandidateCount=0;
	data.cleanLight=NULL;
	const ShadowMapClientMapState &map=ShadowMapsDX12_MapState();
	Vector travel(sun.direction[0],sun.direction[1],sun.direction[2]), basisX,basisY; VectorNormalize(travel); ShadowMapScene_SunBasis(travel,basisX,basisY);
	DX12LightingViewConstantsV1 &constants=data.packet.constants;
	constants.cShadowView1[3]|=DX12_SHADOW_VIEW_HAS_SUN;
	const float style=data.editorPreview ? 1.0f : data.packet.styles[sun.style];
	for ( int i=0;i<3;++i ) constants.cSunRadiance[i]=sun.radiance[i]*style;
	// Maps that author SunSpreadAngle 0 (c1m2, c1m3) record a zero angular radius, which turns the PCSS filter into PCF
	// (r_shadowmap_filter did nothing). Realtime shadows use at least r_shadowmap_sun_angle.
	constants.cSunRadiance[3]=tanf(DEG2RAD(MAX(sun.shadowSunAngularRadius,r_shadowmap_sun_angle.GetFloat())));
	CopyVector3(travel,constants.cSunTravel); CopyVector3(basisX,constants.cSunBasisX); CopyVector3(basisY,constants.cSunBasisY);
	constants.cSunIdentity[0]=sun.lightId; constants.cSunIdentity[1]=sun.style;
	if ( !castShadow || ( !data.shadowsEnabled && !data.staticSunOnly ) ) return true;
	data.sunSkyRegion=kSunSkyClipOff;
	if ( !data.editorPreview && r_shadowmap_sky_clip.GetBool() )
	{
		SelectSunSkyEntryFaces(travel);
		data.sunSkyRegion=SunSkyRegionForPoint(setup.origin);
	}
	Vector staticMins=map.worldMins,staticMaxs=map.worldMaxs;
	data.immutable->blocks.Expand( staticMins, staticMaxs );
	if ( data.hasDetails ) AddBounds(staticMins,staticMaxs,data.detailMins,data.detailMaxs);
	Vector center=(staticMins+staticMaxs)*0.5f;
	float radius=1;
	for ( int i=0;i<8;++i )
	{
		Vector v=BoxCorner(staticMins,staticMaxs,i)-center;
		radius=MAX(radius,MAX(fabsf(DotProduct(v,basisX)),fabsf(DotProduct(v,basisY))));
	}
	// Include half-texel snapping slack in the nominal square itself.
	radius+=2*radius/g_ShadowRes.sunUseful;
	VMatrix staticClip, staticClipToWorld; CViewSetup staticView; float staticDepth[4],staticMatrix[16],staticLo,staticHi;
	SunTravelRange(staticMins,staticMaxs,travel,staticLo,staticHi);
	SunProjection(staticLo,staticHi,SnapSunCenter(center,radius,basisX,basisY,g_ShadowRes.sunUseful),radius,travel,basisX,basisY,g_ShadowRes.sun,g_ShadowRes.sunUseful,staticClip,staticClipToWorld,staticView,staticDepth);
	CopyMatrix(staticClip,staticMatrix);
	ShadowCasterVolume_t staticVolume; if ( !ExtractVolume(staticClip,staticVolume,&staticClipToWorld) ) return false;
	AddReportVolume(data,-5,staticVolume);
	ShadowCache_t &staticCache=g_StaticSunCache;
	bool staticBillboards=DetailObjectSystem()->HasShadowCasters(staticVolume,true);
	uint32 staticDetailGeneration=staticBillboards ? data.detail.m_nGeneration : 0;
	const bool separateStatic=staticBillboards;
	bool staticRebuild=!staticCache.valid || staticCache.staticGeneration!=g_StaticGeneration || staticCache.skyRegion!=data.sunSkyRegion ||
		memcmp(staticCache.matrix,staticMatrix,sizeof(staticMatrix)) || separateStatic!=(g_StaticSunClean!=0);
	if ( !CreateSunTarget( g_StaticSunWork, "shadow_static_sun", g_ShadowRes.sun, StaticSunHeight() ) ||
	    ( separateStatic && !CreateSunTarget( g_StaticSunClean, "shadow_static_sun_clean", g_ShadowRes.sun ) ) )
		return Fail(SHADOWMAP_ERR_RESIDENCY);
	if ( !separateStatic )
	{
		DestroyTarget(g_StaticSunClean);
		g_StaticSunClean=0;
	}
	if ( staticRebuild || staticCache.detailGeneration!=staticDetailGeneration || staticCache.hadBillboards!=staticBillboards ||
		(staticBillboards && !SameDetailOrientation(staticCache.detail,data.detail)) )
	{
		StartChart(staticCache,staticMatrix,staticDepth,staticView,staticVolume,staticRebuild,false,staticBillboards,staticDetailGeneration,0);
		staticCache.pendingSkyRegion=data.sunSkyRegion;
		if ( !WritableSunTarget( data, g_StaticSunWork, g_ShadowRes.sun, &staticCache, 1, StaticSunHeight() ) )
			return Fail( SHADOWMAP_ERR_RESIDENCY );
		staticCache.pendingWorkTarget=g_StaticSunWork; staticCache.pendingDetail=data.detail;
		staticCache.pendingContentGeneration=data.casterContentGeneration;
	}
	{
		CMatRenderContextPtr pRenderContext( materials );
		PIXEVENT( pRenderContext, "Static sun" );
		if ( !RenderChart(data,staticCache,g_StaticSunClean ? g_StaticSunClean : g_StaticSunWork, g_StaticSunWork,0,0,g_ShadowRes.sun,NULL,0,0,NULL) ) return false;
	}
	if ( staticCache.pending && staticCache.pendingReady )
	{
		CommitChart(data,staticCache);
	}
	if ( staticCache.pending ) ++data.stats.deferredCharts;
	if ( staticCache.valid )
	{
		if ( !UpdateSunSkyTile( data, staticCache ) )
			return false;
		memcpy(constants.cStaticSunWorldToClip,staticCache.matrix,sizeof(staticCache.matrix));
		memcpy(constants.cShadowDepthRecords[4],staticCache.depth,sizeof(staticCache.depth));
		constants.cStaticSunRect[2]=g_ShadowRes.sun;
		data.Lease( g_StaticSunWork );
		data.packet.staticSunTarget=g_StaticSunWork; constants.cShadowView1[3]|=DX12_SHADOW_VIEW_STATIC_SUN_VALID;
	}
	if ( data.staticSunOnly ) return true;
	if ( data.kind==SHADOWMAP_VIEW_VIEWMODEL )
	{
		const MainSunCascades_t &main=g_MainSunCascades;
		if ( main.frame!=gpGlobals->framecount || !main.target ) return true;
		// The main cascades contain the body even when viewmodel self-shadowing is off.
		if ( data.excludeLocalBody || data.selfCasters.Count() )
		{
			if ( BuildViewModelSun(data,travel,basisX,basisY) ) return true;
			if ( ShadowWorkFailed() ) return false;
		}
		// No chart of its own: the main view's cascades. A receiver outside their cores (a viewmodel field of view
		// wider than the main one) falls back to the static sun map.
		constants.cSunTravel[3]=main.fadeEnd; constants.cSunBasisX[3]=main.fadeStart;
		memcpy(constants.cCascadeSplits,main.slopeBias,sizeof(main.slopeBias)); memcpy(constants.cCascadeBlend,main.depthBias,sizeof(main.depthBias));
		memcpy(constants.cShadowDepthRecords,main.depth,sizeof(main.depth));
		memcpy(constants.cSunWorldToClip,main.worldToClip,sizeof(main.worldToClip)); memcpy(constants.cCascadeRects,main.rects,sizeof(main.rects));
		data.Lease( main.target );
		data.packet.cascadeAtlasTarget=main.target; constants.cShadowView1[3]|=DX12_SHADOW_VIEW_CSM_VALID;
		return true;
	}
	SunCascadeTargets_t &cascade=g_SunCascades;
	const int atlasSize=g_ShadowRes.atlas;
	ShadowCsmView_t csmView;
	const int scrollMode = r_shadowmap_csm_scroll.GetInt();
	const bool relative = scrollMode && !data.receiver.m_bCustomViewMatrix;
	ReceiverCorners( data.receiver, receiverClip, projection, forward, relative, csmView );
	csmView.zNear=data.receiver.zNear; csmView.zFar=data.receiver.zFar;
	csmView.travel=travel; csmView.basisX=basisX; csmView.basisY=basisY; csmView.useful=g_ShadowRes.csmUseful;
	ShadowCsmFit_t fit;
	if ( !ShadowMapsCSM_Fit(csmView,fit) )
	{
		for ( int i=0;i<4;++i )
		{
			ShadowCache_t &cache=cascade.caches[i];
			cache.pending=false; cache.staticGeneration=0; cache.dirty=true;
		}
		return true;
	}
	if ( relative )
	{
		// Fit the whole slice at the origin, not just its rays. At chapter-scale coordinates the
		// rounded diagonal otherwise jumps between adjacent hundredths even on a pure translation.
		// Translate the fitted square on the same two-texel lattice; never round the depth inward.
		const Vector &eye = data.receiver.origin;
		const float eyeX = DotProduct( eye, basisX ), eyeY = DotProduct( eye, basisY );
		for ( int i = 0; i < fit.count; ++i )
		{
			ShadowCsmCascade_t &slice = fit.cascades[i];
			const float grid = 4.f * slice.halfExtent / csmView.useful;
			slice.center += basisX * ( floorf( eyeX / grid + 0.5f ) * grid ) +
				basisY * ( floorf( eyeY / grid + 0.5f ) * grid );
		}
		const float eyeDepth = DotProduct( eye, travel );
		fit.depthLo += floorf( eyeDepth );
		fit.depthHi += ceilf( eyeDepth );
	}
	ShadowMapsCSM_WriteConstants(fit,constants);
	if ( scrollMode )
	{
		const float range = fit.depthHi - fit.depthLo + 1.9f;
		StabilizeCascadeDepth( fit, cascade.fits[0] );
		// The constant term is expressed in normalized depth; preserve its world-space bias.
		const float scale = range / ( fit.depthHi - fit.depthLo + 1.9f );
		for ( int i = 0; i < fit.count; ++i ) constants.cCascadeBlend[i] *= scale;
	}
	const uint64 propRevision = ClientLeafSystem()->StaticCasterRevision();
	if ( !CreateSunTarget(cascade.clean,kCascadeTargetNames[0],atlasSize) || !CreateSunTarget(cascade.work,kCascadeTargetNames[1],atlasSize) )
		return Fail(SHADOWMAP_ERR_RESIDENCY);
	cascade.size=atlasSize;
	bool anyCascade=false;
	// A single sun depth loses a nearby caster wherever a distant one covers it.
	// Use a free atlas tile for a depth-clipped copy of the first cascade, sharing
	// its XY fit, caster cache, sky clipping, and copy-on-write lifetime.
	static ConVarRef leanLighting( "r_pbr_lean_lighting", true );
	const bool contactTile = data.kind == SHADOWMAP_VIEW_MAIN && fit.count > 0 && fit.count < DX12_SHADOW_CSM_CASCADES &&
		constants.cShadowView0[2] == DX12_SHADOW_FILTER_PCSS && constants.cSunRadiance[3] > 0.f &&
		!( leanLighting.IsValid() && leanLighting.GetBool() );
	for ( int chart = 0; chart < fit.count + int( contactTile ); ++chart )
	{
		VPROF_BUDGET( "ShadowMapsDX12::BuildSun.Cascade", "Shadowmaps" );
		const bool contact = chart == fit.count;
		const int i = contact ? DX12_SHADOW_CSM_CASCADES - 1 : chart;
		const ShadowCsmCascade_t &fitted = fit.cascades[contact ? 0 : i];
		// No receiver of this view is as far as the first one that can sample the cascade, so it is never sampled. Its
		// cache stays untouched and its packet entry wholly zero (absent).
		if ( fitted.sampledFrom>data.receiverMaxDepth ) continue;
		VMatrix clip, clipToWorld; CViewSetup lightView; float depth[4],matrix[16];
		// Keep the slab stable as the eye moves. Its near plane lies 128-160 units
		// toward the sun, and its far plane coincides with the ordinary chart.
		const float lo = contact ? floorf( DotProduct( data.receiver.origin, travel ) / 32.f ) * 32.f - 128.f : fit.depthLo;
		SunProjection(lo,fit.depthHi,fitted.center,fitted.halfExtent,travel,basisX,basisY,g_ShadowRes.csm,g_ShadowRes.csmUseful,clip,clipToWorld,lightView,depth);
		CopyMatrix(clip,matrix);
		int x=(i&1)*g_ShadowRes.csm,y=(i/2)*g_ShadowRes.csm;
		ShadowCasterVolume_t volume; if ( !ExtractVolume(clip,volume,&clipToWorld) ) return false;
		AddReportVolume(data,-1-i,volume);
		ShadowCache_t &cache=cascade.caches[i];
		// Only the casters whose shadow reaches a receiver the cascade's square holds, down to the deepest receiver of
		// the fit; the first cascade also serves the viewmodel.
		Vector receivers[8];
		int receiverCount=4;
		for ( int k=0;k<4;++k )
			receivers[k]=fitted.center+basisX*((k&1)?fitted.halfExtent:-fitted.halfExtent)+
				basisY*((k&2)?fitted.halfExtent:-fitted.halfExtent)+travel*fit.depthHi;
		for ( int k=0;k<4 && i==0;++k )
			receivers[receiverCount++]=data.receiver.origin+basisX*((k&1)?kReceiverEyeRadius:-kReceiverEyeRadius)+
				basisY*((k&2)?kReceiverEyeRadius:-kReceiverEyeRadius)+travel*kReceiverEyeRadius;
		BuildSunCasterCull(data.casterCull,receivers,receiverCount,travel,basisX,basisY,
			kReceiverMargin+2*DX12_SHADOW_GUARD_TEXELS*depth[2]);
		data.cullCasters=true;
		CollectLocalFaceCasters(data,volume);
		const bool admitGrass = data.kind == SHADOWMAP_VIEW_MAIN && ( contact ? 0 : chart ) < r_detail_shadow_cascades.GetInt();
		const uint32 grass = admitGrass ? DetailObjectSystem()->AddGpuCasterVolume( volume, data.receiver.origin ) : 0;
		const bool billboards = grass || DetailObjectSystem()->HasShadowCasters( volume, true );
		const bool dynamic = AnyReceivedCaster( data );
		const uint32 detailGeneration = grass ? grass : ( billboards ? data.detail.m_nGeneration : 0 );
		const SunCascadeFit_t &previous = cascade.fits[i];
		const bool sameBase = cache.valid && !cache.pending && previous.valid &&
			cache.staticGeneration == g_StaticGeneration && cache.skyRegion == data.sunSkyRegion &&
			previous.propRevision == propRevision && previous.contact == contact &&
			previous.depthLo == lo && previous.depthHi == fit.depthHi &&
			( r_shadowmap_csm_ring.GetBool() || !cascade.storage[i].ring.Active() ) &&
			!memcmp( cache.depth, depth, sizeof( depth ) );
		const bool rebuild = !sameBase || memcmp( cache.matrix, matrix, sizeof( matrix ) );
		CascadeScroll_t scroll;
		const bool translate = scrollMode == 1 && sameBase && rebuild &&
			propRevision == ClientLeafSystem()->StaticCasterRevision() &&
			PlanCascadeScroll( cache, matrix, g_ShadowRes.csm, scroll );
		if ( !rebuild && ReuseCommittedChart(data,cache,cascade.work,0,billboards,detailGeneration) )
		{
			if ( cache.committedFrame!=gpGlobals->framecount ) ++data.stats.crossFrameReusedSunCharts;
		}
		else
		{
			StartChart(cache,matrix,depth,lightView,volume,rebuild,dynamic,billboards,detailGeneration,0);
			cache.pendingSkyRegion=data.sunSkyRegion;
			if ( !WritableSunTarget(data,cascade.work,atlasSize,cascade.caches,4) ) return Fail(SHADOWMAP_ERR_RESIDENCY);
			CaptureChartContent(data,cache,cascade.work);
		}
		{
			CMatRenderContextPtr pRenderContext( materials );
			static const char *const cascadeNames[] = {
				"Sun shadow cascade 0", "Sun shadow cascade 1", "Sun shadow cascade 2", "Sun shadow cascade 3"
			};
			static_assert( ARRAYSIZE( cascadeNames ) == DX12_SHADOW_CSM_CASCADES );
			PIXEVENT( pRenderContext, contact ? "Sun contact shadow tile" : cascadeNames[i] );
			if ( !RenderChart( data, cache, cascade.clean, cascade.work, x, y, g_ShadowRes.csm, &cascade.rigid,
				atlasSize, atlasSize, kCascadeTargetNames[2], -1 - i, 0, translate ? &scroll : nullptr,
				&cascade.storage[i] ) ) return false;
		}
		if ( cache.pending && cache.pendingReady )
		{
			cascade.volumes[i]=cache.pendingVolume;
			cascade.fits[i].valid=true; cascade.fits[i].depthLo=lo; cascade.fits[i].depthHi=fit.depthHi;
			cascade.fits[i].propRevision = propRevision;
			cascade.fits[i].contact = contact;
			CommitChart(data,cache,-1-i);
		}
		if ( cache.pending ) ++data.stats.deferredCharts;
		if ( cache.valid )
		{
			if ( contact )
			{
				// Publish the near plane in first-cascade depth, not a fourth
				// receiver cascade. The two orthographic charts share depth 1.
				const float *baseDepth = constants.cShadowDepthRecords[0];
				if ( constants.cCascadeRects[0][2] )
					constants.cSunBasisY[3] = ( lo - fit.depthLo ) / ( baseDepth[1] - baseDepth[0] );
				continue;
			}
			memcpy(constants.cSunWorldToClip[i],cache.matrix,sizeof(cache.matrix));
			memcpy(constants.cShadowDepthRecords[i],cache.depth,sizeof(cache.depth));
			constants.cCascadeRects[i][0]=x; constants.cCascadeRects[i][1]=y; constants.cCascadeRects[i][2]=g_ShadowRes.csm;
			anyCascade=true;
		}
		else ++data.stats.initializingCharts;
	}
	if ( anyCascade )
	{
		data.Lease( cascade.work );
		data.packet.cascadeAtlasTarget=cascade.work; constants.cShadowView1[3]|=DX12_SHADOW_VIEW_CSM_VALID;
	}
	MainSunCascades_t &main=g_MainSunCascades;
	main.frame=gpGlobals->framecount; main.target=data.packet.cascadeAtlasTarget; main.fadeEnd=fit.fadeEnd; main.fadeStart=fit.fadeStart;
	memcpy(main.slopeBias,constants.cCascadeSplits,sizeof(main.slopeBias)); memcpy(main.depthBias,constants.cCascadeBlend,sizeof(main.depthBias));
	memcpy(main.depth,constants.cShadowDepthRecords,sizeof(main.depth));
	memcpy(main.worldToClip,constants.cSunWorldToClip,sizeof(main.worldToClip)); memcpy(main.rects,constants.cCascadeRects,sizeof(main.rects));
	return true;
}

#ifdef _DEBUG
Vector ProjectionUvDepth( const VMatrix &clip, const Vector &point )
{
	float w=clip[3][0]*point.x+clip[3][1]*point.y+clip[3][2]*point.z+clip[3][3];
	float x=clip[0][0]*point.x+clip[0][1]*point.y+clip[0][2]*point.z+clip[0][3];
	float y=clip[1][0]*point.x+clip[1][1]*point.y+clip[1][2]*point.z+clip[1][3];
	float z=clip[2][0]*point.x+clip[2][1]*point.y+clip[2][2]*point.z+clip[2][3];
	return Vector(0.5f+0.5f*x/w,0.5f-0.5f*y/w,z/w);
}

// These checks exercise the same uncapped BSP/RLE and residency algorithms used
// by the renderer, without engine rendering state or baked/shader radiance.
void CameraPvsSelectionSelfCheck()
{
	unsigned char decoded[4]={};
	const unsigned char encoded[]={5,0,2,128};
	Assert(CShadowCameraPvs::DecodeRow(encoded,4,0,decoded,4));
	Assert(decoded[0]==5 && decoded[1]==0 && decoded[2]==0 && decoded[3]==128);
	Assert(!CShadowCameraPvs::DecodeRow(encoded,3,0,decoded,4));
	const unsigned char zeroRun[]={0,0}, oversizedRun[]={0,5};
	Assert(!CShadowCameraPvs::DecodeRow(zeroRun,2,0,decoded,4));
	Assert(!CShadowCameraPvs::DecodeRow(oversizedRun,2,0,decoded,4));
	Assert(!CShadowCameraPvs::DecodeRow(encoded,4,-1,decoded,4));
	Assert(!CShadowCameraPvs::DecodeRow(encoded,4,4,decoded,4));

	CShadowCameraPvs pvs;
	pvs.planes.SetCount(2); pvs.nodes.SetCount(2); pvs.leafClusters.SetCount(3);
	for ( int i=0;i<2;++i ) { pvs.planes[i].normal.Init(1,0,0); pvs.planes[i].dist=i ? -64.0f : 0.0f; pvs.nodes[i].planenum=i; }
	pvs.nodes[0].children[0]=-1; pvs.nodes[0].children[1]=1;
	pvs.nodes[1].children[0]=-2; pvs.nodes[1].children[1]=-3;
	pvs.leafClusters[0]=0; pvs.leafClusters[1]=-1; pvs.leafClusters[2]=1;
	pvs.visibility.SetCount(22); memset(pvs.visibility.Base(),0,22);
	const int clusterCount=2, firstRow=20, secondRow=21;
	memcpy(pvs.visibility.Base(),&clusterCount,4);
	memcpy(pvs.visibility.Base()+4,&firstRow,4); memcpy(pvs.visibility.Base()+12,&secondRow,4);
	pvs.visibility[20]=1; pvs.visibility[21]=2;
	Assert(pvs.Validate());
	CUtlVector<unsigned char> nearClusters, farClusters, boundaryClusters, emptyClusters, finiteClusters;
	pvs.BuildLightClusters(Vector(32,0,0),0,vec3_origin,vec3_origin,false,nearClusters);
	pvs.BuildLightClusters(Vector(-96,0,0),1,vec3_origin,vec3_origin,false,farClusters);
	pvs.BuildLightClusters(vec3_origin,-1,vec3_origin,vec3_origin,false,boundaryClusters);
	pvs.BuildLightClusters(Vector(-32,0,0),-1,vec3_origin,vec3_origin,false,emptyClusters);
	pvs.BuildLightClusters(Vector(-32,0,0),-1,Vector(-96,-8,-8),Vector(-16,8,8),true,finiteClusters);
	Assert(boundaryClusters[0]==1 && emptyClusters[0]==0 && finiteClusters[0]==2);
	pvs.UpdateCamera(Vector(32,0,0));
	Assert(pvs.Eligible(nearClusters) && !pvs.Eligible(farClusters) && pvs.Eligible(boundaryClusters) && pvs.Eligible(emptyClusters));
	pvs.UpdateCamera(Vector(48,0,0)); // Cached cluster row.
	Assert(!pvs.Eligible(farClusters));
	pvs.UpdateCamera(Vector(-96,0,0));
	Assert(!pvs.Eligible(nearClusters) && pvs.Eligible(farClusters) && pvs.Eligible(finiteClusters));
	pvs.UpdateCamera(Vector(-8,0,0)); // Solid eye recovers neighboring valid cluster.
	Assert(pvs.Eligible(nearClusters) && !pvs.Eligible(farClusters));
	pvs.UpdateCamera(Vector(-32,0,0)); // Fully solid: conservative all-visible.
	Assert(pvs.Eligible(nearClusters) && pvs.Eligible(farClusters));
	pvs.UpdateCamera(vec3_origin); // Plane boundary union, not a dropped eye.
	Assert(pvs.Eligible(boundaryClusters));
	pvs.nodes[1].children[1]=0; Assert(!pvs.Validate()); // Cycle.
	pvs.nodes[1].children[1]=INT_MIN; Assert(!pvs.Validate()); // Invalid negative leaf, no signed overflow.
	pvs.nodes[1].children[1]=-3;
	pvs.visibility[21]=0; Assert(!pvs.Validate()); // Truncated row.
	pvs.visibility[21]=2;
	int badOffset=19; memcpy(pvs.visibility.Base()+4,&badOffset,4); Assert(!pvs.Validate());
	memcpy(pvs.visibility.Base()+4,&firstRow,4); Assert(pvs.Validate());
	pvs.visibility.RemoveAll(); Assert(pvs.Validate());
	pvs.UpdateCamera(Vector(32,0,0)); Assert(pvs.Eligible(farClusters)); // Standard absent vis.
	pvs.Clear();
	// A deep valid tree must never recurse or impose a leaf-list cap.
	pvs.planes.SetCount(1); pvs.planes[0].normal.Init(1,0,0); pvs.planes[0].dist=0;
	pvs.nodes.SetCount(2048); pvs.leafClusters.SetCount(2); pvs.leafClusters[0]=0; pvs.leafClusters[1]=1;
	for ( int n=0;n<pvs.nodes.Count();++n )
	{
		pvs.nodes[n].planenum=0; pvs.nodes[n].children[0]=-1;
		pvs.nodes[n].children[1]=n+1<pvs.nodes.Count() ? n+1 : -2;
	}
	Assert(pvs.Validate()); // No-vis still validates every tree node.
	pvs.visibility.SetCount(22); memset(pvs.visibility.Base(),0,22);
	memcpy(pvs.visibility.Base(),&clusterCount,4);
	memcpy(pvs.visibility.Base()+4,&firstRow,4); memcpy(pvs.visibility.Base()+12,&secondRow,4);
	pvs.visibility[20]=1; pvs.visibility[21]=2; Assert(pvs.Validate());
	pvs.BuildLightClusters(vec3_origin,-1,Vector(-1,-1,-1),Vector(1,1,1),true,finiteClusters);
	Assert(finiteClusters[0]==3); // Must reach the far leaf, past any 256-leaf/node cap.

	Assert(fabsf(ShadowLocalProximityScore(vec3_origin,Vector(10,0,0),true,1)-0.1f)<0.000001f);
	Assert(ShadowLocalProximityScore(vec3_origin,vec3_origin,true,1)==1);
	Assert(ShadowLocalProximityScore(vec3_origin,Vector(1,0,0),false,1)==0);
	Assert(ShadowLocalProximityScore(vec3_origin,Vector(1,0,0),true,0)==0);
	struct RegressionLocal { float score, overlayWeight; bool resident, desired; };
	CUtlVector<RegressionLocal> locals; locals.SetCount(8);
	CUtlVector<ShadowLightRank_t> ranks; ranks.SetCount(8);
	CUtlVector<float> freeSeconds; freeSeconds.EnsureCapacity(8);
	auto reset=[&]()
	{
		for ( int i=0;i<8;++i )
		{
			locals[i].score=i<4 ? 1.0f : 0.0f; locals[i].resident=i<4;
			locals[i].desired=i<4; locals[i].overlayWeight=i<4 ? 1.0f : 0.0f;
		}
	};
	auto tick=[&](float delta,int cap,float fade,bool instant=false)
	{
		for ( int i=0;i<8;++i ) { ranks[i].relevantIndex=i; ranks[i].lightId=i; ranks[i].score=locals[i].score; }
		ranks.Sort(LightRankCompare);
		const int limit=cap<0 ? 0 : cap ? cap : locals.Count();
		ShadowHybridChoose(locals,ranks,limit,instant);
		uint32 demotions=0,promotions=0;
		ShadowHybridRetire(locals,ranks,limit,instant,fade*0.5f,delta,freeSeconds,demotions);
		ShadowHybridPromote(locals,ranks,instant,fade*0.5f,freeSeconds,promotions);
		int residents=0;
		for ( int i=0;i<8;++i ) { if ( locals[i].resident ) ++residents; Assert(locals[i].overlayWeight>=0 && locals[i].overlayWeight<=1); }
		Assert(residents<=limit);
	};
	reset();
	CViewSetup nearestBefore,nearestAfter; nearestBefore.origin=nearestAfter.origin=vec3_origin;
	nearestBefore.angles=vec3_angle; nearestAfter.angles=Vector(75,180,0);
	for ( int i=0;i<8;++i ) locals[i].score=ShadowLocalProximityScore(nearestBefore.origin,Vector((i+1)*10,0,0),true,1);
	tick(0,4,0.5f,true);
	for ( int i=0;i<8;++i ) Assert(locals[i].resident==(i<4));
	for ( int i=0;i<8;++i ) locals[i].score=ShadowLocalProximityScore(nearestAfter.origin,Vector((i+1)*10,0,0),true,1);
	tick(0,4,0.5f,HybridCameraCut(nearestBefore.origin,nearestAfter.origin));
	for ( int i=0;i<8;++i ) Assert(locals[i].resident==(i<4) && locals[i].desired==(i<4));
	nearestAfter.origin.Init(75,0,0);
	for ( int i=0;i<8;++i ) locals[i].score=ShadowLocalProximityScore(nearestAfter.origin,Vector((i+1)*10,0,0),true,1);
	tick(0,4,0.5f,HybridCameraCut(nearestBefore.origin,nearestAfter.origin));
	for ( int i=0;i<8;++i ) Assert(locals[i].desired==(i>=4)); // Movement, not pitch/yaw, changes priority.
	reset();
	locals[4].score=1.24f; tick(0,4,0.5f); Assert(!locals[4].desired); // 25% priority hysteresis.
	locals[4].score=1.26f; tick(0,4,0.5f); Assert(locals[4].desired && !locals[3].desired);
	reset();
	for ( int i=0;i<8;++i ) locals[i].score=i<4 ? 0.0f : 1.0f;
	tick(0.125f,4,0.5f);
	for ( int i=0;i<4;++i ) Assert(locals[i].resident && locals[i].overlayWeight==0.5f);
	CViewSetup beforeTurn,afterTurn; beforeTurn.origin=afterTurn.origin=vec3_origin;
	beforeTurn.angles=vec3_angle; afterTurn.angles=Vector(75,180,0);
	beforeTurn.fov=90; afterTurn.fov=120; beforeTurn.m_bOrtho=false; afterTurn.m_bOrtho=true;
	tick(0,4,0.5f,HybridCameraCut(beforeTurn.origin,afterTurn.origin));
	for ( int i=0;i<4;++i ) Assert(locals[i].resident && locals[i].overlayWeight==0.5f);
	tick(0.125f,4,0.5f);
	for ( int i=0;i<8;++i ) Assert(locals[i].resident==(i>=4) && locals[i].overlayWeight==0);
	tick(0.125f,4,0.5f);
	for ( int i=4;i<8;++i ) Assert(locals[i].overlayWeight==0.5f);
	tick(0.125f,4,0.5f);
	for ( int i=4;i<8;++i ) Assert(locals[i].overlayWeight==1); // Four-light exchange completes in 500ms.
	reset(); for ( int i=0;i<8;++i ) locals[i].score=i<4 ? 0.0f : 1.0f;
	tick(0.5f,4,0.5f); // A crossing frame consumes delta once, no extra frame/ramp.
	for ( int i=0;i<8;++i ) Assert(locals[i].resident==(i>=4) && locals[i].overlayWeight==(i>=4 ? 1.0f : 0.0f));
	reset(); for ( int i=0;i<8;++i ) locals[i].score=i<4 ? 0.0f : 1.0f;
	tick(0.125f,4,0.5f);
	for ( int i=0;i<8;++i ) locals[i].score=i<4 ? 1.0f : 0.0f;
	tick(0.0625f,4,0.5f);
	for ( int i=0;i<4;++i ) Assert(locals[i].resident && locals[i].overlayWeight==0.75f); // Reversal from current weight.
	reset(); locals[0].score=0; locals[4].score=1;
	tick(0,0,0); Assert(!locals[0].resident && locals[4].resident); // Cap zero does not bypass PVS/style eligibility.
	reset(); tick(0,2,0.5f);
	Assert(locals[0].resident && locals[1].resident && !locals[2].resident && !locals[3].resident);
	tick(0,-1,0.5f); for ( int i=0;i<8;++i ) Assert(!locals[i].resident && locals[i].overlayWeight==0); // Disable.
	reset(); for ( int i=0;i<8;++i ) locals[i].score=i<4 ? 0.0f : 1.0f;
	tick(0,4,0); for ( int i=0;i<8;++i ) Assert(locals[i].resident==(i>=4) && locals[i].overlayWeight==(i>=4 ? 1.0f : 0.0f));
	reset(); locals[4].score=2; tick(0,4,0.5f,true);
	Assert(locals[4].resident && locals[4].overlayWeight==1 && !locals[3].resident); // Positional cut.
	reset(); locals[0].resident=false; locals[0].overlayWeight=0;
	tick(0.125f,4,0.5f); Assert(locals[0].resident && locals[0].overlayWeight==0.5f); // Cold free slot half-ramp.
	Msg("Shadowmaps: camera PVS/RLE/proximity/parallel-500ms/reversal/cap/zero-fade assertions completed\n");
}

void HybridSelectionSelfCheck()
{
	CViewSetup beforeCut,afterCut; beforeCut.origin=afterCut.origin=vec3_origin;
	beforeCut.angles=afterCut.angles=vec3_angle; beforeCut.fov=afterCut.fov=90;
	beforeCut.m_bOrtho=afterCut.m_bOrtho=false;
	Assert(!HybridCameraCut(beforeCut.origin,afterCut.origin));
	afterCut.origin.x=255; Assert(!HybridCameraCut(beforeCut.origin,afterCut.origin));
	afterCut.origin.x=256; Assert(HybridCameraCut(beforeCut.origin,afterCut.origin));
	afterCut.origin=vec3_origin; afterCut.angles.y=180; Assert(!HybridCameraCut(beforeCut.origin,afterCut.origin));
	afterCut.angles=vec3_angle; afterCut.fov=105; Assert(!HybridCameraCut(beforeCut.origin,afterCut.origin));
	afterCut.m_bOrtho=true; Assert(!HybridCameraCut(beforeCut.origin,afterCut.origin));
	// A work slot released to the page returns to the free list and drops the chart's pixels.
	LocalLight_t retiring;
	retiring.slot[0]=7; g_WorkPage.capacity=MAX(g_WorkPage.capacity,8);
	g_WorkSlotsFree.RemoveAll();
	ReleaseWorkSlot(retiring,0);
	Assert(retiring.slot[0]==-1 && !retiring.cache[0].valid && g_WorkSlotsFree.Count()==1);
	g_WorkSlotsFree.RemoveAll();
	Assert(HybridNonnegativeSetting("0",4)==0);
	Assert(HybridNonnegativeSetting("-1",4)==4);
	Assert(HybridNonnegativeSetting("nan",4)==4);
	Assert(HybridNonnegativeSetting("junk",4)==4);
	Assert(HybridNonnegativeSetting("4junk",4)==4);
	ShadowLightRank_t a={}, b={}; a.score=b.score=1; a.lightId=3; b.lightId=4;
	Assert(LightRankCompare(&a,&b)<0 && LightRankCompare(&b,&a)>0);
	Msg("Shadowmaps: hybrid settings/tie/positional-cut/retirement assertions completed\n");
}

void ProjectionSelfCheck()
{
	HybridSelectionSelfCheck();
	CameraPvsSelectionSelfCheck();
	dworldlight_t light; memset(&light,0,sizeof(light)); light.type=emit_point;
	const float core=18.0f/512.0f;
	for ( int face=0;face<6;++face )
	{
		Vector f,u,r; ShadowMapScene_CubeFaceBasis(face,f,u,r);
		VMatrix view,projection,clip; float t;
		ShadowMapScene_LocalFaceMatrices(light,face,0.1f,100,512,476,view,projection,clip,t);
		Vector center=ProjectionUvDepth(clip,f*10);
		Assert(fabsf(center.x-0.5f)<0.00001f && fabsf(center.y-0.5f)<0.00001f);
		Assert(fabsf(ProjectionUvDepth(clip,f*0.1f).z)<0.00001f);
		Assert(fabsf(ProjectionUvDepth(clip,f*100).z-1)<0.00001f);
		Assert(ShadowMapScene_SelectCubeFace(f)==face);
		for ( int axis=0;axis<2;++axis ) for ( int sign=-1;sign<=1;sign+=2 )
		{
			Vector basis=axis?u:r;
			Vector corePoint=ProjectionUvDepth(clip,(f+basis*sign)*10);
			float edge=axis?corePoint.y:corePoint.x;
			float expected=(axis?-sign:sign)<0?core:1-core;
			AssertMsg(fabsf(edge-expected)<0.00001f,"cube logical core fits useful square");
			Vector guardPoint=ProjectionUvDepth(clip,(f+basis*(sign*t))*10);
			edge=axis?guardPoint.y:guardPoint.x;
			expected=(axis?-sign:sign)<0?0:1;
			AssertMsg(fabsf(edge-expected)<0.00001f,"cube rendered guard edge");
			Vector seam=f+basis*(sign*1.001f);
			int neighbor=ShadowMapScene_SelectCubeFace(seam);
			Assert(neighbor!=face);
			VMatrix neighborView,neighborProjection,neighborClip; float neighborTan;
			ShadowMapScene_LocalFaceMatrices(light,neighbor,0.1f,100,512,476,neighborView,neighborProjection,neighborClip,neighborTan);
			Vector uv=ProjectionUvDepth(neighborClip,seam*10),nf,nu,nr;
			ShadowMapScene_CubeFaceBasis(neighbor,nf,nu,nr);
			Vector recovered=nf+nr*((uv.x-0.5f)*2*neighborTan)+nu*((0.5f-uv.y)*2*neighborTan);
			VectorNormalize(recovered); VectorNormalize(seam);
			AssertMsg(DotProduct(recovered,seam)>0.99999f,"neighbor chart seam ray round trip");
			Assert(uv.x>=core-0.001f && uv.x<=1-core+0.001f && uv.y>=core-0.001f && uv.y<=1-core+0.001f);
		}
	}
	Assert(ShadowMapScene_SelectCubeFace(Vector(1,1,1))==0);
	Assert(ShadowMapScene_SelectCubeFace(Vector(0,1,1))==2);
	Vector travel(0.70710678f,0,-0.70710678f),x,y;
	ShadowMapScene_SunBasis(travel,x,y);
	for ( int map=0;map<2;++map )
	{
		int S=map?4096:2048,U=map?4060:2012;
		float rendered=ShadowMapScene_RenderedOrthoHalfExtent(64,S,U);
		VMatrix view,projection,clip;
		ShadowMapScene_BuildViewMatrix(vec3_origin,travel,y,view);
		ShadowMapScene_BuildOrtho(rendered,rendered,0.1f,100,projection); MatrixMultiply(projection,view,clip);
		Vector center=ProjectionUvDepth(clip,travel*10);
		Assert(fabsf(center.x-0.5f)<0.00001f && fabsf(center.y-0.5f)<0.00001f);
		Assert(fabsf(ProjectionUvDepth(clip,travel*0.1f).z)<0.00001f && fabsf(ProjectionUvDepth(clip,travel*100).z-1)<0.00001f);
		for ( int axis=0;axis<2;++axis ) for ( int sign=-1;sign<=1;sign+=2 )
		{
			Vector basis=axis?y:x;
			Vector corePoint=ProjectionUvDepth(clip,travel*10+basis*(sign*64));
			Vector guardPoint=ProjectionUvDepth(clip,travel*10+basis*(sign*rendered));
			float expected=(axis?-sign:sign)<0?18.0f/S:1-18.0f/S;
			Assert(fabsf((axis?corePoint.y:corePoint.x)-expected)<0.00001f);
			expected=(axis?-sign:sign)<0?0:1;
			Assert(fabsf((axis?guardPoint.y:guardPoint.x)-expected)<0.00001f);
		}
	}
	Msg("Shadowmaps: numerical projection assertions completed\n");
}
#endif


void BuildLocalInfluence( LocalLight_t &local )
{
	ShadowMapScene_LocalInfluence( local.world, g_State.worldMins, g_State.worldMaxs, local.influence );
	// The sidecar bakes the entire contribution beyond this sphere. An authored radius of zero
	// can yield a map-sized attenuation cone, but the shader's runtime window is exactly zero there.
	// Bound only the broad phase: keep the projection, resolution selection and caster planes intact.
	if ( local.cullRadius > 0 && local.cullRadius < local.influence.zFar )
	{
		const float reach = local.cullRadius + kReceiverEyeRadius;
		const Vector extent( reach, reach, reach );
		VectorMax( local.influence.mins, local.world.origin - extent, local.influence.mins );
		VectorMin( local.influence.maxs, local.world.origin + extent, local.influence.maxs );
	}
}

void WriteDynamicLight( LocalLight_t &local, const DeferredLight_t &src )
{
	MapLight::WriteRecords( src, local.world, local.selected );
	local.cullRadius = src.runtimeRadius > 0 ? src.runtimeRadius : src.radius;
	local.dynamic=true; local.castShadow=src.shadow; local.volumetric=src.volumetric; local.bakedLightIndex=0xffffffffu; local.overlayWeight=1;
	BuildLocalInfluence( local );
	local.faceCount=local.influence.cube ? 6 : 1;
}
bool DynamicGeometryChanged( const LocalLight_t &local, const DeferredLight_t &src )
{
	Vector forward; AngleVectors( src.angles, &forward );
	const emittype_t type=src.spot ? emit_spotlight : emit_point;
	const float stop=cosf( DEG2RAD( ShadowMap_SpotInnerConeDegrees( src.innerCone, src.outerCone ) ) ), stop2=cosf( DEG2RAD( src.outerCone ) );
	return !local.dynamic || local.world.type!=type || local.world.origin!=src.origin || local.world.normal!=forward ||
		local.cullRadius != ( src.runtimeRadius > 0 ? src.runtimeRadius : src.radius ) ||
		local.world.radius!=src.radius || local.world.stopdot!=stop || local.world.stopdot2!=stop2;
}
int DynamicFaceCount( const DeferredLight_t &src )
{
	dworldlight_t world;
	memset( &world, 0, sizeof(world) );
	Vector forward; AngleVectors( src.angles, &forward );
	world.origin=src.origin; world.normal=forward; world.type=src.spot ? emit_spotlight : emit_point;
	world.stopdot2=cosf( DEG2RAD( src.outerCone ) ); world.radius=src.radius;
	ShadowMapInfluenceVolume_t influence;
	ShadowMapScene_LocalInfluence( world, g_State.worldMins, g_State.worldMaxs, influence );
	return influence.cube ? 6 : 1;
}
int ProjectedId( const ProjectedLightDX12 &row )
{
	return row.reservedSlot < 0 ? ( 0x40000000 | row.handle ) : ( 0x20000000 | row.reservedSlot );
}
void SetDynamicLightsInternal( bool updateEditors )
{
	// Client-thread scratch persists across view publications.
	static CUtlVector<unsigned char> keep;
	static CUtlVector<int> added;
	added.RemoveAll();
	DeferredLight_t projected[DX12_PBR_MAX_PROJECTED_LIGHTS]{};
	int rows[DX12_PBR_MAX_PROJECTED_LIGHTS], n = 0;
	for ( int i = 0; i < g_ProjectedCount; ++i )
	{
		const ProjectedLightDX12 &row = g_ProjectedRows[i];
		if ( !row.cookie ) continue;
		rows[n] = i;
		DeferredLight_t &src = projected[n++];
		src.id = ProjectedId( row );
		src.origin.Init( row.light.origin[0], row.light.origin[1], row.light.origin[2] );
		VectorAngles( row.forward, row.up, src.angles );
		src.intensity = 0;
		src.color.Init();
		src.radius = row.light.farZ;
		src.spot = true;
		src.shadow = row.castShadows;
		src.volumetric = ( row.light.reserved & DX12_VOLUMETRIC_LIGHT_ENABLED ) != 0;
		float tangent = sqrtf( row.tanHalfH * row.tanHalfH + row.tanHalfV * row.tanHalfV );
		src.innerCone = src.outerCone = MIN( 88.0f, RAD2DEG( atanf( tangent ) ) );
	}
	const int editors=updateEditors ? g_EditorLights.Count() : 0;
	auto source = [&]( int i ) -> const DeferredLight_t & { return i < editors ? g_EditorLights[i] : projected[i-editors]; };
	keep.SetCount( g_Dynamic.Count() );
	if ( keep.Count() ) memset( keep.Base(), 0, keep.Count() );
	if ( !updateEditors )
		for ( int d=0; d<g_Dynamic.Count(); ++d ) keep[d]=g_Dynamic[d].projectedRow<0;
	for ( int i = 0; i < editors + n; ++i )
	{
		const DeferredLight_t &src = source( i );
		if ( src.directional ) continue;
		int existing=-1;
		for ( int d=0; d<g_Dynamic.Count(); ++d )
		{
			if ( keep[d] ) continue;
			if ( g_Dynamic[d].dynamic && g_Dynamic[d].world.owner==src.id ) { existing=d; break; }
		}
		if ( existing<0 ) { added.AddToTail( i ); continue; }
		keep[existing]=1;
		LocalLight_t &local=g_Dynamic[existing];
		const int faces=DynamicFaceCount( src );
		const bool geometry=DynamicGeometryChanged( local, src );
		if ( local.faceCount!=faces )
		{
			ReleaseOwnerSlots( existing|kDynamicOwnerBit );
			for ( int f=faces; f<6; ++f ) ReleaseStaticChart( local, f );
		}
		WriteDynamicLight( local, src );
		if ( geometry )
		{
			local.projectionNear=local.projectionFar=0;
			for ( int f=0; f<6; ++f ) { local.cache[f].valid=false; local.staticChart[f].dirty=true; }
		}
	}
	// LocalLight_t is not copyable: remove dropped lights in place (CUtlVector shifts by memmove) and append new ones.
	for ( int d=0; d<g_Dynamic.Count(); ++d )
	{
		if ( !keep[d] )
		{
			ReleaseOwnerSlots( d|kDynamicOwnerBit );
			for ( int f=0; f<6; ++f ) ReleaseStaticChart( g_Dynamic[d], f );
		}
	}
	for ( int d=g_Dynamic.Count()-1; d>=0; --d )
		if ( !keep[d] ) g_Dynamic.Remove( d );
	for ( int i=0; i<added.Count(); ++i )
		WriteDynamicLight( g_Dynamic[g_Dynamic.AddToTail()], source( added[i] ) );
	for ( int j = 0; j < n; ++j )
	{
		const ProjectedLightDX12 &row = g_ProjectedRows[rows[j]];
		for ( int d = 0; d < g_Dynamic.Count(); ++d )
		{
			LocalLight_t &local = g_Dynamic[d];
			if ( local.world.owner != projected[j].id ) continue;
			if ( local.ownerEntIndex != row.ownerEntIndex || local.requestedSide != row.requestedSide )
				local.cache[0].valid = false;
			const float previousCutoff = local.casterCutoff;
			local.projectedRow = rows[j];
			local.reservedSlot = row.reservedSlot;
			local.ownerEntIndex = row.ownerEntIndex;
			local.requestedSide = row.requestedSide;
			local.cullRadius = row.light.farZ;
			local.chartUp = row.up;
			local.chartNear = row.nearZ;
			local.chartTanH = row.tanHalfH;
			local.chartTanV = row.tanHalfV;
			local.mirrorDepthBias = row.depthBias;
			local.mirrorSlopeBias = row.slopeBias;
			local.casterCutoff = row.localPlayer ? r_flashlight_shadow_caster_dist.GetFloat() : 0;
			C_BasePlayer *player = C_BasePlayer::GetLocalPlayer();
			if ( player && local.casterCutoff > 0 )
				local.casterCutoff = MAX( local.casterCutoff, 16.f * local.world.origin.DistTo( player->EyePosition() ) );
			if ( previousCutoff != local.casterCutoff ) local.cache[0].valid = false;
			break;
		}
	}
	const int owners = g_Locals.Count() + g_Dynamic.Count();
	g_StaticJobs.EnsureCapacity( owners * 12 );
	g_StaticVictims.EnsureCapacity( owners );
}
struct EditorShadowRank_t { int index; float distance; };
int EditorShadowRankCompare( const EditorShadowRank_t *a, const EditorShadowRank_t *b )
{
	if ( a->distance<b->distance ) return -1;
	if ( a->distance>b->distance ) return 1;
	return a->index<b->index ? -1 : a->index>b->index ? 1 : 0;
}
int SelectedEditorShadowOwner()
{
	// Convert the map entity ordinal the editor selects to the published editor-light ID.
	return g_FrameEditorPreview ? LightEditor::Selected() + 1 : 0;
}
void UpdateDynamicShadowBudget( const Vector &eye )
{
	const float setting=HybridNonnegativeSetting( r_editor_lights_max_shadowed.GetString(), 8 );
	const int cap=!g_FrameShadowsEnabled ? 0 : setting>=INT_MAX ? INT_MAX : (int)setting;
	const int selected = cap > 0 ? SelectedEditorShadowOwner() : 0;
	static CUtlVector<EditorShadowRank_t> ranks; // Client-thread selection scratch.
	ranks.RemoveAll();
	for ( int i=0; i<g_Dynamic.Count(); ++i )
	{
		LocalLight_t &light=g_Dynamic[i];
		light.resident=false; light.desired=false; light.shadowRelevant=false; light.overlayWeight=1;
		if ( light.projectedRow >= 0 )
		{
			light.resident = light.desired = light.shadowRelevant = light.castShadow;
			continue;
		}
		light.score = ShadowLocalProximityScore( eye, light.world.origin, true, 1 );
		if ( !light.castShadow || cap<=0 || (g_FrameEditorPreview && !light.staticWanted) ) continue;
		const bool selectedLight = selected > 0 && light.world.owner == selected;
		const EditorShadowRank_t rank{ i, selectedLight ? -1.0f : ( light.world.origin - eye ).LengthSqr() };
		ranks.AddToTail( rank );
	}
	ranks.Sort( EditorShadowRankCompare );
	const int chosen=MIN( cap, ranks.Count() );
	for ( int i=0; i<chosen; ++i )
	{
		LocalLight_t &light=g_Dynamic[ranks[i].index];
		light.resident=true; light.desired=true; light.shadowRelevant=true;
	}
	for ( int i=0; i<g_Dynamic.Count(); ++i )
		if ( !g_Dynamic[i].resident && LocalHasSlots( g_Dynamic[i] ) ) ReleaseOwnerSlots( i|kDynamicOwnerBit );
}
// Main-thread selection precedes both legacy mirror binding and the first work-page allocation. Use the
// same winners in both receiver views. An overlay with a complete static chart can yield to a projector;
// all lights without that fallback compete at the normal priority, including the 25% residency hysteresis.
int g_WorkCellsNeeded = 0;

// Reserve half-sized cells first so a crowded view can't fill the atlas with a few full-size lights.
// Keep temporal history independent of the moving-caster ranking.
void SelectHighDetailStaticCharts( const Vector &eye, CUtlVector<ShadowLightRank_t> &ranks )
{
	int cells = g_StaticAtlas.cellsX[1] * g_StaticAtlas.cellsY[1];
	for ( int i = 0; i < g_Locals.Count() + g_Dynamic.Count(); ++i )
	{
		const int owner = i < g_Locals.Count() ? i : ( i - g_Locals.Count() ) | kDynamicOwnerBit;
		LocalLight_t &light = LightByOwner( owner );
		if ( !light.staticWanted ) continue;
		cells -= light.faceCount;
		if ( light.staticWantedLevel != 0 ) continue;
		light.staticWantedLevel = 1;
		float distance = light.staticDistanceSquared;
		if ( light.selectionAimValid )
			distance = MIN( distance, ( light.selectionAim - eye ).LengthSqr() );
		// Retain a warm face until a challenger is 25% closer in the proximity ranking.
		const float weight = light.staticChart[0].size == g_ShadowRes.local ? 1.25f * 1.25f : 1.f;
		ranks.AddToTail( ShadowLightRank_t{ owner, uint32( owner ), -distance / weight } );
	}
	// Leave space for every ordinary request before spending three additional cells per promoted face.
	int faces = cells / 3;
	if ( faces <= 0 ) return;
	ranks.Sort( LightRankCompare );
	for ( const ShadowLightRank_t &rank : ranks )
	{
		LocalLight_t &light = LightByOwner( rank.relevantIndex );
		if ( light.faceCount > faces ) continue;
		light.staticWantedLevel = 0;
		faces -= light.faceCount;
		if ( !faces ) break;
	}
}

void SelectWorkCharts( const CViewSetup &setup )
{
	// Main-thread scratch, reused for static proximity and then overlay selection.
	static CUtlVector<ShadowLightRank_t> ranks;
	ranks.RemoveAll();
	if ( g_ShadowRes.local > StaticSlotSize( 1 ) )
		SelectHighDetailStaticCharts( setup.origin, ranks );
	ranks.RemoveAll();
	g_WorkCellsNeeded = 0;
	g_WorkCellSize = g_ShadowRes.local;
	bool projectors = false;
	for ( int i = 0; i < g_Locals.Count() + g_Dynamic.Count(); ++i )
	{
		const int owner = i < g_Locals.Count() ? i : ( i - g_Locals.Count() ) | kDynamicOwnerBit;
		LocalLight_t &light = LightByOwner( owner );
		light.workSelected = light.resident;
		if ( !light.resident || light.reservedSlot >= 0 ) continue;
		projectors |= light.projectedRow >= 0;
		g_WorkCellsNeeded += light.faceCount;
		ranks.AddToTail( ShadowLightRank_t{ owner, uint32( owner ), light.score } );
	}
	// Use the selected tier for every moving caster. Prefer a denser grid over dropping lights
	// when the requested faces (including six per point light) cannot fit the largest page.
	const int band = BandSlotSize( g_ShadowRes );
	int available = WorkCapacity( g_ShadowRes.page, g_WorkCellSize, band );
	for ( int level = g_ShadowResLevel; g_WorkCellsNeeded > available && level > 0; )
	{
		g_WorkCellSize = kShadowResolution[--level].local;
		available = WorkCapacity( g_ShadowRes.page, g_WorkCellSize, band );
	}
	if ( g_WorkCellsNeeded <= available ) return;
	ShadowCasterVolume_t volume;
	const ShadowCasterVolume_t *frustum = SelectionFrustumVolume( setup, volume ) ? &volume : nullptr;
	const int selected = SelectedEditorShadowOwner();
	for ( ShadowLightRank_t &rank : ranks )
	{
		LocalLight_t &light = LightByOwner( rank.relevantIndex );
		// Keep the selected light's moving shadows even when projectors and other locals fill the work page.
		if ( selected > 0 && light.projectedRow < 0 && light.dynamic && light.world.owner == selected )
		{
			rank.score = FLT_MAX;
			continue;
		}
		if ( light.projectedRow >= 0 )
		{
			rank.score = ShadowLocalProximityScore( setup.origin, light.world.origin, true, 1 );
			if ( LocalEmitterFaced( light, frustum ) ) rank.score *= kSelectionFacedPriority;
			if ( LocalShadowsMovingCaster( light ) ) rank.score *= kSelectionMovingCasterPriority;
		}
		if ( light.slot[0] >= 0 ) rank.score *= 1.25f;
		bool fallback = projectors && light.staticWanted;
		for ( int f = 0; f < light.faceCount && fallback; ++f )
			fallback = light.staticChart[f].valid && light.staticChart[f].cell >= 0;
		// Preserve order within each tier without losing precision in the proximity scores.
		if ( fallback ) rank.score = -1.f / MAX( rank.score, FLT_MIN );
	}
	ranks.Sort( LightRankCompare );
	for ( const ShadowLightRank_t &rank : ranks )
	{
		LocalLight_t &light = LightByOwner( rank.relevantIndex );
		if ( light.faceCount <= available ) { available -= light.faceCount; continue; }
		light.workSelected = false;
		if ( LocalHasSlots( light ) ) ReleaseOwnerSlots( rank.relevantIndex );
	}
}

void AppendDynamicLights( CShadowViewData &data, const ShadowCasterVolume_t &receiverVolume, const CViewSetup &setup, ShadowMapReceiverViewKind_t kind )
{
	for ( int i=0; i<g_Dynamic.Count(); ++i )
	{
		LocalLight_t &light=g_Dynamic[i];
		light.relevant=light.world.radius<=0 || (BoxInVolume(receiverVolume,light.influence.mins,light.influence.maxs) && ShadowMapScene_VolumeIntersectsBox(light.influence,receiverVolume.m_vecMins,receiverVolume.m_vecMaxs));
		if ( light.relevant && light.world.radius>0 && kind!=SHADOWMAP_VIEW_VIEWMODEL && !setup.m_bOrtho && engine->IsOccluded(0,light.influence.mins,light.influence.maxs) )
			light.relevant=false;
		if ( !light.relevant ) continue;
		data.relevant.AddToTail( i|kDynamicOwnerBit );
		const bool shadowed = light.workSelected &&
			( light.projectedRow >= 0 ? data.projectedShadows : data.shadowsEnabled );
		data.realtimeLocals.AddToTail( shadowed );
		if ( shadowed ) ++data.stats.overlayLights;
	}
}

}

void ShadowMapsDX12_RasterSkyClip( IMatRenderContext &context, IMatRenderContextDX12 &native,
	const DX12ShadowSkyClip &clip, int size )
{
	context.PushRenderTargetAndViewport( clip.target, clip.target, 0, 0, size, size );
	native.ClearDepthRect( { 0, 0, size, size }, 0.f );
	DrawSkyDepthTriangles( context, clip.clipPositions, clip.vertexCount );
	context.PopRenderTargetAndViewport();
}

void ShadowMapsDX12_Init()
{
	ResolveLightingInterface(); ResetMapState();
}
void ShadowMapsDX12_Shutdown()
{
	if ( g_DeviceCallbacksRegistered )
	{
		materials->RemoveRestoreFunc(ShadowMapRestoreFunc);
		materials->RemoveReleaseFunc(ShadowMapReleaseFunc);
		g_DeviceCallbacksRegistered=false;
	}
	ShadowMapsDX12_LevelShutdown();
	for ( int i=0;i<g_ViewPool.Count();++i ) g_ViewPool[i]->Release();
	g_ViewPool.Purge(); g_ViewStack.Purge(); g_SpotlightBeams.Purge(); g_SpotlightPairs.Purge();
	g_DepthRestore.Shutdown();
	g_DepthResample.Shutdown();
	g_ShadowHistory.Shutdown();
	g_SkyDepth.Shutdown();
	g_RestoreSource = g_RestoreOffset = nullptr;
	g_RestoreWrap = nullptr;
	g_ResampleSource = g_ResampleTexel = g_ResampleRect = nullptr;
	g_ResampleBias = nullptr;
	g_RestoreVarGeneration = 0;
	g_PassMaterials = nullptr;
	g_Lighting=NULL; g_Highres=NULL; g_CasterDraw=nullptr;
	LightCullDX12::Shutdown();
}

struct MapLightSource_t { int sourceEntity, record; };
int MapLightSourceCompare( const MapLightSource_t *a, const MapLightSource_t *b ) { return a->sourceEntity-b->sourceEntity; }
// §8: cache classname and the presence/value of `_volumetric` for every admitted record whose sourceEntity is known.
// Walks the pristine BSP entity string once, counting blocks exactly like the baker's entity array (worldspawn is 0).
// Missing/malformed entity data or sourceEntity -1 leaves MAPLIGHT_UNKNOWN / absent: no authored opt-in, no pairing.
void ParseMapLightEntities( const CUtlVector<char> &bakedEntities, KeyValues *overrides )
{
	g_LightEntities.SetCount((int)g_State.lightCount);
	CUtlVector<MapLightSource_t> sources;
	for ( uint32 i=0;i<g_State.lightCount;++i )
	{
		g_LightEntities[i].classname=MAPLIGHT_UNKNOWN; g_LightEntities[i].volumetric=-1;
		if ( g_State.lights[i].sourceEntity<0 ) continue;
		MapLightSource_t &source=sources[sources.AddToTail()]; source.sourceEntity=g_State.lights[i].sourceEntity; source.record=(int)i;
	}
	if ( !sources.Count() ) return;
	sources.Sort(MapLightSourceCompare);
	char token[MAPKEY_MAXLENGTH], value[MAPKEY_MAXLENGTH];
	const char *data = bakedEntities.Count() ? bakedEntities.Base() : engine->GetMapEntitiesString();
	int next=0;
	for ( int entity=0; data && next<sources.Count(); ++entity )
	{
		data=MapEntity_ParseToken(data,token);
		if ( !data || token[0]!='{' ) break;
		for ( ; next<sources.Count() && sources[next].sourceEntity==entity; ++next )
		{
			MapLightEntity_t &info=g_LightEntities[sources[next].record];
			if ( !MapEntity_ExtractValue(data,"classname",value) ) continue;
			if ( !V_stricmp(value,"light") ) info.classname=MAPLIGHT_LIGHT;
			else if ( !V_stricmp(value,"light_spot") ) info.classname=MAPLIGHT_SPOT;
			else if ( !V_stricmp(value,"light_environment") || !V_stricmp(value,"light_directional") )
				info.classname=MAPLIGHT_DIRECTIONAL;
			else continue;
			if ( MapEntity_ExtractValue(data,"_volumetric",value) && value[0] ) info.volumetric=atoi(value)!=0 ? 1 : 0;
		}
		data=MapEntity_SkipToNextEntity(data,token);
	}
	for ( KeyValues *row = overrides->GetFirstTrueSubKey(); row; row = row->GetNextTrueSubKey() )
	{
		const bool added = LightOverrides::IsAdded( row );
		if ( !added && !row->FindKey( "_volumetric" ) ) continue;
		for ( int i = 0; i < sources.Count(); ++i )
		{
			if ( sources[i].sourceEntity != row->GetInt( "id" ) ) continue;
			MapLightEntity_t &info = g_LightEntities[sources[i].record];
			if ( added && info.classname == MAPLIGHT_UNKNOWN )
			{
				const char *name = row->GetString( "classname" );
				info.classname = !V_strcmp( name, "light" ) ? MAPLIGHT_LIGHT :
					!V_strcmp( name, "light_spot" ) ? MAPLIGHT_SPOT : MAPLIGHT_DIRECTIONAL;
			}
			info.volumetric = row->GetInt( "_volumetric", -1 );
		}
	}
}
static bool PrepareLightingMap( char *error, int bytes );

static bool PrepareOrdinaryLightingMap( char *error, int bytes )
{
	char name[MAX_PATH], path[MAX_PATH];
	V_StripExtension(g_MapName,name,sizeof(name));
	V_FixSlashes(name,'/');
	V_snprintf(path,sizeof(path),"%s%s.bsp",V_strnicmp(name,"maps/",5)==0 ? "" : "maps/",name);
	const int modelIndex=modelinfo->GetModelIndex(path);
	const model_t *world=modelIndex>=0 ? modelinfo->GetModel(modelIndex) : nullptr;
	if ( world ) modelinfo->GetModelBounds(world,g_State.worldMins,g_State.worldMaxs);
	RegisterDeviceCallbacks();
	return PrepareLightingMap(error,bytes);
}

static const char *PrepareLightRecords( const hlight::ManifestModeViewV7 &mode,
	CUtlVector<DX12LightingSelectedLight> &selected, const CUtlVector<uint8> &beamBytes,
	const hspot::Beam *&beams, uint32 &beamCount )
{
	static ConVarRef portalsOpenAll( "r_portalsopenall", true );
	if ( !portalsOpenAll.IsValid() ) return SHADOWMAP_ERR_CASTER_TRAVERSAL;
	if ( !mode.runtime ) return "No runtime lighting for this map mode";
	selected.SetCount( (int)mode.lightCount );
	for ( uint32 i = 0; i < mode.lightCount; ++i )
		if ( !ShadowMapScene_SelectedLightFromWorldLight( mode.lights[i], i, selected[i] ) )
			return SHADOWMAP_ERR_INVALID_METADATA;
	if ( beamBytes.Count() && !hspot::Validate( beamBytes.Base(), beamBytes.Count(), mode.lightCount, beams, beamCount ) )
		return SHADOWMAP_ERR_INVALID_METADATA ": invalid .hspot member; rebake with -restir_shadowmaps";
	return nullptr;
}

static void BindLightRecords( const CUtlVector<char> &bakedEntities, KeyValues *overrides )
{
	const hlight::ManifestModeViewV7 &mode = g_State.manifest.mode[g_State.selectedMode];
	g_State.lights = mode.lights;
	g_State.lightCount = mode.lightCount;
	g_State.sunLightIndex = g_Sun = mode.sunLightIndex;
	g_Locals.RemoveAll();
	g_BakedLightToLocal.SetCount((int)g_State.lightCount);
	for ( uint32 i=0;i<g_State.lightCount;++i ) g_BakedLightToLocal[i]=-1;
	for ( uint32 i=0;i<g_State.lightCount;++i )
	{
		const ShadowMapLightDiskV7 &disk=g_State.lights[i];
		const DX12LightingSelectedLight &selected = g_Selected[i];
		if ( selected.type!=DX12_SHADOW_LIGHT_SUN )
		{
			LocalLight_t &local=g_Locals[g_Locals.AddToTail()];
			local.world=ShadowMapToWorldLight(disk.light);
			local.cullRadius=disk.cullRadius;
			local.castShadow=(disk.flags&SHADOWMAP_LIGHT_CASTS_SHADOWS)!=0;
			if ( local.world.radius<1.0f )
				local.world.radius=ShadowMapScene_EffectiveRadius(local.world,g_State.selectedMode==SHADOWMAP_MODE_HDR);
			local.selected=selected; local.selected.attenuationRadius=local.world.radius; local.bakedLightIndex=i;
			g_BakedLightToLocal[i]=g_Locals.Count()-1;
			BuildLocalInfluence( local );
			BuildStaticSelectionAim(local);
			local.faceCount=local.influence.cube?6:1;
			g_CameraPvs.BuildLightClusters(local.world.origin,local.world.cluster,local.influence.mins,local.influence.maxs,
				local.world.radius>0,local.pvsClusters);
		}
	}
	ParseMapLightEntities( bakedEntities, overrides );
	LightEditor::SetBakedOverrides( overrides, bakedEntities.Base() );
	g_LightRanks.EnsureCapacity(g_Locals.Count()); g_FreeSlotSeconds.EnsureCapacity(g_Locals.Count());
	g_StaticJobs.EnsureCapacity( g_Locals.Count() * 12 );
	g_StaticVictims.EnsureCapacity( g_Locals.Count() );
}

bool LightEditor::ReloadLighting( CreateInterfaceFn serverFactory, uint32 draftCRC, char *error, int bytes )
{
	CreateInterfaceFn factory = Sys_GetFactory( "engine" );
	auto *reload = factory ? static_cast<IEngineHlightReload *>( factory( ENGINE_HLIGHT_RELOAD_VERSION, nullptr ) ) : nullptr;
	auto *server = serverFactory ? static_cast<IShadowMapTransmitReload *>(
		serverFactory( SHADOWMAP_TRANSMIT_RELOAD_VERSION, nullptr ) ) : nullptr;
	auto *host = static_cast<materialsystem_mod::IMaterialSystemDX12Host *>(
		materials->QueryInterface( materialsystem_mod::kDX12HostVersion ) );
	if ( !reload || !server || !host || !ShadowMapsDX12_PacketsActive() || g_ClientLevelShutdown ||
		g_ViewStack.Count() || !engine->IsClientLocalToActiveServer() )
	{
		V_strncpy( error, "Lighting refresh unavailable", bytes );
		return false;
	}

	ShadowMapClientMapState next = {};
	CUtlVector<char> entities;
	CUtlVector<uint8> beamBytes;
	KeyValues::AutoDelete edits( "LightOverrides" );
	if ( !ReadMapMetadata( g_MapName, next, beamBytes, entities, edits, error, bytes, &draftCRC ) ) return false;
	const auto &mode = next.manifest.mode[SHADOWMAP_MODE_HDR];
	CUtlVector<DX12LightingSelectedLight> selected;
	const hspot::Beam *beams = nullptr;
	uint32 beamCount = 0;
	const char *reason = PrepareLightRecords( mode, selected, beamBytes, beams, beamCount );
	if ( !reason && !g_State.runtimeActive ) reason = ShadowMapsDX12_EnsureStaticProps();
	if ( reason )
	{
		V_strncpy( error, reason, bytes );
		return false;
	}
	// Validate the packet before touching GPU state. The bridge checks native identities and shaders.
	DX12LightingMapDescV2 map = {};
	map.mapGeneration = g_MapGeneration;
	map.mode = SHADOWMAP_MODE_HDR;
	map.shaderAbi = DX12_LIGHTING_SHADER_ABI;
	map.selectedLightCount = mode.lightCount;
	map.selectedLights = selected.Base();
	map.sunLightIndex = mode.sunLightIndex;
	CopyVector3( next.worldMins, map.worldMins );
	CopyVector3( next.worldMaxs, map.worldMaxs );
	if ( !g_Lighting->ValidateMap( map, error, bytes ) ) return false;
	if ( !server->Stage( next.manifest ) )
	{
		V_strncpy( error, SHADOWMAP_ERR_TRANSMIT_UNAVAILABLE, bytes );
		return false;
	}

	host->BeginMaterialTransaction();
	const bool loaded = PollCompletedViews() && reload->ReloadLighting( error, bytes );
	server->Finish( loaded );
	if ( loaded )
	{
		DX12HighresMapStatus native = {};
		g_Highres->GetStatus( native, error, bytes );
		Assert( native.state == DX12_HIGHRES_READY && native.nativeMapGeneration );
		const bool first = !g_State.runtimeActive;
		// Discard only the old lighting indices and depth owners. Live entities, prop registrations,
		// beam handles and the view/receiver generation survive the swap.
		if ( g_LastMain ) { g_LastMain->Release(); g_LastMain = nullptr; }
		g_SpotlightPairs.RemoveAll();
		g_LightRanks.RemoveAll();
		g_FreeSlotSeconds.RemoveAll();
		g_SelectionFrame = 0xffffffffu;
		g_HaveSelectionView = false;
		g_ShadowsSuspended = g_TransmitWarned = false;
		g_FailedMainViews = 0;
		ResetStaticCharts();
		ResetWorkPage();
		ResetSunTargets();
		g_Dynamic.RemoveAll();
		g_Selected.Swap( selected );
		g_SpotlightBeamBytes.Swap( beamBytes );
		g_BakedBeams = beams;
		g_BakedBeamCount = beamCount;
		g_State.rshdBytes.Swap( next.rshdBytes );
		g_State.manifest = next.manifest;
		g_State.nativeMapGeneration = native.nativeMapGeneration;
		g_State.selectedMode = SHADOWMAP_MODE_HDR;
		g_State.featureMap = g_State.runtimeActive = g_TransmitReady = true;
		BindLightRecords( entities, edits );
		if ( first )
		{
			// Ordinary casters cached their regions before the sky/PVS tables existed.
			g_CasterSkyRegions.Purge();
			g_SkyRegionSlots.Purge();
			g_DetailLeafSkyRegions.Purge();
			g_CasterSnapshot.frame = -1;
			g_Lighting->SetReceiverFeatureGeneration( g_MapGeneration );
			RefreshAllPrecachedMaterials();
		}
		ShadowMapsDX12_InvalidateStatic();
		ScreenSpaceDX12_InvalidateVolumetricHistory();
		Msg( "Light editor: refreshed %u runtime lights in place (map %u, native %llu, layout %llu)\n",
			g_State.lightCount, g_MapGeneration, native.nativeMapGeneration, native.layoutGeneration );
	}
	host->EndMaterialTransaction();
	return loaded;
}

static bool AdmitMap( const char *mapName, char *error, int bytes )
{
	if ( g_ClientLevelShutdown ) return Fail("Highres lightmaps: admission attempted during client level shutdown",error,bytes);
	if ( g_MapGeneration || g_State.featureMap ) ShadowMapsDX12_LevelShutdown();
	ResetMapState(); g_Error[0]='\0'; g_Admitted=false;
	if ( !g_ResourceResetInProgress ) g_OrdinaryAutoexecFrames=0;
	if ( error && bytes>0 ) error[0]='\0';
	V_strncpy(g_MapName,mapName && *mapName ? mapName : engine->GetLevelName(),sizeof(g_MapName));
	CUtlVector<char> bakedEntities;
	KeyValues::AutoDelete overrides( "LightOverrides" );
	if ( !ReadMapMetadata( g_MapName, g_State, g_SpotlightBeamBytes, bakedEntities, overrides, error, bytes ) ) return false;
	if ( !g_Lighting || !g_Highres ) ResolveLightingInterface();
	if ( !g_State.featureMap && !g_Lighting ) return true;
	if ( !g_Lighting || !g_Highres || !g_CasterDraw || !g_PassMaterials ) return Fail(SHADOWMAP_ERR_REQUIRES_DX12,error,bytes);
	if ( !g_DepthRestore.IsValid() )
	{
		g_DepthRestore.Init( "dx12/shadow_depth_restore", new KeyValues( "ShadowDepthRestore" ) );
		g_DepthResample.Init( "dx12/shadow_depth_resample", new KeyValues( "ShadowDepthResample" ) );
		g_ShadowHistory.Init( "dx12/shadow_history", new KeyValues( "ShadowHistory" ) );
		g_SkyDepth.Init( "dx12/shadow_sky_depth", new KeyValues( "ShadowSkyDepth" ) );
	}
	if ( g_DepthRestore->IsErrorMaterial() || g_DepthResample->IsErrorMaterial() ||
		g_ShadowHistory->IsErrorMaterial() || g_SkyDepth->IsErrorMaterial() )
		return Fail( SHADOWMAP_ERR_SHADER_UNAVAILABLE, error, bytes );
	RefreshDepthRestoreVars();
	if ( !g_State.featureMap ) return PrepareOrdinaryLightingMap(error,bytes);
	DX12HighresMapStatus native={}; char nativeError[256]={0};
	g_Highres->GetStatus(native,nativeError,sizeof(nativeError));
	if ( native.state==DX12_HIGHRES_REJECTED ) return Fail(nativeError,error,bytes);
	if ( !native.nativeMapGeneration || !hlight::ValidPair(native.faceLump,native.lightingLump) )
	{
		// RequireMap can provide the exact compatibility/reload diagnosis, but
		// never invent a native pair or attach the replacement after map load.
		g_Highres->RequireMap(g_MapName,native,nativeError,sizeof(nativeError));
		return Fail(nativeError[0]?nativeError:"Highres lightmaps: native startup mode unavailable; clean map reload required",error,bytes);
	}
	g_State.selectedMode=native.lightingLump==LUMP_LIGHTING_HDR ? SHADOWMAP_MODE_HDR : SHADOWMAP_MODE_LDR;
	const hlight::ManifestModeViewV7 &mode=g_State.manifest.mode[g_State.selectedMode];
	const bool activeMode=mode.runtime;
	const uint64 nativeGeneration=native.nativeMapGeneration;
	const uint32 faceLump=native.faceLump, lightingLump=native.lightingLump;
	if ( activeMode && (mode.record->faceLump!=faceLump || mode.record->lightingLump!=lightingLump) )
		return Fail("Highres lightmaps: manifest/native face and lighting pair mismatch",error,bytes);
	if ( !g_Highres->RequireMap(g_MapName,native,nativeError,sizeof(nativeError)) )
		return Fail(nativeError,error,bytes);
	if ( native.nativeMapGeneration!=nativeGeneration || native.faceLump!=faceLump || native.lightingLump!=lightingLump )
		return Fail("Highres lightmaps: native admission generation or mode changed",error,bytes);
	if ( !activeMode )
	{
		// This independently captured native lighting mode has no replacement.
		if ( native.state!=DX12_HIGHRES_ORDINARY )
			return Fail("Highres lightmaps: client/native rendering mode mismatch",error,bytes);
		return PrepareOrdinaryLightingMap(error,bytes);
	}
	if ( (native.state!=DX12_HIGHRES_READY && native.state!=DX12_HIGHRES_PENDING) || !native.nativeMapGeneration )
		return Fail("Highres lightmaps: required native map generation unavailable",error,bytes);
	// PublishDomain registers the bridge callbacks before entering the original
	// native LevelInit, which in turn calls client admission. Append only now,
	// never at client Init (which precedes that first native registration).
	RegisterDeviceCallbacks();
	g_State.nativeMapGeneration=native.nativeMapGeneration;
	const char *reason = PrepareLightRecords( mode, g_Selected, g_SpotlightBeamBytes, g_BakedBeams, g_BakedBeamCount );
	if ( reason ) return Fail( reason, error, bytes );
	BindLightRecords( bakedEntities, overrides );
	return PrepareLightingMap( error, bytes );
}

static bool PrepareLightingMap( char *error, int bytes )
{
	if ( !++g_MapCounter ) ++g_MapCounter;
	g_MapGeneration=g_MapCounter; g_State.mapGeneration=g_MapGeneration;
	// PrepareMap copies the selected-light span synchronously. Route 1 uses only
	// explicit native metadata; the zero-initialized inverse spans stay empty.
	DX12LightingMapDescV2 map={};
	map.mapGeneration=g_MapGeneration; map.mode=g_State.selectedMode; map.shaderAbi=DX12_LIGHTING_SHADER_ABI;
	map.nativeMapGeneration=g_State.nativeMapGeneration;
	map.selectedLightCount=g_Selected.Count(); map.selectedLights=g_Selected.Base(); map.sunLightIndex=g_State.sunLightIndex;
	CopyVector3(g_State.worldMins,map.worldMins); CopyVector3(g_State.worldMaxs,map.worldMaxs);
	char reason[256]={0};
	if ( !g_Lighting->ValidateMap(map,reason,sizeof(reason)) ) return Fail(reason,error,bytes);
	g_Lighting->SetReceiverFeatureGeneration( g_State.nativeMapGeneration ? g_MapGeneration : 0 );
	// Material snapshots already carry the receiver state: shaderapidx12 refreshed them at R_LevelInit entry, before
	// world meshes were built. A resource readmission only needs the new generation's snapshot contexts.
	if ( g_ResourceResetInProgress )
	{
		QueryPbrMaterialModeDX12()->Commit();
		RefreshAllPrecachedMaterials();
	}
	g_Lighting->PrepareMap(map);
	if ( g_Lighting->GetStatus(g_MapGeneration,0,reason,sizeof(reason))!=DX12_LIGHTING_STATUS_READY ) return Fail(reason[0]?reason:SHADOWMAP_ERR_RESIDENCY,error,bytes);
	// Sign-on DT_World can arrive after PreEntity. Check its capability before
	// the FIRST receiver draw, not prematurely while the map is still loading.
	g_State.runtimeActive=g_State.nativeMapGeneration!=0; g_Admitted=true;
	return true;
}

// An enhanced map that cannot be admitted (invalid or mismatched .light, backend validation or a rejected native
// bridge) keeps its own lighting; false only when the client is shutting the level down.
bool ShadowMapsDX12_LevelInitPreEntity( const char *mapName, char *error, int bytes )
{
	if ( AdmitMap(mapName,error,bytes) ) return true;
	if ( g_ClientLevelShutdown ) return false;
	FallBackToNativeLighting();
	if ( error && bytes>0 ) error[0]='\0';
	return true;
}

const ShadowMapClientMapState &ShadowMapsDX12_MapState() { return g_State; }
void ShadowMapsDX12_BeginClientLevelShutdown()
{
	if ( g_ClientLevelShutdown ) return;
	g_ClientLevelShutdown=true; g_Admitted=false; g_TransmitReady=false;
	CloseReceiverScopes();
	// The backend disables native capture and synchronously drains material
	// jobs with all existing client references/depth resources still intact.
	if ( g_Highres ) g_Highres->BeginClientLevelShutdown();
	PollCompletedViews();
	ViewRender_ClearShadowMapScenes();
	for ( int i=0;i<g_ViewPool.Count();++i )
	{
		CShadowViewData *data=g_ViewPool[i];
		data->active=false;
		data->casters.RemoveAll(); data->casterRanges.RemoveAll(); data->casterIndices.RemoveAll(); data->suppressedBeams.RemoveAll();
		data->ownedImmutable.geometry.RemoveAll();
		data->immutable = &data->ownedImmutable;
		data->drawCandidateFirst=-1; data->drawCandidateCount=0;
	}
	// Release fixture-owned renderables while their leaf/entity owners exist.
	DestroySpawnedRenderables();
	// Entities are torn down after this bracket; no beam can rejoin until the next map's OnDataChanged.
	g_SpotlightBeams.RemoveAll(); g_SpotlightPairs.RemoveAll();
}
void ShadowMapsDX12_EndClientLevelShutdown()
{
	if ( !g_ClientLevelShutdown ) return;
	if ( g_Highres ) g_Highres->EndClientLevelShutdown();
	g_ClientLevelShutdown=false;
}
void ShadowMapsDX12_LevelShutdown()
{
	g_Admitted=false; CloseReceiverScopes();
	// Receiver packets hold their own ordered texture refs. Don't leave the
	// producer leases in reusable view objects after their map has ended.
	for ( CShadowViewData *data : g_PendingViews )
	{
		data->ReleaseLeases();
		data->Release();
	}
	g_PendingViews.RemoveAll();
	// Pooled views keep the previous map's leases until they are reused; release them before the pages are destroyed,
	// or the pages never reach zero references and survive the level change.
	for ( CShadowViewData *data : g_ViewPool ) data->ReleaseLeases();
	g_ShadowModelImmutability.Purge(); // model_t pointers do not survive the map.
	g_CasterSnapshot.frame=-1;
	g_CasterSnapshot.casters.RemoveAll(); g_CasterSnapshot.proofs.keys.RemoveAll(); g_CasterSnapshot.proofs.content.RemoveAll();
	g_CasterSnapshot.partialGeometry.RemoveAll();
	g_StaticCasterStream.map = 0;
	g_StaticCasterStream.props.geometry.RemoveAll();
	g_StaticCasterStream.exceptions.RemoveAll();
	g_StaticLayerCasters.RemoveAll();
	if ( !g_ResourceResetInProgress ) DestroySpawnedRenderables();
	if ( !g_ResourceResetInProgress ) g_StaticPropReceivers.Purge();
	g_TransmitReady=false;
	if ( g_Lighting ) g_Lighting->SetReceiverFeatureGeneration(0);
	ResetWorkPage();
	DestroyTarget(g_SunSkyTarget);
	g_WorkSlotsFree.RemoveAll();
	for ( ProjectedMirror_t &mirror : g_ProjectedMirrors )
	{
		DestroyTarget( mirror.page );
		mirror = {};
	}
	g_ProjectedRows = nullptr;
	g_ProjectedCount = 0;
	if ( !g_ResourceResetInProgress )
	{
		g_EditorLights.RemoveAll();
		g_EditorDirectionals.RemoveAll();
		g_EditorSun=-1;
	}
	g_Locals.RemoveAll(); g_Dynamic.RemoveAll(); g_Selected.RemoveAll(); g_Sun=-1; g_VolumeScope=false;
	g_SelectionFrame=0xffffffffu; g_FramePromotions=g_FrameDemotions=0; g_LightRanks.RemoveAll();
	g_HaveSelectionView=false;
	g_FrameEditorPreview=false;
	if ( g_LastMain ) { g_LastMain->Release(); g_LastMain=NULL; }
	memset(&g_LastStats,0,sizeof(g_LastStats));
	g_FrameRigidLayerRebuilds=0; memset(g_FrameViewStats,0,sizeof(g_FrameViewStats)); g_FrameRigidEvents.RemoveAll();
	ResetSunTargets();
	ResetStaticCharts();
	for ( ShadowPage &page : g_RetiredPages )
		ReleaseShadowPage( page );
	g_RetiredPages.RemoveAll();
	ViewRender_ClearShadowMapScenes();
	// CPU queues drain at the early CHLClient boundary; backend leases/fences
	// separately retire destroyed GPU storage (also safe for resource reset).
	if ( g_Lighting && g_MapGeneration ) g_Lighting->UnloadMap(g_MapGeneration);
	// Caster replay keys name renderables that will be recycled at level teardown.
	if ( g_CasterDraw ) g_CasterDraw->ResetCasterReplay();
	g_MapGeneration=0; ShadowMapsDX12_InvalidateStatic(); g_Error[0]='\0'; ResetMapState();
	g_MapName[0]='\0'; g_DeviceResetPending=false; g_DeviceRestoreComplete=false;
	// The view releases its targets first. Submit their retirement together
	// with the shadow pages before the next level can admit probe storage.
	if ( g_ClientLevelShutdown && g_PassMaterials )
	{
		CMatRenderContextPtr context( materials );
		context->Flush( true );
	}
}
void ShadowMapsDX12_OnDeviceReset()
{
	if ( !g_DeviceResetPending || !g_DeviceRestoreComplete ) return;
	if ( !ThreadInMainThread() ) Error("Shadowmaps: device readmission left the main thread\n");
	if ( g_ClientLevelShutdown || !g_Admitted || !g_MapName[0] || g_Error[0] ) return;
	if ( !g_Highres ) { Fail(SHADOWMAP_ERR_REQUIRES_DX12); return; }
	DX12HighresMapStatus native={}; char reason[256]={0};
	g_Highres->GetStatus(native,reason,sizeof(reason));
	// A resource-release callback retains the native domain/dynamic CPU data but
	// leaves its GPU atlas PENDING. Never read the BSP or admit targets then.
	if ( native.state==DX12_HIGHRES_PENDING ) return;
	const hlight::ManifestModeDisk *mode=g_State.manifest.mode[g_State.selectedMode].record;
	if ( g_State.nativeMapGeneration && ( native.state!=DX12_HIGHRES_READY ||
		native.nativeMapGeneration!=g_State.nativeMapGeneration ||
		native.faceLump!=mode->faceLump || native.lightingLump!=mode->lightingLump ) )
	{
		Fail(reason[0]?reason:"Highres lightmaps: device restore requires READY exact native generation/mode");
		return;
	}
	const bool transmit=g_TransmitReady;
	char mapName[MAX_PATH]; V_strncpy(mapName,g_MapName,sizeof(mapName));
	// FRAME_START precedes all view construction. Drain old draws before
	// changing their generation or reloading snapshots; retain the native domain.
	// The bridge only admits captured domains. Ordinary maps take the same host transaction directly.
	materialsystem_mod::IMaterialSystemDX12Host *host = nullptr;
	if ( !g_State.nativeMapGeneration )
	{
		host = static_cast<materialsystem_mod::IMaterialSystemDX12Host *>(
			materials->QueryInterface( materialsystem_mod::kDX12HostVersion ) );
		host->BeginMaterialTransaction();
	}
	else if ( !g_Highres->BeginClientResourceReadmission() )
	{
		Fail("Highres lightmaps: cannot quiesce resource readmission");
		return;
	}
	g_ResourceResetInProgress=true;
	ShadowMapsDX12_LevelShutdown();
	const bool admitted=ShadowMapsDX12_LevelInitPreEntity(mapName,reason,sizeof(reason));
	g_ResourceResetInProgress=false;
	if ( admitted && g_Admitted ) SetDynamicLightsInternal( true );
	g_TransmitReady=transmit;
	if ( host ) host->EndMaterialTransaction();
	else g_Highres->EndClientResourceReadmission();
	if ( !admitted ) engine->ClientCmd_Unrestricted("disconnect\n");
}
// Applies a pending mat_pbr_override request: committed and re-snapshotted at FRAME_START, before any view of the frame exists.
void ShadowMapsDX12_CommitPbrOverride()
{
	auto *mode = g_Lighting ? QueryPbrMaterialModeDX12() : nullptr;
	if ( !mode || g_DeviceResetPending || !mode->Pending() ) return;
	auto *host = static_cast<materialsystem_mod::IMaterialSystemDX12Host *>(
		materials->QueryInterface( materialsystem_mod::kDX12HostVersion ) );
	if ( !host )
	{
		static bool warned=false;
		if ( !warned ) { warned=true; Warning("mat_pbr_override: native material transaction unavailable on this engine; the request stays pending\n"); }
		return;
	}
	host->BeginMaterialTransaction();
	if ( mode->Commit() ) RefreshAllPrecachedMaterials();
	host->EndMaterialTransaction();
}

bool LightEditor::RuntimeSource( int id, float &radius, bool &sun )
{
	for ( uint32 i = 0; i < g_State.lightCount; ++i )
	{
		if ( g_State.lights[i].sourceEntity != id ) continue;
		radius = g_State.lights[i].cullRadius;
		sun = (int)i == g_Sun;
		return true;
	}
	return false;
}

bool LightEditor::ReadEntities( CUtlVector<char> &entities )
{
	CShadowBspFile file( engine->GetLevelName() );
	ShadowMapBspLumpInfo lumps[HEADER_LUMPS];
	uint32 offset, bytes, version, flags;
	bool compressed;
	return ShadowMap_ReadBspDirectory( ReadBspBytes, &file, lumps, offset, bytes, version, compressed, flags ) &&
		ReadEntityLump( file, lumps[LUMP_ENTITIES], entities );
}

bool ShadowMapsDX12_ProjectedLightsAvailable()
{
	return g_Lighting && ScreenSpaceDX12_Available();
}
bool ShadowMapsDX12_PacketsActive() { return !g_DeviceResetPending && g_Admitted && !g_Error[0]; }
bool ShadowMapsDX12_Active() { return ShadowMapsDX12_PacketsActive() && g_State.runtimeActive; }

void ShadowMapsDX12_RegisterStaticPropReceiver( uint32 ordinal, ICollideable *prop, const StaticPropLump_t &authored )
{
	IClientUnknown *unknown = prop ? prop->GetIClientUnknown() : NULL;
	IClientRenderable *renderable = unknown ? unknown->GetClientRenderable() : NULL;
	if ( !renderable || renderable->GetIClientUnknown() != unknown ) return;
	StaticPropReceiverPose record = {};
	record.ordinal = ordinal; record.authored = authored;
	CacheCasterSkyRegion( renderable, authored.m_Origin );
	g_StaticPropRegistrationComplete = false;
	const auto found = g_StaticPropReceivers.Find(renderable);
	if ( found == g_StaticPropReceivers.InvalidHandle() ) g_StaticPropReceivers.Insert(renderable,record);
	else g_StaticPropReceivers[found] = record;
}

void ShadowMapsDX12_PrepareStaticPropReceiver( IClientRenderable *renderable )
{
	// The prop's own lighting origin (cubemap/ambient-cube selection) is ordinary-map state, so this does not wait for
	// an enhanced map: only the shader API and the prop/model need to exist.
	if ( !renderable || !g_ShaderAPIDX12 ) return;
	const model_t *model = renderable->GetModel();
	if ( !model ) return;
	const auto cacheIndex = g_StaticPropModels.Find(model);
	StaticPropModelVisibility *cached = cacheIndex != g_StaticPropModels.InvalidHandle() ? g_StaticPropModels[cacheIndex] : NULL;
	// The model cache is consulted once per model per frame, not once per prop and pass.
	if ( !cached || cached->validatedFrame != gpGlobals->framecount )
	{
		if ( modelinfo->GetModelType(model) != mod_studio ) return;
		MDLCACHE_CRITICAL_SECTION();
		const MDLHandle_t handle = modelinfo->GetCacheHandle(model);
		const studiohdr_t *hdr = handle != MDLHANDLE_INVALID ? mdlcache->GetStudioHdr(handle) : NULL;
		const studiohwdata_t *hw = handle != MDLHANDLE_INVALID ? mdlcache->GetHardwareData(handle) : NULL;
		if ( !hdr || !hw || !hw->m_pLODs || hw->m_NumLODs <= 0 ||
			hw->m_RootLOD < 0 || hw->m_RootLOD >= hw->m_NumLODs ) return;
		if ( !cached || cached->header != hdr || cached->hardware != hw || cached->checksum != uint32(hdr->checksum) ||
			cached->hardwareLODs != hw->m_pLODs || cached->rootLOD != hw->m_RootLOD ||
			cached->lodCount != hw->m_NumLODs || cached->studioMeshCount != hw->m_NumStudioMeshes )
		{
			if ( cached ) { delete cached; g_StaticPropModels.RemoveByHandle(cacheIndex); }
			cached = new StaticPropModelVisibility;
			cached->header = hdr; cached->hardware = hw; cached->checksum = hdr->checksum;
			cached->hardwareLODs = hw->m_pLODs; cached->rootLOD = hw->m_RootLOD;
			cached->lodCount = hw->m_NumLODs; cached->studioMeshCount = hw->m_NumStudioMeshes;
			if ( !++g_StaticPropModelGeneration ) ++g_StaticPropModelGeneration;
			cached->generation = g_StaticPropModelGeneration;
			cached->valid = BuildStaticPropModelVisibility(model,hdr,hw,*cached);
			if ( !cached->valid ) cached->meshes.Purge();
			g_StaticPropModels.Insert(model,cached);
		}
		cached->validatedFrame = gpGlobals->framecount;
	}
	const auto propIndex = g_StaticPropReceivers.Find(renderable);
	if ( propIndex == g_StaticPropReceivers.InvalidHandle() ) return;
	StaticPropReceiverPose &prop = g_StaticPropReceivers[propIndex];
	if ( prop.publishedGeneration == cached->generation ) return;
	matrix3x4_t modelToWorld;
	AngleMatrix(prop.authored.m_Angles,prop.authored.m_Origin,modelToWorld);
	// CStaticProp::Init: the authored lighting origin when the prop has one, else the model's illumination point.
	Vector lighting=prop.authored.m_LightingOrigin;
	if ( !( prop.authored.m_Flags & STATIC_PROP_USE_LIGHTING_ORIGIN ) )
		VectorTransform(cached->header->illumposition,modelToWorld,lighting);
	// ABI 7 keeps the prop's own cubemap and ambient cube per drawn mesh token; the lighting interface has no receiver
	// table. The token list is reusable per-prop scratch (main thread).
	static CUtlVector<uint64> tokens;
	tokens.SetCount(cached->meshes.Count());
	for ( int i=0;i<cached->meshes.Count();++i ) tokens[i]=cached->meshes[i].meshToken;
	g_ShaderAPIDX12->RegisterStaticPropLightingOrigin(uint64(reinterpret_cast<uintptr_t>(renderable)),modelToWorld.Base(),
		lighting.Base(),tokens.Base(),(uint32)tokens.Count());
	prop.publishedGeneration = cached->generation;
}
// Authored props have stable model handles by post-entity init. If a model
// isn't ready yet, the main view retries the same registration pass.
void ShadowMapsDX12_PrepareStaticPropReceivers()
{
	static ConVarRef rootLOD("r_rootlod");
	if ( g_StaticPropRegistrationRootLOD != rootLOD.GetInt() )
	{
		ClearStaticPropModelVisibility();
		g_StaticPropRegistrationRootLOD = rootLOD.GetInt();
	}
	if ( g_StaticPropRegistrationComplete ) return;
	g_StaticPropRegistrationComplete = true;
	FOR_EACH_HASHTABLE( g_StaticPropReceivers, prop )
	{
		ShadowMapsDX12_PrepareStaticPropReceiver(g_StaticPropReceivers.Key(prop));
		if ( !g_StaticPropReceivers[prop].publishedGeneration ) g_StaticPropRegistrationComplete = false;
	}
}
static ConVar r_dx12_prop_cull_pixels( "r_dx12_prop_cull_pixels", "0", FCVAR_ARCHIVE,
	"Hide props smaller than this many pixels (0 off)", true, 0, false, 0 );
bool ShadowMapsDX12_PropCulled( IClientRenderable *renderable, IMatRenderContext *context )
{
	const float limit = r_dx12_prop_cull_pixels.GetFloat();
	if ( limit <= 0.0f ) return false;
	// A sphere about the prop's origin that holds its render bounds: never smaller than the prop.
	Vector mins, maxs;
	renderable->GetRenderBounds( mins, maxs );
	const Vector reach( MAX( fabsf( mins.x ), fabsf( maxs.x ) ), MAX( fabsf( mins.y ), fabsf( maxs.y ) ), MAX( fabsf( mins.z ), fabsf( maxs.z ) ) );
	return context->ComputePixelWidthOfSphere( renderable->GetRenderOrigin(), reach.Length() ) < limit;
}
bool ShadowMapsDX12_ShadowsEnabled()
{
	return !g_ClientLevelShutdown && ShadowMapsDX12_PacketsActive() &&
		(g_State.runtimeActive || LightEditor::Active()) && r_shadowmap_enable.GetBool();
}
static bool s_bInFeatureDepthView = false;
bool ShadowMapsDX12_InFeatureDepthView() { return s_bInFeatureDepthView; }
bool ShadowMapsDX12_InViewModelDepthView() { return s_bInViewModelDepthView; }
void ShadowMapsDX12_SetInFeatureDepthView( bool inView ) { s_bInFeatureDepthView = inView; }

const char *ShadowMapsDX12_LastError() { PollCompletedViews(); return g_Error; }
void ShadowMapsDX12_RejectMap( const char *reason ) { Fail(reason); }
bool ShadowMapsDX12_CanDrawReceiverViews()
{
	return !g_ClientLevelShutdown && !g_DeviceResetPending && !ShadowMapsDX12_LastError()[0];
}
void ShadowMapsDX12_SetServerTransmitReady( bool ready ) { g_TransmitReady=ready; }

// Lit draws outside a receiver scope get the backend's neutral packet (no
// selected sun/local irradiance). No additional client scopes are needed there.
// Acceptance automation: r_shadowmap_autoexec holds a ';'-separated cfg list; item i is exec'd on the
// (i+1)*60th playable main view of the map; loading plaques and menu backgrounds do not advance it.
void AutoexecTick( ShadowMapReceiverViewKind_t kind )
{
	const char *list=r_shadowmap_autoexec.GetString();
	if ( kind!=SHADOWMAP_VIEW_MAIN || !list[0] || !engine->IsInGame() ||
		engine->IsDrawingLoadingImage() || engine->IsLevelMainMenuBackground() ) return;
	++g_OrdinaryAutoexecFrames;
	if ( g_OrdinaryAutoexecFrames%60 ) return;
	int index=g_OrdinaryAutoexecFrames/60-1;
	const char *p=list;
	for ( int i=0;i<index && p;++i ) { p=strchr(p,';'); if ( p ) ++p; }
	if ( !p || !*p ) return;
	const char *end=strchr(p,';'); int len=end?int(end-p):int(strlen(p));
	char cmd[MAX_PATH+8]; V_snprintf(cmd,sizeof(cmd),"exec %.*s\n",len,p);
	engine->ClientCmd_Unrestricted(cmd);
}
void ShadowMapsDX12_SetDynamicLights( const DeferredLight_t *lights, int count )
{
	g_EditorLights.CopyArray( lights, count );
	g_EditorDirectionals.RemoveAll();
	g_EditorSun=-1;
	for ( const DeferredLight_t &light : g_EditorLights )
	{
		if ( !light.directional ) continue;
		const Vector radiance=light.color*light.intensity;
		if ( radiance==vec3_origin ) continue;
		const int index=g_EditorDirectionals.AddToTail();
		EditorDirectional_t &directional=g_EditorDirectionals[index];
		AngleVectors(light.angles,&directional.travel);
		directional.radiance=radiance;
		directional.id=light.id;
		directional.shadow=light.shadow;
		directional.volumetric=light.volumetric;
		// On enhanced maps the baked sun mask belongs to the manifest's primary directional.
		if ( light.primarySun || g_EditorSun < 0 ||
			( !g_State.runtimeActive && directional.shadow && !g_EditorDirectionals[g_EditorSun].shadow ) )
			g_EditorSun=index;
	}
	g_SelectionFrame=0xffffffffu;
	if ( LightEditor::Active() || g_FrameEditorPreview )
		ScreenSpaceDX12_InvalidateVolumetricHistory();
	SetDynamicLightsInternal( true );
}
void ShadowMapsDX12_SetProjectedLights( const ProjectedLightDX12 *rows, int count )
{
	if ( !count && !g_ProjectedCount ) return;
	g_ProjectedRows = rows;
	g_ProjectedCount = count;
	SetDynamicLightsInternal( false );
}

ITexture *ShadowMapsDX12_ProjectedDepthMirror( ClientShadowHandle_t handle, int reservedSlot )
{
	if ( !ProjectedMirrorsWanted() || !ShadowMapsDX12_PacketsActive() || g_ShadowsSuspended ) return nullptr;
	for ( const LocalLight_t &local : g_Dynamic )
	{
		if ( local.projectedRow < 0 || !local.workSelected || local.reservedSlot != reservedSlot ||
			g_ProjectedRows[local.projectedRow].handle != handle ) continue;
		ProjectedMirror_t &mirror = g_ProjectedMirrors[local.projectedRow];
		int side = WorkSlotSize( local ) - 2 * DX12_SHADOW_GUARD_TEXELS;
		if ( mirror.side != side )
		{
			DestroyTarget( mirror.page );
			mirror.page = CreateShadowDepthPage( "ProjectedMirror", side, side );
			mirror.side = side;
			mirror.serial = 0;
		}
		return mirror.page;
	}
	return nullptr;
}

//-----------------------------------------------------------------------------
// §8 sun opt-in / §9 baked fake-beam replacement
//-----------------------------------------------------------------------------
bool ShadowMapsDX12_VolumetricSunEnabled()
{
	if ( LightEditor::Active() ) return g_EditorSun>=0 && g_EditorDirectionals[g_EditorSun].volumetric;
	return g_Sun>=0 && g_Sun<g_LightEntities.Count() && g_LightEntities[g_Sun].volumetric==1;
}

static bool SpotlightBeamDisabled( C_Beam *beam )
{
	if ( !LightEditor::HasDisabledBeams() ) return false;
	return beam->entindex() < 0 ? ShadowMapsDX12_BeamSpotlightDisabled( beam ) :
		ShadowMapsDX12_PointSpotlightDisabled( beam );
}

// Marked, live, drawable beam. ShouldDraw covers NODRAW and the beam's own minimum DX level; DX12 is checked by the caller.
bool SpotlightBeamCandidate( C_Beam *beam )
{
	return beam && (beam->GetBeamFlags() & FBEAM_POINT_SPOTLIGHT) && !beam->IsDormant() && !beam->IsMarkedForDeletion() &&
		beam->ShouldDraw() && beam->GetBrightness()>0;
}
// The live beam is still at the authored pose the baker scored: start within 1 unit, axis within 2 degrees. A moved
// parent, a rotating beam_spotlight or a point_spotlight still settling on its target keeps the stock beam.
static const float kSpotlightPoseDistanceSqr=1.0f;
static const float kSpotlightPoseMinCos=0.99939083f; // cos(2 degrees)
bool SpotlightBeamAtRecord( C_Beam *beam, const hspot::Beam &record )
{
	const Vector start=beam->GetAbsStartPos();
	Vector axis=beam->GetAbsEndPos()-start;
	if ( VectorNormalize(axis)<=0 ) return false;
	const Vector origin(record.origin[0],record.origin[1],record.origin[2]), authored(record.axis[0],record.axis[1],record.axis[2]);
	return (start-origin).LengthSqr()<=kSpotlightPoseDistanceSqr && DotProduct(axis,authored)>=kSpotlightPoseMinCos;
}

// Admission rebuilds g_Locals outside the scope; a pair left over from an unclosed scope must not index the new array.
void ClearSpotlightPairs()
{
	for ( int p=0;p<g_SpotlightPairs.Count();++p )
		if ( g_SpotlightPairs[p].light<g_Locals.Count() ) g_Locals[g_SpotlightPairs[p].light].spotlightPaired=false;
	g_SpotlightPairs.RemoveAll();
}
// Applies the baked .hspot records independently of shadow chart residency: each live registered beam at its
// authored pose pairs with its record's light. Storage is reused after warmup.
void PairSpotlightBeams()
{
	ClearSpotlightPairs();
	for ( int b=g_SpotlightBeams.Count()-1;b>=0;--b ) if ( !g_SpotlightBeams[b].beam.Get() ) g_SpotlightBeams.FastRemove(b);
	if ( !g_BakedBeamCount ) return;
	for ( int b=0;b<g_SpotlightBeams.Count();++b )
	{
		C_Beam *beam=g_SpotlightBeams[b].beam;
		if ( !SpotlightBeamCandidate( beam ) || SpotlightBeamDisabled( beam ) ) continue;
		for ( uint32 r=0;r<g_BakedBeamCount;++r )
		{
			const hspot::Beam &record=g_BakedBeams[r];
			if ( record.classname!=g_SpotlightBeams[b].classname || !SpotlightBeamAtRecord(beam,record) ) continue;
			const int light=g_BakedLightToLocal[record.light];
			if ( light>=0 && record.light<(uint32)g_LightEntities.Count() &&
				g_LightEntities[record.light].classname==MAPLIGHT_SPOT && g_LightEntities[record.light].volumetric<0 )
			{
				SpotlightPair_t &pair=g_SpotlightPairs[g_SpotlightPairs.AddToTail()];
				pair.beam=beam; pair.light=light; pair.record=(int)r;
				g_Locals[light].spotlightPaired=true;
			}
			break;
		}
	}
}
// Only suppress a stock beam when its paired light participates in the independent beam medium.
// An explicit _volumetric opt-in still uses the ordinary medium and does not replace the stock beam.
void PublishSuppressedBeams( CShadowViewData &data )
{
	data.suppressedBeams.RemoveAll();
	const DX12VolumetricSettings *settings=g_VolumeScope && data.kind==SHADOWMAP_VIEW_MAIN ? ScreenSpaceDX12_GetVolumetricSettings() : NULL;
	if ( !settings || !settings->control[2] || !(settings->beamMedium[0]>0 && settings->beamMedium[1]>0) || !g_SpotlightPairs.Count() ) return;
	const uint32 beamFlags=DX12_LIGHT_SLOT_VOLUMETRIC | DX12_LIGHT_SLOT_VOLUMETRIC_BEAM;
	for ( int i=0;i<data.relevant.Count();++i )
	{
		const LocalLight_t &local=LightByOwner(data.relevant[i]);
		if ( (VolumetricLightFlags(local) & beamFlags)!=beamFlags ) continue;
		const float style=data.packet.styles[local.selected.style];
		if ( local.selected.radiance[0]*style<=0 && local.selected.radiance[1]*style<=0 && local.selected.radiance[2]*style<=0 )
			continue;
		for ( int p=0;p<g_SpotlightPairs.Count();++p )
			if ( g_SpotlightPairs[p].light==data.relevant[i] ) data.suppressedBeams.AddToTail(g_SpotlightPairs[p].beam);
	}
}

void ShadowMapsDX12_VolumeWords( float output[4] )
{
	// No packet: leave all records eligible for the shader's per-record test.
	uint32 mask = ~0u, words = 65536;
	if ( g_ViewStack.Count() && g_ViewStack.Tail()->kind == SHADOWMAP_VIEW_MAIN )
	{
		const CShadowViewData &data = *g_ViewStack.Tail();
		mask = data.volumeFirstWord;
		words = data.volumeWordCount;
	}
	output[1] = float( mask & 0xffff );
	output[2] = float( mask >> 16 );
	output[3] = float( words );
}

bool ShadowMapsDX12_BeginVolumetrics()
{
	g_VolumeScope=true;
	if ( !LightEditor::Active() && ShadowMapsDX12_Active() && ScreenSpaceDX12_Available() ) PairSpotlightBeams();
	else ClearSpotlightPairs();
	return g_SpotlightPairs.Count()!=0;
}
void ShadowMapsDX12_EndVolumetrics()
{
	g_VolumeScope=false;
	ClearSpotlightPairs();
}
void ShadowMapsDX12_UpdateSpotlightBeam( C_Beam *beam, hspot::BeamClass classname )
{
	for ( int b=0;b<g_SpotlightBeams.Count();++b )
		if ( g_SpotlightBeams[b].beam.Get()==beam ) { g_SpotlightBeams[b].classname=classname; return; }
	SpotlightBeam_t &entry=g_SpotlightBeams[g_SpotlightBeams.AddToTail()];
	entry.beam=beam; entry.classname=classname;
}
void ShadowMapsDX12_RemoveSpotlightBeam( C_Beam *beam )
{
	for ( int b=g_SpotlightBeams.Count()-1;b>=0;--b ) if ( g_SpotlightBeams[b].beam.Get()==beam ) g_SpotlightBeams.FastRemove(b);
}
bool ShadowMapsDX12_SuppressSpotlightBeam( C_Beam *beam )
{
	if ( SpotlightBeamDisabled( beam ) ) return true;

	// Replacement, unlike a disable, applies only to a main receiver that listed this beam.
	if ( !g_VolumeScope || !g_ViewStack.Count() ) return false;
	const CShadowViewData &data=*g_ViewStack.Tail();
	if ( data.kind!=SHADOWMAP_VIEW_MAIN ) return false;
	int b=0;
	for ( ;b<data.suppressedBeams.Count();++b ) if ( data.suppressedBeams[b].Get()==beam ) break;
	if ( b==data.suppressedBeams.Count() ) return false;
	for ( int p=0;p<g_SpotlightPairs.Count();++p )
	{
		if ( g_SpotlightPairs[p].beam.Get()!=beam ) continue;
		const SpotlightPair_t &pair=g_SpotlightPairs[p];
		return SpotlightBeamCandidate(beam) && SpotlightBeamAtRecord(beam,g_BakedBeams[pair.record]);
	}
	return false;
}

void ShadowMapsDX12_PrepareMainView( const CViewSetup &setup )
{
	if ( g_ClientLevelShutdown || !ShadowMapsDX12_PacketsActive() ) return;
	if ( !PollCompletedViews() ) return;
	ApplyShadowResolution();
	if ( g_SelectionFrame==(uint32)gpGlobals->framecount ) return;
	UpdateRealtimeSelection(setup);
	UpdateDynamicShadowBudget(setup.origin);
	SelectWorkCharts( setup );
}

static bool BuildReceiverView( const CViewSetup &setup, ShadowMapReceiverViewKind_t kind, float maxReceiverDepth,
	const ShadowMapViewModelCasters_t *viewModel, uint64 nativeMapGeneration );
bool ShadowMapsDX12_BeginReceiverView( const CViewSetup &setup, ShadowMapReceiverViewKind_t kind, float maxReceiverDepth,
	const ShadowMapViewModelCasters_t *viewModel )
{
	VPROF_BUDGET( "ShadowMapsDX12_BeginReceiverView", "Shadowmaps" );
	if ( g_ClientLevelShutdown || g_DeviceResetPending || !PollCompletedViews() ) return false;
	AutoexecTick(kind);
	if ( !ShadowMapsDX12_PacketsActive() ) return false;
	RefreshDepthRestoreVars();
	if ( g_DepthFrame!=(uint32)gpGlobals->framecount )
	{
		g_DepthFrame=(uint32)gpGlobals->framecount;
		g_FrameDepthRenders=0;
		g_FrameDepthCopyPixels=0;
		g_FrameRigidLayerRebuilds=0; memset(g_FrameViewStats,0,sizeof(g_FrameViewStats)); g_FrameRigidEvents.RemoveAll();
	}
	DX12HighresMapStatus native={}; char nativeError[256]={0};
	if ( g_State.nativeMapGeneration )
	{
		VPROF_BUDGET( "ShadowMapsDX12::ReceiverHighresStatus", "Shadowmaps" );
		g_Highres->GetStatus(native,nativeError,sizeof(nativeError));
		const hlight::ManifestModeDisk &mode=*g_State.manifest.mode[g_State.selectedMode].record;
		if ( native.state!=DX12_HIGHRES_READY || native.nativeMapGeneration!=g_State.nativeMapGeneration ||
			native.faceLump!=mode.faceLump || native.lightingLump!=mode.lightingLump )
			return Fail(nativeError[0]?nativeError:"Highres lightmaps: receiver requires READY exact native generation/mode");
	}
	if ( g_State.runtimeActive && !LightEditor::Active() &&
		!g_TransmitReady && kind==SHADOWMAP_VIEW_MAIN && !g_TransmitWarned )
	{
		g_TransmitWarned=true;
		Warning( "%s; realtime shadows stay off until the server provides it\n", SHADOWMAP_ERR_TRANSMIT_UNAVAILABLE );
	}
	if ( setup.width<=0 || setup.height<=0 ) return Fail(SHADOWMAP_ERR_INVALID_METADATA);
	g_ViewFailed=false; g_BuildingView=true;
	const bool begun=BuildReceiverView(setup,kind,maxReceiverDepth,viewModel,native.nativeMapGeneration);
	g_BuildingView=false;
	if ( g_ViewFailed ) NoteViewFailure(g_ViewError,kind==SHADOWMAP_VIEW_MAIN);
	return begun;
}
// The CPU build of one receiver view. A Fail inside it fails only this view (FailView): the view is not published and
// its draws take the backend's neutral packet.
static bool BuildReceiverView( const CViewSetup &setup, ShadowMapReceiverViewKind_t kind, float maxReceiverDepth,
	const ShadowMapViewModelCasters_t *viewModel, uint64 nativeMapGeneration )
{
	CShadowViewData *data=AcquireView(setup,kind); data->receiver=setup; data->kind=kind; data->receiverMaxDepth=maxReceiverDepth;
	data->selfCasters.RemoveAll();
	if ( viewModel )
	{
		data->selfReceiverMins=viewModel->receiverMins; data->selfReceiverMaxs=viewModel->receiverMaxs;
		const int casterCount = r_shadowmap_viewmodel_self.GetBool() ? viewModel->casterCount : 0;
		for ( int i=0;i<casterCount;++i )
		{
			ShadowMapSceneCaster_t &caster=data->selfCasters[data->selfCasters.AddToTail()];
			caster.renderable=viewModel->casters[i]; caster.renderable->GetRenderBoundsWorldspace(caster.mins,caster.maxs);
			caster.staticProp=false; caster.immutable=false; caster.rigid=false; caster.culled=false; caster.skyRegion=-1;
		}
	}
	if ( g_SelectionFrame!=(uint32)gpGlobals->framecount ) { Fail("Shadowmaps: main-view hybrid selection was not prepared before receiver views"); return AbortView(*data); }
	data->shadowsEnabled=g_FrameShadowsEnabled;
	data->editorPreview=g_FrameEditorPreview;
	const EditorDirectional_t *editorSun=data->editorPreview && g_EditorSun>=0 ? &g_EditorDirectionals[g_EditorSun] : nullptr;
	const bool hasSun=data->editorPreview ? editorSun!=nullptr : g_Sun>=0;
	const bool sunShadows=hasSun && (!editorSun || editorSun->shadow);
	data->projectedShadows = !g_ShadowsSuspended &&
		( kind == SHADOWMAP_VIEW_MAIN || kind == SHADOWMAP_VIEW_VIEWMODEL );
	// Do not mutate targets retained by in-flight packets. Reenable invalidates
	// CPU cache identities only; the usual leases/copy-on-write protect pixels.
	if ( data->shadowsEnabled && !g_RuntimeShadowsWereEnabled ) InvalidateShadowDepthCaches();
	g_RuntimeShadowsWereEnabled=data->shadowsEnabled;
	// Secondary world receivers keep the unshadowed packet (baked lightmaps and visibility).
	// Their depth must not invalidate the main view's residency latch above.
	if ( kind!=SHADOWMAP_VIEW_MAIN && kind!=SHADOWMAP_VIEW_VIEWMODEL )
		data->shadowsEnabled=false;
	// r_shadowmap_enable 0 keeps the sun's static map (world and static props, redrawn only when they change). Models
	// carry no baked sun visibility, so without it one in a building's shadow would take the same full sun as one in
	// the open.
	data->staticSunOnly=!data->editorPreview && !data->shadowsEnabled &&
		( kind==SHADOWMAP_VIEW_MAIN || kind==SHADOWMAP_VIEW_VIEWMODEL ) && hasSun &&
		!r_shadowmap_enable.GetBool() && ShadowMapsDX12_Active() && !g_ClientLevelShutdown && !g_ShadowsSuspended;
	// Admit every authored prop, independent of PVS/occlusion and draw order.
	if ( kind == SHADOWMAP_VIEW_MAIN )
		ShadowMapsDX12_PrepareStaticPropReceivers();
	if ( !++g_ViewGeneration ) ++g_ViewGeneration;
	data->packet.mapGeneration=g_MapGeneration; data->packet.viewGeneration=g_ViewGeneration;
	data->packet.highresRoute=nativeMapGeneration!=0; data->packet.nativeMapGeneration=nativeMapGeneration;
	for ( uint32 i=0;i<hlight::kLightstyleCount;++i )
		data->packet.styles[i]=engine->LightStyleValue(i);
	data->stats.selectedLights=data->editorPreview ? g_EditorLights.Count() : g_Selected.Count();
	DX12LightingViewConstantsV1 &constants=data->packet.constants;
	constants.cShadowView0[0]=g_MapGeneration; constants.cShadowView0[1]=g_ViewGeneration;
	constants.cShadowView0[2]=r_shadowmap_filter.GetInt(); constants.cShadowView0[3]=r_shadowmap_debug.GetInt();
	constants.cShadowViewport[0]=(float)setup.x; constants.cShadowViewport[1]=(float)setup.y;
	constants.cShadowViewport[2]=1.0f/setup.width; constants.cShadowViewport[3]=1.0f/setup.height;
	constants.cSunIdentity[0]=0xffffffffu;
	// Only ordinary maps need the shader's direct-only path. Enhanced receivers keep lightmaps and probes.
	if ( data->editorPreview && !data->packet.highresRoute )
		constants.cShadowView1[3] |= DX12_SHADOW_VIEW_EDITOR_PREVIEW;
	if ( r_shadowmap_local_filter.GetBool() ) constants.cShadowView1[3]|=DX12_SHADOW_VIEW_LOCAL_SMOOTH;
	Vector forward,right,up; AngleVectors(setup.angles,&forward,&right,&up);
	CopyVector3(setup.origin,constants.cEyePosition); constants.cEyePosition[3]=setup.zNear;
	CopyVector3(forward,constants.cViewForward);
	// Shadow filter dither (shadow_dither.hlsli): 0 off, 1 + noise index. The index animates only where a temporal
	// upscaler accumulates the view, the GTAO/volumetric convention; other views keep a static pattern.
	const bool temporalDither=( kind==SHADOWMAP_VIEW_MAIN || kind==SHADOWMAP_VIEW_VIEWMODEL ) && UpscalerDX12_Enabled() && UpscalerDX12_Status()>0;
	constants.cViewForward[3]=r_shadowmap_dither.GetBool() ? 1.0f+( temporalDither ? (float)( gpGlobals->framecount&63 ) : 0.0f ) : 0.0f;
	// Fixed detail enters clean depth; only intersecting orientation-dependent
	// detail is overlaid into working depth using this immutable receiver tuple.
	data->detail=DetailObjectSystem()->SnapshotShadowOrientation(setup.origin,forward,right,up);
#ifdef _DEBUG
	static int checkedMode=0;
	if ( r_shadowmap_debug.GetInt()!=checkedMode ) { checkedMode=r_shadowmap_debug.GetInt(); if ( checkedMode>0 ) ProjectionSelfCheck(); }
#endif
	// The engine writes all four outputs unconditionally (NULL crashes inside its matrix concat).
	VMatrix worldToView,projection,clip,worldToPixels;
	{
		VPROF_BUDGET( "ShadowMapsDX12::ReceiverMatrices", "Shadowmaps" );
		render->GetMatricesForView(setup,&worldToView,&projection,&clip,&worldToPixels);
	}
	ShadowCasterVolume_t receiverVolume; if ( !ExtractVolume(clip,receiverVolume) ) return AbortView(*data);
	if ( kind==SHADOWMAP_VIEW_MAIN )
	{
		g_ReceiverRegion.frame=gpGlobals->framecount; g_ReceiverRegion.frustum=receiverVolume; g_ReceiverRegion.eye=setup.origin;
	}
	const ShadowMapClientMapState &map=ShadowMapsDX12_MapState();
	{
		VPROF_BUDGET( "ShadowMapsDX12::SelectRelevantLights", "Shadowmaps" );
		for ( int i=0; !data->editorPreview && i<g_Locals.Count(); ++i )
		{
			LocalLight_t &light=g_Locals[i];
			light.relevant=light.world.radius<=0 || (BoxInVolume(receiverVolume,light.influence.mins,light.influence.maxs) && ShadowMapScene_VolumeIntersectsBox(light.influence,receiverVolume.m_vecMins,receiverVolume.m_vecMaxs));
			// Query the complete finite influence, not the emitter origin: a hidden
			// light can still illuminate a visible doorway/window. The receiver's
			// pushed engine view owns occlusion here, before any shadow traversal.
			// Viewmodel projection is not world visibility; keep its lights.
			if ( light.relevant && light.world.radius>0 && kind!=SHADOWMAP_VIEW_VIEWMODEL &&
				!setup.m_bOrtho && engine->IsOccluded(0,light.influence.mins,light.influence.maxs) )
				light.relevant=false;
			if ( !light.relevant ) continue;
			data->relevant.AddToTail(i);
		}
	}
	// Radiance relevance stays per receiver; chart membership/weights are the
	// immutable frame-global main-player selection, including nested views.
	SelectRealtimeLocals(*data);
	AppendDynamicLights(*data,receiverVolume,setup,kind);
	bool projectedWork = false;
	for ( int i = 0; i < g_Dynamic.Count(); ++i )
		if ( g_Dynamic[i].projectedRow >= 0 && g_Dynamic[i].workSelected && data->projectedShadows )
			projectedWork = true;
	// Only the main receiver can mutate atlas residency or schedule static draws.
	const bool plansStatic = kind == SHADOWMAP_VIEW_MAIN && ( data->shadowsEnabled || data->staticSunOnly );
	const bool staticDirty = plansStatic && PlanStaticCharts( *data );
	ShadowCasterVolume_t query; query.m_nPlaneCount=0;
	query.m_vecMins.Init(FLT_MAX,FLT_MAX,FLT_MAX); query.m_vecMaxs.Init(-FLT_MAX,-FLT_MAX,-FLT_MAX);
	bool needsCasters=sunShadows;
	// Overlay selection looks for moving casters in every candidate light (LocalShadowsMovingCaster reads this query's
	// snapshot next frame), so cover the candidates as well as the resident lights.
	for ( int i=0; !data->editorPreview && data->shadowsEnabled && i<g_Locals.Count(); ++i )
	{
		const LocalLight_t &light=g_Locals[i];
		if ( !(light.score>0) ) continue;
		needsCasters=true;
		if ( light.world.radius<=0 )
		{
			query.m_vecMins.Init(MIN_COORD_FLOAT,MIN_COORD_FLOAT,MIN_COORD_FLOAT);
			query.m_vecMaxs.Init(MAX_COORD_FLOAT,MAX_COORD_FLOAT,MAX_COORD_FLOAT);
		}
		else AddBounds(query.m_vecMins,query.m_vecMaxs,light.influence.mins,light.influence.maxs);
	}
	for ( int i=0;i<data->relevant.Count();++i )
	{
		if ( !data->realtimeLocals[i] ) continue;
		const LocalLight_t &light=LightByOwner(data->relevant[i]);
		needsCasters=true;
		if ( light.world.radius<=0 )
		{
			query.m_vecMins.Init(MIN_COORD_FLOAT,MIN_COORD_FLOAT,MIN_COORD_FLOAT);
			query.m_vecMaxs.Init(MAX_COORD_FLOAT,MAX_COORD_FLOAT,MAX_COORD_FLOAT);
		}
		else AddBounds(query.m_vecMins,query.m_vecMaxs,light.influence.mins,light.influence.maxs);
	}
	// Baked-only locals never require caster input. Sun still needs every
	// outside-BSP/upstream registration for conservative depth coverage.
	if ( sunShadows )
	{
		query.m_vecMins.Init(MIN_COORD_FLOAT,MIN_COORD_FLOAT,MIN_COORD_FLOAT);
		query.m_vecMaxs.Init(MAX_COORD_FLOAT,MAX_COORD_FLOAT,MAX_COORD_FLOAT);
	}
	// Static charts need the casters of every wanted light, not only of the lights resident for this receiver.
	if ( staticDirty )
	{
		needsCasters=true;
		const int staticOwners=g_Locals.Count()+g_Dynamic.Count();
		for ( int i=0;i<staticOwners;++i )
		{
			const LocalLight_t &light=LightByOwner(i<g_Locals.Count() ? i : (i-g_Locals.Count())|kDynamicOwnerBit);
			if ( !light.staticWanted ) continue;
			if ( light.world.radius<=0 )
			{
				query.m_vecMins.Init(MIN_COORD_FLOAT,MIN_COORD_FLOAT,MIN_COORD_FLOAT);
				query.m_vecMaxs.Init(MAX_COORD_FLOAT,MAX_COORD_FLOAT,MAX_COORD_FLOAT);
			}
			else AddBounds(query.m_vecMins,query.m_vecMaxs,light.influence.mins,light.influence.maxs);
		}
	}
	if ( ( data->shadowsEnabled || data->staticSunOnly || staticDirty || projectedWork ) && needsCasters )
	{
		VPROF_BUDGET( "ShadowMapsDX12::EnumerateCasters", "Shadowmaps" );
		CollectReceiverCasters(*data,query);
		if ( sunShadows ) AddReportVolume( *data, -7, query );
	}
	data->stats.casters = data->casters.Count() + data->immutable->geometry.Count();
	data->stats.relevantLights=data->relevant.Count()+(data->editorPreview ? g_EditorDirectionals.Count() : (hasSun?1:0));
	Vector supportedMins=map.worldMins,supportedMaxs=map.worldMaxs;
	{
		VPROF_BUDGET( "ShadowMapsDX12::SupportedCasterBounds", "Shadowmaps" );
		AddBounds(supportedMins,supportedMaxs,receiverVolume.m_vecMins,receiverVolume.m_vecMaxs);
		for ( int c=0;c<data->casters.Count();++c ) AddBounds(supportedMins,supportedMaxs,data->casters[c].mins,data->casters[c].maxs);
		data->immutable->blocks.Expand( supportedMins, supportedMaxs );
		data->hasDetails=DetailObjectSystem()->GetShadowCasterBounds(data->detailMins,data->detailMaxs);
		if ( data->hasDetails ) AddBounds(supportedMins,supportedMaxs,data->detailMins,data->detailMaxs);
	}
	if ( data->shadowsEnabled || projectedWork )
	{
		VPROF_BUDGET( "ShadowMapsDX12::AllocateSlots", "Shadowmaps" );
		for ( int i=0;i<data->relevant.Count();++i )
		{
			LocalLight_t &light=LightByOwner(data->relevant[i]);
			if ( !data->realtimeLocals[i] ) continue;
			// A common far plane only grows to cover supported geometry/views. Do
			// not shrink it on A->B->A receiver switches and thrash static depth.
			// This is projection coverage, never an illumination-radius cutoff.
			if ( light.world.radius<=0 && ShadowMapScene_LocalFar(light.world,supportedMins,supportedMaxs)>light.influence.zFar )
				ShadowMapScene_LocalInfluence(light.world,supportedMins,supportedMaxs,light.influence);
		}
		if ( ( g_WorkCellsNeeded || projectedWork ) &&
			!ReconfigureWorkPage( g_WorkCellSize, BandSlotSize( g_ShadowRes ), g_WorkCellsNeeded ) )
		{
			++data->stats.residencyFailures; Fail(SHADOWMAP_ERR_RESIDENCY); return AbortView(*data);
		}
		for ( int i=0;i<data->relevant.Count();++i )
		{
			LocalLight_t &light=LightByOwner(data->relevant[i]);
			if ( !data->realtimeLocals[i] ) continue;
			bool all=true;
			for ( int f=0;f<light.faceCount;++f ) all=all && AllocateSlot(data->relevant[i],f);
			if ( !all ) { ReleaseOwnerSlots(data->relevant[i]); data->realtimeLocals[i]=false; }
			else data->stats.pages = 1;
		}
	}
	if ( ( data->shadowsEnabled || data->staticSunOnly || staticDirty || projectedWork ) &&
		!DistributeCasters( *data ) ) return AbortView( *data );
	if ( staticDirty && !RenderStaticCharts( *data, !g_StaticPrimed ) ) return AbortView( *data );
	if ( plansStatic ) RecordStaticAtlasStats( *data );
	{
		VPROF_BUDGET( "ShadowMapsDX12::BuildLocals", "Shadowmaps" );
		for ( int i=0;i<data->relevant.Count();++i ) if ( !BuildLocal(*data,data->relevant[i],i) ) return AbortView(*data);
	}
	if ( editorSun )
	{
		DX12LightingSelectedLight sun={};
		sun.lightId=editorSun->id;
		CopyVector3(editorSun->travel,sun.direction);
		CopyVector3(editorSun->radiance,sun.radiance);
		if ( !BuildSun( *data, setup, clip, forward, projection, sun, sunShadows ) ) return AbortView( *data );
	}
	else if ( hasSun && ( data->shadowsEnabled || data->staticSunOnly ) &&
		!BuildSun( *data, setup, clip, forward, projection, g_Selected[g_Sun], true ) ) return AbortView( *data );
	BuildViewShadowSlots(*data);
	// S3 -> C4: the view's runtime lights become ABI 7 records, depth bins and tile words; the builder owns the depth
	// sort, the record rows and the culling constants (cShadowView1.xyz, cSunIdentity.zw).
	{
		VPROF_BUDGET( "ShadowMapsDX12::BuildLightCull", "Shadowmaps" );
		const int localCount=data->relevant.Count();
		const int extraDirectionals=editorSun ? g_EditorDirectionals.Count()-1 : 0;
		const int sourcesCount=localCount+extraDirectionals;
		DX12LightCullLight *sources=LightCullDX12::Sources(sourcesCount);
		for ( int l=0;l<data->relevant.Count();++l )
		{
			const int owner=data->relevant[l];
			const LocalLight_t &local=LightByOwner(owner);
			const DX12LightingSelectedLight &source=local.selected;
			DX12LightCullLight &out=sources[l];
			const float cullRadius=local.cullRadius>0 ? local.cullRadius : local.shadowFar;
			out=LightCullDX12::LocalLight( source, cullRadius );
			out.owner = uint32( ( owner & kDynamicOwnerBit ) ? g_Locals.Count() + ( owner & ~kDynamicOwnerBit ) : owner );
			if ( local.projectedRow >= 0 )
			{
				memset( out.radiance, 0, sizeof( out.radiance ) );
				out.innerConeCos = out.outerConeCos;
				out.constantAttn = 1;
				out.linearAttn = out.quadraticAttn = out.exponent = out.capDist = out.fadeEnd = 0;
				out.fadeStart = float( local.projectedRow );
				continue;
			}
			// Option D: the bake removed this light's direct term everywhere inside cullRadius, so the record always
			// carries the whole styled radiance. The top-N choice only selects the moving-caster overlay and the shadow
			// slot's fade weight, never whether the light is lit.
			const float style=data->editorPreview ? 1.0f : data->packet.styles[source.style];
			for ( int c=0;c<3;++c ) out.radiance[c]*=style;
		}
		int next=localCount;
		for ( int i=0; editorSun && i<g_EditorDirectionals.Count(); ++i )
		{
			if ( i==g_EditorSun ) continue;
			const EditorDirectional_t &light=g_EditorDirectionals[i];
			DX12LightCullLight &out=sources[next++];
			out=LightCullDX12::DirectionalLight( light.travel, light.radiance );
			out.owner=uint32(g_Locals.Count()+g_Dynamic.Count()+i);
		}
		DX12LightCullView cullView;
		memset(&cullView,0,sizeof(cullView));
		cullView.eye=setup.origin; cullView.forward=forward; cullView.right=right; cullView.up=up; cullView.worldToClip=clip;
		cullView.width=setup.width; cullView.height=setup.height;
		cullView.zNear=setup.zNear;
		DX12ViewShadowSlots slots; ShadowMapsDX12_ViewShadowSlots(slots);
		LightCullDX12::Build(cullView,sourcesCount,&slots);
		LightCullDX12::ApplyToPacket(data->packet);
	}
	data->volumeFirstWord = data->volumeWordCount = 0;
	if ( g_VolumeScope && data->kind == SHADOWMAP_VIEW_MAIN )
	{
		for ( uint32 i = 0; i < data->packet.recordCount; ++i )
		{
			if ( !( data->packet.records[i].slots & DX12_LIGHT_SLOT_VOLUMETRIC ) ) continue;
			if ( i < 32 ) data->volumeFirstWord |= 1u << i;
			data->volumeWordCount = ( i >> 5 ) + 1;
		}
	}
	data->packet.viewportX=setup.x; data->packet.viewportY=setup.y; data->packet.viewportWidth=setup.width; data->packet.viewportHeight=setup.height;
	data->packet.staticAtlasTarget=nullptr; data->packet.workPageTarget=nullptr;
	// The packet's two shadow textures: the static atlas when any record points into it, the work page for overlays.
	for ( int i=0;i<data->viewLightSlots.Count();++i )
	{
		if ( (data->viewLightSlots[i]&DX12_LIGHT_SLOT_STATIC_MASK)!=DX12_LIGHT_SLOT_NONE )
			data->packet.staticAtlasTarget=g_StaticAtlas.target;
		if ( ((data->viewLightSlots[i]>>DX12_LIGHT_SLOT_OVERLAY_SHIFT)&DX12_LIGHT_SLOT_STATIC_MASK)!=DX12_LIGHT_SLOT_NONE )
			data->packet.workPageTarget=g_WorkPage.target;
	}
	// Lease the final page even for a fully reused view. Leasing before BuildLocal would make this
	// receiver look like an outstanding reader and force a page copy on every ownership change.
	data->Lease( data->packet.workPageTarget );
	// Shadows off keeps the static charts sampled (4.3) and drops only the per-frame work. The unshadowed flag is for a
	// view with no chart and no static sun at all.
	if ( !data->shadowsEnabled && !data->staticSunOnly && !data->packet.staticAtlasTarget && !data->packet.workPageTarget )
		constants.cShadowView1[3]|=DX12_SHADOW_VIEW_UNSHADOWED;
	DetailObjectSystem()->GetShadowReport(data->detailReport);
	PublishSuppressedBeams(*data);
	if ( constants.cShadowView0[3]==DX12_SHADOW_DEBUG_CASTER_BOUNDS )
	{
		VPROF_BUDGET( "ShadowMapsDX12::DebugCasterBounds", "Shadowmaps" );
		const CUtlVector<ShadowMapSceneCaster_t> *streams[] = { &data->casters, &data->immutable->geometry };
		for ( const auto *stream : streams )
			for ( const auto &caster : *stream )
				debugoverlay->AddBoxOverlay( vec3_origin, caster.mins, caster.maxs, vec3_angle,
					caster.immutable ? 0 : 255, caster.immutable ? 255 : 64, 64, 32, 0 );
	}
	if ( g_ViewFailed ) return AbortView(*data);
	// Nonzero-view status remains Pending until EndView replay completes.
	// PollCompletedViews owns its sole terminal consumption after that point.
	{
		VPROF_BUDGET( "ShadowMapsDX12::BeginView.UploadPacket", "Shadowmaps" );
		g_Lighting->BeginView(data->packet);
	}
	g_ViewStack.AddToTail(data); return true;
}
void ShadowMapsDX12_EndReceiverView()
{
	VPROF_BUDGET( "ShadowMapsDX12_EndReceiverView", "Shadowmaps" );
	if ( !g_ViewStack.Count() ) return;
	CShadowViewData *data=g_ViewStack.Tail(); g_ViewStack.Remove(g_ViewStack.Count()-1);
	{
		VPROF_BUDGET( "ShadowMapsDX12::EndView", "Shadowmaps" );
		g_Lighting->EndView();
	}
	ShadowFrameViewStats_t &frame=g_FrameViewStats[data->kind];
	++frame.views; frame.depthRenders+=data->stats.depthRenders;
	frame.rigidLayerRebuilds+=data->stats.rigidLayerRebuilds; frame.overlayCasterDraws+=data->stats.overlayCasterDraws;
	frame.rigidLayerBypasses+=data->stats.rigidLayerBypasses; frame.invalidRigidLayers+=data->stats.invalidRigidLayers;
	data->active=false;
	// The parent bracket's own set (empty for non-main kinds) is current again once this view pops.
	data->suppressedBeams.RemoveAll();
	data->AddRef(); g_PendingViews.AddToTail(data);
	PollCompletedViews();
	if ( g_ViewStack.Count() )
	{
		const ShadowMapDetailOrientation_t &parent=g_ViewStack.Tail()->detail;
		DetailObjectSystem()->SnapshotShadowOrientation(parent.m_vecViewOrigin,parent.m_vecViewForward,parent.m_vecViewRight,parent.m_vecViewUp);
	}
}
const DX12LightingViewPacketV2 *ShadowMapsDX12_CurrentLightingView()
{
	return g_ViewStack.Count() ? &g_ViewStack.Tail()->packet : (g_SlotView ? &g_SlotView->packet : nullptr);
}
float ShadowMapsDX12_MainLocalShadowNear()
{
	return g_LastMain ? g_LastMain->localShadowNear : 16.0f;
}
// S3 -> C4 handoff (ishaderapidx12lighting.h): the chart slots of the view being built, or of the last published
// view once its build returned. Static slots come first, then the top-N overlay slots.
void ShadowMapsDX12_ViewShadowSlots( DX12ViewShadowSlots &out )
{
	out.slots=NULL; out.slotCount=0; out.lightSlots=NULL; out.lightSlotCount=0;
	if ( !g_SlotView ) return;
	out.slots=g_SlotView->viewShadowSlots.Base(); out.slotCount=(uint32)g_SlotView->viewShadowSlots.Count();
	out.lightSlots=g_SlotView->viewLightSlots.Base(); out.lightSlotCount=(uint32)g_SlotView->viewLightSlots.Count();
}
// S3: a moved entity enters the static layer when its chart can hold it: a brush, or a rigid one-bone studio prop —
// the same geometry BuildRigidCasterContent certifies. Skinned characters and other animating models stay overlay.
void ShadowMapsDX12_OnCasterMoved( IClientRenderable *renderable, const Vector &oldMins, const Vector &oldMaxs, const Vector &newMins, const Vector &newMaxs )
{
	IClientUnknown *unknown=renderable ? renderable->GetIClientUnknown() : NULL;
	C_BaseEntity *entity=unknown ? unknown->GetBaseEntity() : NULL;
	if ( entity && !entity->AdvanceShadowDepthRevision() ) ShadowMapsDX12_InvalidateCasterRegistration(renderable);
	if ( renderable )
		CacheCasterSkyRegion( renderable, entity ? entity->GetAbsOrigin() : renderable->GetRenderOrigin() );
	++g_CasterContentGeneration;
	if ( !g_CasterContentGeneration ) ShadowMapsDX12_InvalidateCasterRegistration();
	for ( int l=0;l<g_Locals.Count();++l )
	{
		LocalLight_t &local=g_Locals[l];
		for ( int f=0;f<local.faceCount;++f )
		{
			ShadowCache_t &cache=local.cache[f];
			// Uninitialized/pending faces are conservatively notified; initialized
			// faces include their committed camera; a pending replacement is
			// conservatively covered even before its volume is initialized.
			if ( !cache.valid || cache.pending ||
				BoxInVolume(local.faceVolumes[f],oldMins,oldMaxs) || BoxInVolume(local.faceVolumes[f],newMins,newMaxs) )
			{
				++cache.notifications;
				// Wrap cannot alias a stamp, even in the theoretical 2^64-event case.
				if ( !cache.notifications ) cache.committedFrame=-1;
				cache.dirty=true;
			}
		}
	}
	for ( int l=0;l<g_Dynamic.Count();++l )
	{
		LocalLight_t &local=g_Dynamic[l];
		// Projected charts compare the actual face's notification and registration revisions. An unrelated
		// renderable moving inside the cone (particles, viewmodel, owner) is not a caster change.
		if ( local.projectedRow >= 0 && entity ) continue;
		for ( int f=0;f<local.faceCount;++f )
		{
			ShadowCache_t &cache=local.cache[f];
			if ( !cache.valid || cache.pending ||
				BoxInVolume(local.faceVolumes[f],oldMins,oldMaxs) || BoxInVolume(local.faceVolumes[f],newMins,newMaxs) )
			{
				++cache.notifications;
				if ( !cache.notifications ) cache.committedFrame=-1;
				cache.dirty=true;
			}
		}
	}
	// S3: a static caster moving invalidates exactly the static charts whose frustum sees it, through the same caster
	// key notification the local charts use. Skinned models are overlay-only and never invalidate a static chart.
	const bool moved=oldMins!=newMins || oldMaxs!=newMaxs;
	if ( moved && g_StaticLayerCasters.Find(renderable)!=g_StaticLayerCasters.InvalidHandle() )
	{
		for ( int l=0;l<g_Locals.Count();++l ) for ( int f=0;f<g_Locals[l].faceCount;++f )
		{
			StaticChart_t &chart=g_Locals[l].staticChart[f];
			if ( chart.valid && !chart.dirty &&
				( BoxInVolume( chart.volume, oldMins, oldMaxs ) || BoxInVolume( chart.volume, newMins, newMaxs ) ) )
			{
				chart.dirty=true; ++g_FrameStaticInvalidations; ++g_StaticInvalidationsTotal;
			}
		}
		for ( int l=0;l<g_Dynamic.Count();++l ) for ( int f=0;f<g_Dynamic[l].faceCount;++f )
		{
			StaticChart_t &chart=g_Dynamic[l].staticChart[f];
			if ( chart.valid && !chart.dirty &&
				( BoxInVolume( chart.volume, oldMins, oldMaxs ) || BoxInVolume( chart.volume, newMins, newMaxs ) ) )
			{
				chart.dirty=true; ++g_FrameStaticInvalidations; ++g_StaticInvalidationsTotal;
			}
		}
	}
	for ( int c=0;c<4;++c )
	{
		SunCascadeTargets_t &sun=g_SunCascades;
		ShadowCache_t &cache=sun.caches[c];
		if ( !cache.valid || cache.pending || BoxInVolume(sun.volumes[c],oldMins,oldMaxs) ||
			BoxInVolume(sun.volumes[c],newMins,newMaxs) )
		{
			++cache.notifications;
			if ( !cache.notifications ) cache.committedFrame=-1;
			cache.dirty=true;
		}
	}
}
void ShadowMapsDX12_InvalidateCasterRegistration( IClientRenderable *renderable )
{
	IClientUnknown *unknown=renderable ? renderable->GetIClientUnknown() : NULL;
	C_BaseEntity *entity=unknown ? unknown->GetBaseEntity() : NULL;
	++g_CasterContentGeneration;
	bool wrapped=++g_CasterRegistrationGeneration==0;
	if ( wrapped ) ++g_CasterRegistrationGeneration;
	if ( renderable && g_StaticLayerCasters.Find(renderable)!=g_StaticLayerCasters.InvalidHandle() )
		if ( !++g_StaticLayerGeneration ) ++g_StaticLayerGeneration;
	// Stamp from a global sequence, not a constructor-reset local counter:
	// pointer/EHANDLE reuse cannot alias an older rigid registration key.
	if ( entity ) entity->SetShadowDepthRegistrationRevision(g_CasterRegistrationGeneration);
	if ( renderable )
	{
		int skyIndex = g_CasterSkyRegions.Find( renderable );
		if ( skyIndex != g_CasterSkyRegions.InvalidIndex() ) g_CasterSkyRegions.RemoveAt( skyIndex );
	}
	if ( renderable && !wrapped ) return;
	// Unspecified invalidation and theoretical wraps cannot be localized.
	for ( int l=0;l<g_Locals.Count();++l ) for ( int f=0;f<g_Locals[l].faceCount;++f )
	{
		ShadowCache_t &cache=g_Locals[l].cache[f];
		if ( wrapped ) cache.committedFrame=-1;
		cache.rigidValid=false; cache.pendingRigidInputsInvalidated=true;
	}
	for ( int l=0;l<g_Dynamic.Count();++l ) for ( int f=0;f<g_Dynamic[l].faceCount;++f )
	{
		ShadowCache_t &cache=g_Dynamic[l].cache[f];
		if ( wrapped || g_Dynamic[l].projectedRow >= 0 ) cache.committedFrame=-1;
		cache.rigidValid=false; cache.pendingRigidInputsInvalidated=true;
	}
	for ( int c=0;c<4;++c )
	{
		ShadowCache_t &cache=g_SunCascades.caches[c];
		if ( wrapped ) cache.committedFrame=-1;
		cache.rigidValid=false; cache.pendingRigidInputsInvalidated=true;
	}
}
void ShadowMapsDX12_InvalidateStatic()
{
	InvalidateShadowDepthCaches();
	ClearStaticPropModelVisibility();
}
int ShadowMapsDX12_CasterSkyRegion( IClientRenderable *renderable )
{
	if ( !renderable ) return -1;
	int index = CasterSkyIndex(renderable,false);
	if ( index != g_CasterSkyRegions.InvalidIndex() && g_CasterSkyRegions[index].mapCounter == g_MapCounter )
		return g_CasterSkyRegions[index].region;
	IClientUnknown *unknown = renderable->GetIClientUnknown();
	C_BaseEntity *entity = unknown ? unknown->GetBaseEntity() : NULL;
	const Vector &origin = entity ? entity->GetAbsOrigin() : renderable->GetRenderOrigin();
	return CacheCasterSkyRegion( renderable, origin );
}
bool ShadowMapsDX12_IsSkyClipExemptAtPoint( int leaf, const Vector &point, int receiverRegion )
{
	if ( receiverRegion < 0 || !point.IsValid() ) return false;
	int index = g_DetailLeafSkyRegions.Find( leaf );
	if ( index == g_DetailLeafSkyRegions.InvalidIndex() )
	{
		index = g_DetailLeafSkyRegions.Insert( leaf );
		g_DetailLeafSkyRegions[index] = SunSkyRegionForPoint( point );
	}
	return g_DetailLeafSkyRegions[index] == receiverRegion;
}
void ShadowMapsDX12_SetShadowCasterSkyClipExempt( bool exempt )
{
	if ( g_CasterDraw ) g_CasterDraw->SetCasterClipExempt( exempt );
}

namespace
{
bool ParseSpawnInteger( const char *text, int &value )
{
	char *end;
	long parsed = strtol( text, &end, 10 );
	if ( !*text || *end || parsed < 0 || parsed > INT_MAX )
		return false;
	value = (int)parsed;
	return true;
}

void ShadowSpawnRenderablesCommand( const CCommand &args )
{
	const char *usage = "Usage: r_shadowmap_spawn_renderables <count> [model] [ox oy oz] [gridX gridY] [sx sy sz]\n";
	int argc = args.ArgC(), count;
	if ( ( argc != 2 && argc != 3 && argc != 6 && argc != 8 && argc != 11 ) ||
		!ParseSpawnInteger( args[1], count ) )
	{
		Warning( "%s", usage );
		return;
	}
	if ( count == 0 )
	{
		if ( !g_SpawnedRenderables.Count() )
			Msg( "ShadowMapSpawnRenderables: destroyed=0\n" );
		else
			DestroySpawnedRenderables();
		return;
	}
	if ( !engine->IsInGame() )
	{
		Warning( "ShadowMapSpawnRenderables: load a map before spawning renderables\n" );
		return;
	}

	const char *modelName = argc >= 3 ? args[2] : "models/props_junk/garbage_carboard001a.mdl";
	Vector origin( -448, -448, 8 ), spacing( 2, 2, 0 );
	int gridX = 17, gridY = 241;
	if ( argc >= 6 )
		origin.Init( V_atof( args[3] ), V_atof( args[4] ), V_atof( args[5] ) );
	if ( argc >= 8 && ( !ParseSpawnInteger( args[6], gridX ) || !ParseSpawnInteger( args[7], gridY ) ) )
	{
		Warning( "%s", usage );
		return;
	}
	if ( argc == 11 )
		spacing.Init( V_atof( args[8] ), V_atof( args[9] ), V_atof( args[10] ) );
	if ( gridX <= 0 || gridY <= 0 || !origin.IsValid() || !spacing.IsValid() )
	{
		Warning( "ShadowMapSpawnRenderables: require finite coordinates and positive grid dimensions\n" );
		return;
	}

	const model_t *model = modelinfo->FindOrLoadModel( modelName );
	if ( !model || !filesystem->FileExists( modelName, "GAME" ) ||
		modelinfo->GetModelType( model ) != mod_studio || !modelinfo->GetStudiomodel( model ) )
	{
		Warning( "ShadowMapSpawnRenderables: missing or invalid studio model %s\n", modelName );
		return;
	}
	// Loading a model does not necessarily give it an index usable by client entities.
	if ( modelinfo->GetModelIndex( modelName ) == -1 && modelinfo->RegisterDynamicModel( modelName, true ) == -1 )
	{
		Warning( "ShadowMapSpawnRenderables: cannot register model %s\n", modelName );
		return;
	}

	DestroySpawnedRenderables();
	int nonNetworkable = ClientEntityList().NumberOfEntities( true ) - ClientEntityList().NumberOfEntities( false );
	if ( count > NUM_ENT_ENTRIES - MAX_EDICTS - 1 - nonNetworkable )
	{
		Warning( "ShadowMapSpawnRenderables: insufficient client-only entity slots for %d renderables\n", count );
		return;
	}
	g_SpawnedRenderables.EnsureCapacity( count );
	for ( int i = 0; i < count; ++i )
	{
		CShadowMapFixtureRenderable *entity = new CShadowMapFixtureRenderable;
		if ( !entity->InitializeAsClientEntity( modelName, false ) )
		{
			entity->Release();
			DestroySpawnedRenderables();
			Warning( "ShadowMapSpawnRenderables: failed to initialize renderable %d for %s\n", i, modelName );
			return;
		}
		entity->SetAbsOrigin( origin + Vector( ( i % gridX ) * spacing.x, ( i / gridX ) * spacing.y, spacing.z ) );
		entity->SetAbsAngles( vec3_angle );
		// Refresh the registered leaf-system bounds after positioning; no think/update loop is needed.
		entity->AddToLeafSystem( false );
		EHANDLE handle = entity;
		g_SpawnedRenderables.AddToTail( handle );
	}
	Msg( "ShadowMapSpawnRenderables: spawned=%d model=%s\n", count, modelName );
}


void PrintStats( const ShadowStats_t &s )
{
	Msg("Shadowmaps: selectedLights=%u relevantLights=%u pages=%u casters=%u staticRedraws=%u dynamicRedraws=%u depthCopies=%u residencyFailures=%u\n",
		s.selectedLights,s.relevantLights,s.pages,s.casters,s.staticRedraws,s.dynamicRedraws,s.depthCopies,s.residencyFailures);
	Msg("Shadowmaps overlays: resident=%u transitioning=%u promotions=%u demotions=%u (top-N moving-caster overlays; sun excluded)\n",
		s.overlayLights,s.transitioningOverlays,s.promotions,s.demotions);
	if ( g_TemporalCharts )
	{
		for ( const LocalLight_t &light : g_Locals )
		{
			if ( !light.staticWanted || !light.faceCount ) continue;
			const StaticChart_t &chart = light.staticChart[0];
			Msg( "Shadowmaps history: light=%u xyz=%.2f %.2f %.2f side=%d samples=%d overlay=%d\n",
				light.selected.lightId, light.world.origin.x, light.world.origin.y, light.world.origin.z,
				chart.size, chart.samples, light.workSelected && light.slot[0] >= 0 ? WorkSlotSize( light ) : 0 );
		}
	}
	Msg("Shadowmaps depthWork: frame=%u renders=%u pageCopies=%u; lastView depthRenders=%u deferredCharts=%u initializingCharts=%u reusedCharts=%u pageCopies=%u crossFrameReusedCharts=%u crossFrameReusedSunCharts=%u uncertifiedCasters=%u rigidLayerRebuilds=%u overlayCasterDraws=%u\n",
		g_DepthFrame,g_FrameDepthRenders,FramePageCopies(),s.depthRenders,s.deferredCharts,s.initializingCharts,s.reusedCharts,s.pageCopies,
		s.crossFrameReusedCharts,s.crossFrameReusedSunCharts,s.uncertifiedCasters,s.rigidLayerRebuilds,s.overlayCasterDraws);
	Msg( "Shadowmaps cascades: full=%u scroll=%u strips=%u stripCasters=%u reusedPixels=%llu side=%d\n",
		s.cascadeFull, s.cascadeScroll, s.cascadeStrips, s.cascadeStripCasters, s.cascadeReusePixels, g_ShadowRes.csm );
	Msg("Shadowmaps footprint: footprintRestorePixels=%llu fullRestores=%u (work restores only)\n",s.footprintRestorePixels,s.fullRestores);
	Msg( "Shadowmaps saved pixels: ring=%llu sparse=%llu\n", s.ringSavedPixels, s.sparseSavedPixels );
	Msg("Shadowmaps copyTraffic: depthCopyPixels=%llu depthCopyBytes=%llu frameDepthCopyPixels=%llu frameDepthCopyBytes=%llu (D32 read+write, all restores)\n",s.depthCopyPixels,s.depthCopyPixels*8,g_FrameDepthCopyPixels,g_FrameDepthCopyPixels*8);
	const ShadowFullRestoreReasons_t &r=s.fullRestoreReasons;
	Msg("Shadowmaps fullRestoreReasons: unknownPrev=%u rebuild=%u matrix=%u depth=%u slot=%u target=%u source=%u cow=%u rope=%u customDraw=%u nonfinite=%u wNonPositive=%u invalidBounds=%u unknownGeometry=%u queuedRope=%u boundsCoverChart=%u\n",
		r.unknownPrev,r.rebuild,r.matrix,r.depth,r.slot,r.target,r.source,r.cow,r.rope,r.customDraw,r.nonfinite,r.wNonPositive,r.invalidBounds,r.unknownGeometry,r.queuedRope,r.boundsCoverChart);
	Msg("Shadowmaps frameRigid: frame=%u rigidLayerRebuilds=%u\n",g_DepthFrame,g_FrameRigidLayerRebuilds);
	for ( int k=0;k<=SHADOWMAP_VIEW_VIEWMODEL;++k ) if ( g_FrameViewStats[k].views )
	{
		const ShadowFrameViewStats_t &v=g_FrameViewStats[k];
		Msg("Shadowmaps viewDepth: kind=%d views=%u renders=%u rigidLayerRebuilds=%u overlayCasterDraws=%u rigidLayerBypasses=%u invalidRigidLayers=%u\n",
			k,v.views,v.depthRenders,v.rigidLayerRebuilds,v.overlayCasterDraws,v.rigidLayerBypasses,v.invalidRigidLayers);
	}
	Msg("Shadowmaps sunPool: sharedCascadeClean=%llu sharedCascadeWork=%llu sharedCascadeRigid=%llu viewModelSun=%llu\n",
		g_SunCascades.clean,g_SunCascades.work,g_SunCascades.rigid,g_ViewModelSun);
	Msg("Shadowmaps staticSun: sharedClean=%llu sharedWork=%llu cowSpares=%d\n",g_StaticSunClean,g_StaticSunWork,g_SunSpares.Count());
	Msg("Shadowmaps workPage: side=%d slot=%d capacity=%d free=%d generation=%u\n",
		g_WorkPage.target ? g_WorkPage.side : 0, g_WorkPage.slotSize, g_WorkPage.capacity,
		g_WorkSlotsFree.Count(),g_WorkPage.generation);
	const ShadowStats_t &atlas = g_LastMain ? g_LastMain->stats : s;
	Msg( "Shadowmaps staticAtlas: size=%dx%d format=%s bytes=%llu wanted=%u placed=%u pending=%u unplaced=%u "
		"texels=%llu chartsPerFrame=%d renders=%u invalidations=%u rendersTotal=%llu invalidationsTotal=%llu\n",
		g_ShadowRes.page, g_ShadowRes.page, g_TemporalCharts ? "RGBA16" : "D32",
		uint64( g_ShadowRes.page ) * g_ShadowRes.page * ( g_TemporalCharts ? 8 : 4 ),
		atlas.staticWanted, atlas.staticPlaced, atlas.staticPending, atlas.staticUnplaced, atlas.staticTexels,
		kStaticChartsPerFrame, atlas.staticChartRenders, atlas.staticInvalidations, g_StaticRendersTotal,
		g_StaticInvalidationsTotal );
	Msg( "Shadowmaps staticResidency: receiverWanted=%u receiverReady=%u receiverUnplaced=%u sleeping=%u "
		"initial=%u refresh=%u refine=%u evicted=%u expired=%u resized=%u prefetchRenders=%u\n",
		atlas.staticReceiverWanted, atlas.staticReceiverReady, atlas.staticReceiverUnplaced, atlas.staticSleeping,
		atlas.staticInitial, atlas.staticRefresh, atlas.staticRefine, atlas.staticEvicted, atlas.staticExpired,
		atlas.staticResized, atlas.staticPrefetchRenders );
	Msg( "Shadowmaps staticRefresh: localDirty=%u registration=%u generation=%u range=%u\n",
		atlas.staticRefreshMoved, atlas.staticRefreshRegistration, atlas.staticRefreshGeneration,
		atlas.staticRefreshRange );
	for ( int i=0;i<g_FrameRigidEvents.Count();++i )
	{
		const ShadowRigidEvent_t &e=g_FrameRigidEvents[i];
		Msg("Shadowmaps rigidChart: kind=%d light=%d face=%d action=%d reasons=%u entity=%d keyFields=%u\n",
			e.kind,e.light,e.face,e.action,e.change.flags,e.change.entity.ToInt(),e.change.keyFields);
	}
}
void ShadowStatsCommand()
{
	PollCompletedViews();
	PrintStats(g_LastStats);
	if ( g_Highres )
	{
		DX12HighresMapStatus status={}; char error[256]={0};
		g_Highres->GetStatus(status,error,sizeof(error));
		uint64 videoUsage=0, videoBudget=0, dedicated=0;
		const bool videoKnown = g_ShaderAPIDX12 && g_ShaderAPIDX12->GetVideoMemory(videoUsage,videoBudget,dedicated);
		(void)dedicated;
		// Probes never gate admission: an unavailable grid names its reason and PBR models use the engine ambient cube.
		char probes[sizeof(status.probeError)+32]={0};
		if ( status.probeError[0] ) V_snprintf(probes,sizeof(probes)," probes: unavailable (%s)",status.probeError);
		else if ( status.probeBrickCount ) V_snprintf(probes,sizeof(probes)," probes: resident=%u bricks=%u bytes=%llu",
			status.probeBytes?1u:0u,status.probeBrickCount,static_cast<unsigned long long>(status.probeBytes));
		Msg("Highres: state=%u density=%u native=%llu layout=%llu faceLump=%u lightingLump=%u faces=%u pages=%u gpuBytes=%llu assetBytes=%llu vramUsage=%llu vramBudget=%llu error=\"%s\"%s\n",
			unsigned(status.state),status.density,static_cast<unsigned long long>(status.nativeMapGeneration),
			static_cast<unsigned long long>(status.layoutGeneration),status.faceLump,status.lightingLump,
			status.faceCount,status.pageCount,static_cast<unsigned long long>(status.gpuBytes),
			static_cast<unsigned long long>(status.assetBytes),static_cast<unsigned long long>(videoKnown?videoUsage:0),
			static_cast<unsigned long long>(videoKnown?videoBudget:0),error,probes);
	}
}
class CReportCasterSink : public IShadowCasterSink
{
public:
	void Add( IClientRenderable *renderable, bool isStaticProp, const Vector &, const Vector & ) override
	{
		entries.AddToTail(renderable);
		staticProps += isStaticProp;
	}
	void Reset() { entries.RemoveAll(); staticProps = 0; }
	CUtlVector<IClientRenderable *> entries;
	int staticProps = 0;
};
int PointerCompare( IClientRenderable * const *a, IClientRenderable * const *b )
{
	uintp x=(uintp)*a,y=(uintp)*b; return x<y?-1:x>y?1:0;
}
void JsonString( CUtlBuffer &out, const char *text )
{
	out.PutChar('"');
	for ( const unsigned char *p=(const unsigned char *)text;*p;++p )
	{
		if ( *p=='"' || *p=='\\' ) { out.PutChar('\\'); out.PutChar(*p); }
		else if ( *p<32 ) out.Printf("\\u%04x",(unsigned)*p);
		else out.PutChar(*p);
	}
	out.PutChar('"');
}
void WriteDepthWorkReport( CUtlBuffer &out )
{
	out.Printf("\"depthWork\":{\"frame\":%u,\"renders\":%u,\"pageCopies\":%u,\"rigidLayerRebuilds\":%u,\"depthCopyPixels\":%llu,\"depthCopyBytes\":%llu,"
		"\"reasonBits\":{\"noLayer\":1,\"clean\":2,\"projection\":4,\"depth\":8,\"slot\":16,\"target\":32,\"membership\":64,"
		"\"registration\":128,\"entityKey\":256,\"materialKey\":512,\"drawNotification\":1024,\"proofInvalidated\":2048,\"noCasters\":4096},"
		"\"keyFieldBits\":{\"transform\":1,\"identity\":4,\"appearance\":8,\"drawSettings\":16},\"views\":[",
		g_DepthFrame,g_FrameDepthRenders,FramePageCopies(),g_FrameRigidLayerRebuilds,g_FrameDepthCopyPixels,g_FrameDepthCopyPixels*8);
	bool comma=false;
	for ( int k=0;k<=SHADOWMAP_VIEW_VIEWMODEL;++k ) if ( g_FrameViewStats[k].views )
	{
		const ShadowFrameViewStats_t &v=g_FrameViewStats[k];
		out.Printf("%s{\"kind\":%d,\"views\":%u,\"depthRenders\":%u,\"rigidLayerRebuilds\":%u,\"overlayCasterDraws\":%u,\"rigidLayerBypasses\":%u,\"invalidRigidLayers\":%u}",
			comma ? "," : "",k,v.views,v.depthRenders,v.rigidLayerRebuilds,v.overlayCasterDraws,v.rigidLayerBypasses,v.invalidRigidLayers);
		comma=true;
	}
	out.PutString("],\"rigidEvents\":[");
	for ( int i=0;i<g_FrameRigidEvents.Count();++i )
	{
		const ShadowRigidEvent_t &e=g_FrameRigidEvents[i];
		out.Printf("%s{\"kind\":%d,\"light\":%d,\"face\":%d,\"action\":%d,\"reasons\":%u,\"entity\":%d,\"keyFields\":%u,\"model\":",
			i ? "," : "",e.kind,e.light,e.face,e.action,e.change.flags,e.change.entity.ToInt(),e.change.keyFields);
		C_BaseEntity *entity=e.change.entity.Get();
		const model_t *model=entity ? entity->GetModel() : NULL;
		JsonString(out,model ? modelinfo->GetModelName(model) : "");
		out.PutChar('}');
	}
	out.PutString("]},");
}
void ShadowReportCommand( const CCommand &args )
{
	if ( args.ArgC()!=2 ) { Warning("Usage: r_shadowmap_report <path>\n"); return; }
	PollCompletedViews();
	CShadowViewData *data=g_LastMain;
	if ( data ) data->AddRef();
	if ( !data ) { Warning("Shadowmaps: no completed main receiver view\n"); return; }
	CUtlBuffer out(0,0,CUtlBuffer::TEXT_BUFFER);
	const ShadowStats_t &s=data->stats;
	out.Printf("{\"schema\":1,\"counters\":{\"selectedLights\":%u,\"relevantLights\":%u,\"pages\":%u,\"casters\":%u,\"staticRedraws\":%u,\"dynamicRedraws\":%u,\"depthCopies\":%u,\"residencyFailures\":%u,\"depthRenders\":%u,\"deferredCharts\":%u,\"initializingCharts\":%u,\"reusedCharts\":%u,\"pageCopies\":%u,\"crossFrameReusedCharts\":%u,\"crossFrameReusedSunCharts\":%u,\"uncertifiedCasters\":%u,\"rigidLayerRebuilds\":%u,\"overlayCasterDraws\":%u,\"rigidLayerBypasses\":%u,\"invalidRigidLayers\":%u,\"overlayLights\":%u,\"transitioningOverlays\":%u,\"promotions\":%u,\"demotions\":%u,\"footprintRestorePixels\":%llu,\"fullRestores\":%u",
		s.selectedLights,s.relevantLights,s.pages,s.casters,s.staticRedraws,s.dynamicRedraws,s.depthCopies,s.residencyFailures,
		s.depthRenders,s.deferredCharts,s.initializingCharts,s.reusedCharts,s.pageCopies,
		s.crossFrameReusedCharts,s.crossFrameReusedSunCharts,s.uncertifiedCasters,s.rigidLayerRebuilds,s.overlayCasterDraws,
		s.rigidLayerBypasses,s.invalidRigidLayers,s.overlayLights,s.transitioningOverlays,s.promotions,s.demotions,
		s.footprintRestorePixels,s.fullRestores);
	out.Printf( ",\"cascadeFull\":%u,\"cascadeScroll\":%u,\"cascadeStrips\":%u,\"cascadeStripCasters\":%u,"
		"\"cascadeReusePixels\":%llu", s.cascadeFull, s.cascadeScroll, s.cascadeStrips, s.cascadeStripCasters,
		s.cascadeReusePixels );
	out.Printf(",\"depthCopyPixels\":%llu,\"depthCopyBytes\":%llu",s.depthCopyPixels,s.depthCopyPixels*8);
	out.Printf( ",\"ringSavedPixels\":%llu,\"sparseSavedPixels\":%llu", s.ringSavedPixels, s.sparseSavedPixels );
	const ShadowFullRestoreReasons_t &r=s.fullRestoreReasons;
	out.Printf(",\"fullRestoreReasons\":{\"unknownPrev\":%u,\"rebuild\":%u,\"matrix\":%u,\"depth\":%u,\"slot\":%u,\"target\":%u,\"source\":%u,\"cow\":%u,\"rope\":%u,\"customDraw\":%u,\"nonfinite\":%u,\"wNonPositive\":%u,\"invalidBounds\":%u,\"unknownGeometry\":%u,\"queuedRope\":%u,\"boundsCoverChart\":%u}},",
		r.unknownPrev,r.rebuild,r.matrix,r.depth,r.slot,r.target,r.source,r.cow,r.rope,r.customDraw,r.nonfinite,r.wNonPositive,r.invalidBounds,r.unknownGeometry,r.queuedRope,r.boundsCoverChart);
	WriteDepthWorkReport(out);
	out.PutString("\"casterValidation\":[");
	CReportCasterSink reported,exhaustive;
	for ( int v=0;v<data->volumes.Count();++v )
	{
		reported.Reset(); exhaustive.Reset();
		ClientLeafSystem()->EnumerateShadowCasters(data->volumes[v].volume,reported);
		// A normal report walks all BSP links. Check the actual warm sun index against
		// its non-static prefix before sorting destroys the first-visit draw order.
		const auto &volume = data->volumes[v].volume;
		int dynamicChecked = 0, orderMisses = 0;
		if ( data->volumes[v].light == -7 )
		{
			CReportCasterSink warm;
			const CUtlVector<ClientRenderHandle_t> noProps;
			ClientLeafSystem()->EnumerateDynamicShadowCasters( volume, warm, noProps );
			dynamicChecked = reported.entries.Count() - reported.staticProps;
			orderMisses = abs( dynamicChecked - warm.entries.Count() );
			for ( int i = 0; i < MIN( dynamicChecked, warm.entries.Count() ); ++i )
				orderMisses += warm.entries[i] != reported.entries[i];
		}
		ClientLeafSystem()->EnumerateShadowCastersExhaustive(data->volumes[v].volume,exhaustive);
		reported.entries.Sort(PointerCompare); exhaustive.entries.Sort(PointerCompare);
		int a=0,b=0,mismatch=0;
		while ( a<reported.entries.Count() || b<exhaustive.entries.Count() )
		{
			if ( a==reported.entries.Count() ) { mismatch+=exhaustive.entries.Count()-b; break; }
			if ( b==exhaustive.entries.Count() ) { mismatch+=reported.entries.Count()-a; break; }
			if ( reported.entries[a]==exhaustive.entries[b] ) { ++a; ++b; }
			else if ( (uintp)reported.entries[a]<(uintp)exhaustive.entries[b] ) { ++a; ++mismatch; }
			else { ++b; ++mismatch; }
		}
		// Exercise the actual spatial spans, not just the leaf registrations feeding them. Compare to a
		// full scan of the same frozen bounds so movement since this receiver was submitted is immaterial.
		int candidates = 0, blockMisses = 0;
		auto check = [&]( const CShadowCasterBlocks &blocks, int count, auto casterAt )
		{
			auto intersects = [&]( int i )
			{
				const auto &caster = casterAt( i );
				return BoxInVolume( volume, caster.mins, caster.maxs );
			};
			for ( int i = 0; i < count; ++i ) blockMisses += int( intersects( i ) );
			blocks.Query( volume, count, [&]( int i )
			{
				++candidates;
				blockMisses -= int( intersects( i ) );
			} );
		};
		check( data->dynamicBlocks, data->dynamicIndices.Count(),
			[&]( int i ) -> const auto & { return data->casters[data->dynamicIndices[i]]; } );
		check( data->immutable->blocks, data->immutable->geometry.Count(),
			[&]( int i ) -> const auto & { return data->immutable->geometry[i]; } );
		out.Printf("%s{\"light\":%d,\"cubeFace\":%d,\"testedCount\":%d,\"reportedCount\":%d,\"exhaustiveCount\":%d,"
			"\"reportedStaticProps\":%d,\"exhaustiveStaticProps\":%d,\"blockCandidates\":%d,\"blockMisses\":%d,"
			"\"dynamicChecked\":%d,\"dynamicOrderMisses\":%d,\"mismatchCount\":%d,\"exceeds4096\":%s}",
			v ? "," : "", data->volumes[v].light, data->volumes[v].cubeFace,
			exhaustive.entries.Count(), reported.entries.Count(), exhaustive.entries.Count(),
			reported.staticProps, exhaustive.staticProps, candidates, blockMisses, dynamicChecked, orderMisses, mismatch + blockMisses + orderMisses,
			exhaustive.entries.Count() > 4096 ? "true" : "false" );
	}
	const IDetailObjectSystem::ShadowReport_t &detail=data->detailReport;
	out.Printf("],\"detailCases\":[{\"name\":\"fast\",\"fast\":true,\"matched\":%s,\"count\":%d},{\"name\":\"ordinary\",\"fast\":false,\"matched\":%s,\"count\":%d}],\"mapState\":{",detail.m_bShadowLitSprites?"true":"false",detail.m_nFastSprites,detail.m_bShadowLitSprites?"true":"false",detail.m_nOrdinarySprites);
	const ShadowMapClientMapState &map=ShadowMapsDX12_MapState();
	out.Printf("\"featureMap\":%s,\"runtimeActive\":%s,\"mode\":%d,\"selectedLights\":%u,\"sun\":%d,\"error\":",map.featureMap?"true":"false",map.runtimeActive?"true":"false",map.selectedMode,map.lightCount,map.sunLightIndex);
	JsonString(out,g_Error[0]?g_Error:map.error);
	const CViewSetup &viewSetup=data->receiver;
	out.Printf("},\"receiver\":{\"kind\":%d,\"frame\":%u,\"generation\":%u,"
		"\"origin\":[%.9g,%.9g,%.9g],\"angles\":[%.9g,%.9g,%.9g],"
		"\"fov\":%.9g,\"aspect\":%.9g,\"near\":%.9g,\"far\":%.9g,"
		"\"viewport\":[%d,%d,%d,%d],\"orthographic\":%s}}\n",
		(int)data->kind,data->lastUsedFrame,data->packet.viewGeneration,
		viewSetup.origin.x,viewSetup.origin.y,viewSetup.origin.z,viewSetup.angles.x,viewSetup.angles.y,viewSetup.angles.z,
		viewSetup.fov,viewSetup.m_flAspectRatio,viewSetup.zNear,viewSetup.zFar,
		viewSetup.x,viewSetup.y,viewSetup.width,viewSetup.height,viewSetup.m_bOrtho?"true":"false");
	if ( filesystem->WriteFile(args[1],"GAME",out) ) Msg("Shadowmaps: wrote %s\n",args[1]);
	else Warning("Shadowmaps: cannot write %s\n",args[1]);
	data->Release();
}
ConCommand r_shadowmap_stats("r_shadowmap_stats",ShadowStatsCommand,"Show stats for the last shadow pass",FCVAR_NONE);
ConCommand r_shadowmap_report("r_shadowmap_report",ShadowReportCommand,"Save shadow data and caster checks as JSON",FCVAR_CHEAT);
ConCommand r_shadowmap_spawn_renderables( "r_shadowmap_spawn_renderables", ShadowSpawnRenderablesCommand,
	"Spawn client-only shadow caster fixtures: <count> [model] [ox oy oz] [gridX gridY] [sx sy sz]; 0 destroys them", FCVAR_CHEAT );
}
