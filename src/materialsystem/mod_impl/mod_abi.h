// Win64 material-system ABI. SDK bases own the vtables and inline-visible fields.
#pragma once

#include "materialsystem/IColorCorrection.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialvar.h"
#include "materialsystem/imesh.h"
#include "materialsystem/ishaderapi.h"
#include "materialsystem/itexture.h"
#include "shaderapi/ishaderutil.h"
#include "imatgeometryreplay_dx12.h"

namespace materialsystem_mod
{
class CMaterialSystem final : public IMaterialSystem, public IMaterialSystemDX12
{
public:
	// DX12 extensions (ours; see imatgpu_dx12.h).
	IMatRenderContextDX12 *QueryRenderContext( IMatRenderContext *context, const char *version ) override;
	ITexture *CreateRenderTarget( const RenderTargetDescDX12 &desc ) override;
	uint64 GetMaterialVarGeneration() const override;
	void SetDeferredLightingFlush( void ( *flush )() ) override;
	void GetRenderTargetFrameBufferDimensions( int &width, int &height ) override;
	void OverrideRenderTargetAllocation( bool rtAlloc ) override;
	ITexture *CreateNamedTextureFromBitsEx( const char *name, const char *group, int w, int h, int mips,
	    ImageFormat fmt, int srcBufferSize, byte *srcBits, int nFlags ) override;
	IMaterial *FindMaterialEx( const char *pMaterialName, const char *pTextureGroupName, int nContext,
	    bool complain = true, const char *pComplainPrefix = NULL ) override;
	bool IsMaterialPrecached( IMaterial *material ) override;
	void GetTextureStreamingStats( TextureStreamingStatsDX12 &stats ) override;

	// IMaterialSystem, in 2019's order.
	bool Connect( CreateInterfaceFn factory ) override;
	void Disconnect() override;
	void *QueryInterface( const char *pInterfaceName ) override;
	InitReturnVal_t Init() override;
	void Shutdown() override;
	CreateInterfaceFn Init( char const* pShaderAPIDLL, IMaterialProxyFactory *pMaterialProxyFactory, CreateInterfaceFn fileSystemFactory, CreateInterfaceFn cvarFactory=NULL ) override;
	void SetShaderAPI( char const *pShaderAPIDLL ) override;
	void SetAdapter( int nAdapter, int nFlags ) override;
	void ModInit() override;
	void ModShutdown() override;
	void SetThreadMode( MaterialThreadMode_t mode, int nServiceThread = -1 ) override;
	MaterialThreadMode_t GetThreadMode() override;
	bool IsRenderThreadSafe( ) override;
	void ExecuteQueued() override;
	bool UpdateConfig( bool bForceUpdate ) override;
	bool OverrideConfig( const MaterialSystem_Config_t &config, bool bForceUpdate ) override;
	IMaterialSystemHardwareConfig *GetHardwareConfig( const char *version, int *result ) override;
	const MaterialSystem_Config_t &GetCurrentConfigForVideoCard() const override;
	bool GetRecommendedConfigurationInfo( int nDXLevel, KeyValues * pKeyValues ) override;
	int GetDisplayAdapterCount() const override;
	int GetCurrentAdapter() const override;
	void GetDisplayAdapterInfo( int adapter, MaterialAdapterInfo_t& info ) const override;
	int GetModeCount( int adapter ) const override;
	void GetModeInfo( int adapter, int mode, MaterialVideoMode_t& info ) const override;
	void AddModeChangeCallBack( ModeChangeCallbackFunc_t func ) override;
	void GetDisplayMode( MaterialVideoMode_t& mode ) const override;
	bool SetMode( void* hwnd, const MaterialSystem_Config_t &config ) override;
	bool SupportsMSAAMode( int nMSAAMode ) override;
	const MaterialSystemHardwareIdentifier_t &GetVideoCardIdentifier( void ) const override;
	void SpewDriverInfo() const override;
	void GetBackBufferDimensions( int &width, int &height) const override;
	ImageFormat GetBackBufferFormat() const override;
	const AspectRatioInfo_t &GetAspectRatioInfo() const override;
	bool SupportsHDRMode( HDRType_t nHDRModede ) override;
	bool AddView( void* hwnd ) override;
	void RemoveView( void* hwnd ) override;
	void SetView( void* hwnd ) override;
	void BeginFrame( float frameTime ) override;
	void EndFrame( ) override;
	void Flush( bool flushHardware = false ) override;
	uint32 GetCurrentFrameCount() override;
	void SwapBuffers( ) override;
	void EvictManagedResources() override;
	void ReleaseResources(void) override;
	void ReacquireResources(void ) override;
	void AddReleaseFunc( MaterialBufferReleaseFunc_t func ) override;
	void RemoveReleaseFunc( MaterialBufferReleaseFunc_t func ) override;
	void AddRestoreFunc( MaterialBufferRestoreFunc_t func ) override;
	void RemoveRestoreFunc( MaterialBufferRestoreFunc_t func ) override;
	void AddEndFrameCleanupFunc( EndFrameCleanupFunc_t func ) override;
	void RemoveEndFrameCleanupFunc( EndFrameCleanupFunc_t func ) override;
	void OnLevelShutdown() override;
	bool AddOnLevelShutdownFunc( OnLevelShutdownFunc_t func, void * pUserData ) override;
	bool RemoveOnLevelShutdownFunc( OnLevelShutdownFunc_t func, void * pUserData ) override;
	void OnLevelLoadingComplete() override;
	void ResetTempHWMemory( bool bExitingLevel = false ) override;
	void HandleDeviceLost() override;
	int ShaderCount() const override;
	int GetShaders( int nFirstShader, int nMaxCount, IShader **ppShaderList ) const override;
	int ShaderFlagCount() const override;
	const char * ShaderFlagName( int nIndex ) const override;
	void GetShaderFallback( const char *pShaderName, char *pFallbackShader, int nFallbackLength ) override;
	IMaterialProxyFactory *GetMaterialProxyFactory() override;
	void SetMaterialProxyFactory( IMaterialProxyFactory* pFactory ) override;
	void EnableEditorMaterials() override;
	void EnableGBuffers() override;
	void SetInStubMode( bool bInStubMode ) override;
	void DebugPrintUsedMaterials( const char *pSearchSubString, bool bVerbose ) override;
	void DebugPrintUsedTextures( void ) override;
	void ToggleSuppressMaterial( char const* pMaterialName ) override;
	void ToggleDebugMaterial( char const* pMaterialName ) override;
	bool UsingFastClipping( void ) override;
	int StencilBufferBits( void ) override;
	void UncacheAllMaterials( ) override;
	void UncacheUnusedMaterials( bool bRecomputeStateSnapshots = false ) override;
	void CacheUsedMaterials( ) override;
	void ReloadTextures( ) override;
	void ReloadMaterials( const char *pSubString = NULL ) override;
	IMaterial * CreateMaterial( const char *pMaterialName, KeyValues *pVMTKeyValues ) override;
	IMaterial * FindMaterial( char const* pMaterialName, const char *pTextureGroupName, bool complain = true, const char *pComplainPrefix = NULL ) override;
	bool LoadKeyValuesFromVMTFile( KeyValues &vmtKeyValues, const char *pMaterialName, bool bUsesUNCFilename ) override;
	MaterialHandle_t FirstMaterial() const override;
	MaterialHandle_t NextMaterial( MaterialHandle_t h ) const override;
	MaterialHandle_t InvalidMaterial() const override;
	IMaterial* GetMaterial( MaterialHandle_t h ) const override;
	int GetNumMaterials( ) const override;
	ITexture * FindTexture( char const* pTextureName, const char *pTextureGroupName, bool complain = true, int nAdditionalCreationFlags = 0 ) override;
	bool IsTextureLoaded( char const* pTextureName ) const override;
	ITexture * CreateProceduralTexture( const char *pTextureName, const char *pTextureGroupName, int w, int h, ImageFormat fmt, int nFlags ) override;
	void BeginRenderTargetAllocation() override;
	void EndRenderTargetAllocation() override;
	ITexture * CreateRenderTargetTexture( int w, int h, RenderTargetSizeMode_t sizeMode, ImageFormat format, MaterialRenderTargetDepth_t depth = MATERIAL_RT_DEPTH_SHARED ) override;
	ITexture * CreateNamedRenderTargetTextureEx( const char *pRTName, int w, int h, RenderTargetSizeMode_t sizeMode, ImageFormat format, MaterialRenderTargetDepth_t depth = MATERIAL_RT_DEPTH_SHARED, unsigned int textureFlags = TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, unsigned int renderTargetFlags = 0 ) override;
	ITexture * CreateNamedRenderTargetTexture( const char *pRTName, int w, int h, RenderTargetSizeMode_t sizeMode, ImageFormat format, MaterialRenderTargetDepth_t depth = MATERIAL_RT_DEPTH_SHARED, bool bClampTexCoords = true, bool bAutoMipMap = false ) override;
	ITexture * CreateNamedRenderTargetTextureEx2( const char *pRTName, int w, int h, RenderTargetSizeMode_t sizeMode, ImageFormat format, MaterialRenderTargetDepth_t depth = MATERIAL_RT_DEPTH_SHARED, unsigned int textureFlags = TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, unsigned int renderTargetFlags = 0 ) override;
	void BeginLightmapAllocation( ) override;
	void EndLightmapAllocation( ) override;
	void CleanupLightmaps() override;
	int AllocateLightmap( int width, int height, int offsetIntoLightmapPage[2], IMaterial *pMaterial ) override;
	int AllocateWhiteLightmap( IMaterial *pMaterial ) override;
	void UpdateLightmap( int lightmapPageID, int lightmapSize[2], int offsetIntoLightmapPage[2], float *pFloatImage, float *pFloatImageBump1, float *pFloatImageBump2, float *pFloatImageBump3 ) override;
	int GetNumSortIDs( ) override;
	void GetSortInfo( MaterialSystem_SortInfo_t *sortInfoArray ) override;
	void GetLightmapPageSize( int lightmap, int *width, int *height ) const override;
	void ResetMaterialLightmapPageInfo() override;
	bool IsStereoSupported() override;
	bool IsStereoActiveThisFrame() const override;
	void NVStereoUpdate() override;
	void ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil = false ) override;
	void SpinPresent( uint nFrames ) override;
	IMatRenderContext * GetRenderContext() override;
	void BeginUpdateLightmaps( void ) override;
	void EndUpdateLightmaps( void ) override;
	MaterialLock_t Lock() override;
	void Unlock( MaterialLock_t ) override;
	IMatRenderContext *CreateRenderContext( MaterialContextType_t type ) override;
	IMatRenderContext *SetRenderContext( IMatRenderContext * ) override;
	bool SupportsCSAAMode( int nNumSamples, int nQualityLevel ) override;
	void RemoveModeChangeCallBack( ModeChangeCallbackFunc_t func ) override;
	IMaterial * FindProceduralMaterial( const char *pMaterialName, const char *pTextureGroupName, KeyValues *pVMTKeyValues = NULL ) override;
	void AddTextureAlias( const char *pAlias, const char *pRealName ) override;
	void RemoveTextureAlias( const char *pAlias ) override;
	int AllocateDynamicLightmap( int lightmapSize[2], int *pOutOffsetIntoPage, int frameID ) override;
	void SetExcludedTextures( const char *pScriptName, bool bUsingWeaponModelCache ) override;
	void UpdateExcludedTextures( void ) override;
	void ClearForceExcludes( void ) override;
	bool IsInFrame( ) const override;
	void CompactMemory() override;
	void GetGPUMemoryStats( GPUMemoryStats &stats ) override;
	void ReloadFilesInList( IFileList *pFilesToReload ) override;
	bool GetTextureInformation( char const *szTextureName, MaterialTextureInfo_t &info ) const override;
	void FinishRenderTargetAllocation( void ) override;
	void ReEnableRenderTargetAllocation_IRealizeIfICallThisAllTexturesWillBeUnloadedAndLoadTimeWillSufferHorribly( void ) override;
	bool AllowThreading( bool bAllow, int nServiceThread ) override;
	bool GetRecommendedVideoConfig( KeyValues *pKeyValues ) override;
	IClientMaterialSystem* GetClientMaterialSystemInterface() override;
	bool CanDownloadTextures() const override;
	int GetNumLightmapPages() const override;
	void RegisterPaintmapDataManager( IPaintmapDataManager *pDataManager ) override;
	void BeginUpdatePaintmaps( void ) override;
	void EndUpdatePaintmaps( void ) override;
	void UpdatePaintmap( int paintmap, BYTE* pPaintData, int numRects, Rect_t* pRects ) override;
	ITexture * CreateNamedMultiRenderTargetTexture( const char *pRTName, int w, int h, RenderTargetSizeMode_t sizeMode, ImageFormat format, MaterialRenderTargetDepth_t depth = MATERIAL_RT_DEPTH_SHARED, unsigned int textureFlags = TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT, unsigned int renderTargetFlags = 0 ) override;
	void RefreshFrontBufferNonInteractive() override;
	uint32 GetFrameTimestamps( ApplicationPerformanceCountersInfo_t &apci, ApplicationInstantCountersInfo_t & aici ) override;
	void AddEndFramePriorToNextContextFunc( EndFramePriorToNextContextFunc_t func ) override;
	void RemoveEndFramePriorToNextContextFunc( EndFramePriorToNextContextFunc_t func ) override;
	ICustomMaterialManager *GetCustomMaterialManager() override;
	ICompositeTextureGenerator *GetCompositeTextureGenerator() override;
	ITexture * CreatePanoramaAlphaTexture( const char *pTextureName, const char *pTextureGroupName, int w, int h, int nFlags ) override;
	bool UpdatePanoramaAlphaTexture( ITexture *pTexture, int xOffset, int yOffset, int width, int height, void *pImageData ) override;
	void* GetPanormaTexturePtr( ITexture *pTexture ) override;
	void ResetPanoramaRenderState( ) override;
	void *GetOSVertexShader( const char* pszName, int nIndex ) override;
	void *GetOSPixelShader( const char* pszName, int nIndex ) override;
	void GetShaderApiDynamicState( uint32 **ppRenderStates, SamplerStateCopy_t ** ppSamplerStates, bool *srgbWrite ) override;

	// Ours: no 2019 counterpart, used by our own subsystems.
	bool IsInStubMode() const;
	bool InEditorMode() const;
	void AsyncFindTexture( const char *pFilename, const char *pTextureGroupName,
	    IAsyncTextureOperationReceiver *pRecipient, void *pExtraArgs, bool bComplain = true,
	    int nAdditionalCreationFlags = 0 );

private:
	struct State;
	friend struct ContextAccess;
	friend void BeginImmediateFrame( float frameTime );
	friend void ReleaseContextResources();
	friend void RestoreContextResources();
	State *m_State;
};


class CMatRenderContext : public IMatRenderContext, public IMatRenderContextDX12GeometryReplay
{
public:
	explicit CMatRenderContext( MaterialContextType_t type );
	~CMatRenderContext();
	MaterialContextType_t GetContextType() const;

	// DX12 extensions (ours; see imatgpu_dx12.h, imatgeometryreplay_dx12.h).
	const SceneTargets &GetSceneTargets() const override;
	void SetGeometryReplay( const GeometryReplayDX12 &replay ) override;
	void SetGeometryReplayObject( uint32 object ) override;
	void PublishFrameMotion( const FrameMotionDX12 &motion ) override;
	void BeginSceneView() override;
	void EndSceneView() override;
	void Dispatch( IMaterial *material, uint32 x, uint32 y, uint32 z ) override;
	void SetPassState( const RenderPassStateDX12 &state ) override;
	RenderPassStateDX12 GetPassState() const override;
	void OverrideDepthFunc( bool enable, ShaderDepthFunc_t func ) override;
	void SetDepthAttachment( ITexture *page, DepthAccessDX12 access ) override;
	void ClearDepthRect( const Rect_t &rect, float depth ) override;
	void SetSceneTexture( CUtlStringToken name, ITexture *texture ) override;
	void SetSceneBuffer( CUtlStringToken name, const ComputeBufferView &view ) override;
	void ExternalCommand( ExternalCommandFnDX12 callback, const ExternalTextureDX12 *textures,
	    uint32 count, const void *payload, uint32 size ) override;
	void SetSceneTextureView( CUtlStringToken name, ITexture *texture, const TextureViewDX12 &view ) override;
	void SetSceneConstants( CUtlStringToken name, const void *data, uint32 size ) override;
	void OverrideStencil( const StencilStateDX12 *state ) override;
	void DispatchIndirect( IMaterial *material, IComputeBuffer *arguments, uint32 byteOffset ) override;
	void DrawIndexedIndirect( IComputeBuffer *arguments, uint32 byteOffset, const ComputeBufferView &instances ) override;
	void SetTextureStreamingPin( bool pinned ) override;

	int AddRef() override;
	int Release() override;

	// IMatRenderContext, in 2019's order.
	void BeginRender() override;
	void EndRender() override;
	void Flush( bool flushHardware = false ) override;
	void BindLocalCubemap( ITexture *pTexture ) override;
	void SetRenderTarget( ITexture *pTexture ) override;
	ITexture * GetRenderTarget( void ) override;
	void GetRenderTargetDimensions( int &width, int &height) const override;
	void Bind( IMaterial *material, void *proxyData = 0 ) override;
	void BindLightmapPage( int lightmapPageID ) override;
	void DepthRange( float zNear, float zFar ) override;
	void ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil = false ) override;
	void ReadPixels( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture = NULL ) override;
	void ReadPixelsAsync( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, ITexture *pRenderTargetTexture = NULL, CThreadEvent *pPixelsReadEvent = NULL ) override;
	void ReadPixelsAsyncGetResult( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat, CThreadEvent *pGetResultEvent = NULL ) override;
	void SetLightingState( const MaterialLightingState_t& state ) override;
	void SetLights( int nCount, const LightDesc_t *pLights ) override;
	void SetAmbientLightCube( Vector4D cube[6] ) override;
	void CopyRenderTargetToTexture( ITexture *pTexture ) override;
	void SetFrameBufferCopyTexture( ITexture *pTexture, int textureIndex = 0 ) override;
	ITexture *GetFrameBufferCopyTexture( int textureIndex ) override;
	void MatrixMode( MaterialMatrixMode_t matrixMode ) override;
	void PushMatrix( void ) override;
	void PopMatrix( void ) override;
	void LoadMatrix( VMatrix const& matrix ) override;
	void LoadMatrix( matrix3x4_t const& matrix ) override;
	void MultMatrix( VMatrix const& matrix ) override;
	void MultMatrix( matrix3x4_t const& matrix ) override;
	void MultMatrixLocal( VMatrix const& matrix ) override;
	void MultMatrixLocal( matrix3x4_t const& matrix ) override;
	void GetMatrix( MaterialMatrixMode_t matrixMode, VMatrix *matrix ) override;
	void GetMatrix( MaterialMatrixMode_t matrixMode, matrix3x4_t *matrix ) override;
	void LoadIdentity( void ) override;
	void Ortho( double left, double top, double right, double bottom, double zNear, double zFar ) override;
	void PerspectiveX( double fovx, double aspect, double zNear, double zFar ) override;
	void PickMatrix( int x, int y, int width, int height ) override;
	void Rotate( float angle, float x, float y, float z ) override;
	void Translate( float x, float y, float z ) override;
	void Scale( float x, float y, float z ) override;
	void Viewport( int x, int y, int width, int height ) override;
	void GetViewport( int& x, int& y, int& width, int& height ) const override;
	void CullMode( MaterialCullMode_t cullMode ) override;
	void FlipCullMode( void ) override;
	void BeginGeneratingCSMs() override;
	void EndGeneratingCSMs() override;
	void PerpareForCascadeDraw( int cascade, float fShadowSlopeScaleDepthBias, float fShadowDepthBias ) override;
	void SetHeightClipMode( MaterialHeightClipMode_t nHeightClipMode ) override;
	void SetHeightClipZ( float z ) override;
	void FogMode( MaterialFogMode_t fogMode ) override;
	void FogStart( float fStart ) override;
	void FogEnd( float fEnd ) override;
	void SetFogZ( float fogZ ) override;
	MaterialFogMode_t GetFogMode( void ) override;
	void FogColor3f( float r, float g, float b ) override;
	void FogColor3fv( float const* rgb ) override;
	void FogColor3ub( unsigned char r, unsigned char g, unsigned char b ) override;
	void FogColor3ubv( unsigned char const* rgb ) override;
	void GetFogColor( unsigned char *rgb ) override;
	void SetNumBoneWeights( int numBones ) override;
	IMesh* CreateStaticMesh( VertexFormat_t fmt, const char *pTextureBudgetGroup, IMaterial * pMaterial = NULL, VertexStreamSpec_t *pStreamSpec = NULL ) override;
	void DestroyStaticMesh( IMesh* mesh ) override;
	IMesh* GetDynamicMesh( bool buffered = true, IMesh* pVertexOverride = 0, IMesh* pIndexOverride = 0, IMaterial *pAutoBind = 0 ) override;
	IVertexBuffer *CreateStaticVertexBuffer( VertexFormat_t fmt, int nVertexCount, const char *pTextureBudgetGroup ) override;
	IIndexBuffer *CreateStaticIndexBuffer( MaterialIndexFormat_t fmt, int nIndexCount, const char *pTextureBudgetGroup ) override;
	void DestroyVertexBuffer( IVertexBuffer * ) override;
	void DestroyIndexBuffer( IIndexBuffer * ) override;
	IVertexBuffer *GetDynamicVertexBuffer( int streamID, VertexFormat_t vertexFormat, bool bBuffered = true ) override;
	IIndexBuffer *GetDynamicIndexBuffer() override;
	void BindVertexBuffer( int streamID, IVertexBuffer *pVertexBuffer, int nOffsetInBytes, int nFirstVertex, int nVertexCount, VertexFormat_t fmt, int nRepetitions = 1 ) override;
	void BindIndexBuffer( IIndexBuffer *pIndexBuffer, int nOffsetInBytes ) override;
	void Draw( MaterialPrimitiveType_t primitiveType, int firstIndex, int numIndices ) override;
	int SelectionMode( bool selectionMode ) override;
	void SelectionBuffer( unsigned int* pBuffer, int size ) override;
	void ClearSelectionNames( ) override;
	void LoadSelectionName( int name ) override;
	void PushSelectionName( int name ) override;
	void PopSelectionName() override;
	void ClearColor3ub( unsigned char r, unsigned char g, unsigned char b ) override;
	void ClearColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a ) override;
	void OverrideDepthEnable( bool bEnable, bool bDepthWriteEnable, bool bDepthTestEnable = true ) override;
	void DrawScreenSpaceQuad( IMaterial* pMaterial ) override;
	void SyncToken( const char *pToken ) override;
	float ComputePixelWidthOfSphere( const Vector& origin, float flRadius ) override;
	OcclusionQueryObjectHandle_t CreateOcclusionQueryObject( void ) override;
	void DestroyOcclusionQueryObject( OcclusionQueryObjectHandle_t ) override;
	void BeginOcclusionQueryDrawing( OcclusionQueryObjectHandle_t ) override;
	void EndOcclusionQueryDrawing( OcclusionQueryObjectHandle_t ) override;
	int OcclusionQuery_GetNumPixelsRendered( OcclusionQueryObjectHandle_t ) override;
	void SetFlashlightMode( bool bEnable ) override;
	void SetFlashlightState( const FlashlightState_t &state, const VMatrix &worldToTexture ) override;
	bool IsCascadedShadowMapping() const override;
	void SetCascadedShadowMapping( bool bEnable ) override;
	void SetCascadedShadowMappingState( const CascadedShadowMappingState_t &state, ITexture *pDepthTextureAtlas ) override;
	MaterialHeightClipMode_t GetHeightClipMode( ) override;
	float ComputePixelDiameterOfSphere( const Vector& vecAbsOrigin, float flRadius ) override;
	void EnableUserClipTransformOverride( bool bEnable ) override;
	void UserClipTransform( const VMatrix &worldToView ) override;
	bool GetFlashlightMode() const override;
	bool IsCullingEnabledForSinglePassFlashlight() const override;
	void EnableCullingForSinglePassFlashlight( bool bEnable ) override;
	void ResetOcclusionQueryObject( OcclusionQueryObjectHandle_t ) override;
	IMorph *CreateMorph( MorphFormat_t format, const char *pDebugName ) override;
	void DestroyMorph( IMorph *pMorph ) override;
	void BindMorph( IMorph *pMorph ) override;
	void SetFlexWeights( int nFirstWeight, int nCount, const MorphWeight_t* pWeights ) override;
	void * LockRenderData( int nSizeInBytes ) override;
	void UnlockRenderData( void *pData ) override;
	void AddRefRenderData() override;
	void ReleaseRenderData() override;
	bool IsRenderData( const void *pData ) const override;
	void ReadPixelsAndStretch( Rect_t *pSrcRect, Rect_t *pDstRect, unsigned char *pBuffer, ImageFormat dstFormat, int nDstStride ) override;
	void GetWindowSize( int &width, int &height ) const override;
	void DrawScreenSpaceRectangle( IMaterial *pMaterial, int destx, int desty, int width, int height, float src_texture_x0, float src_texture_y0, float src_texture_x1, float src_texture_y1, int src_texture_width, int src_texture_height, void *pClientRenderable = NULL, int nXDice = 1, int nYDice = 1 ) override;
	void LoadBoneMatrix( int boneIndex, const matrix3x4_t& matrix ) override;
	void PushRenderTargetAndViewport( ) override;
	void PushRenderTargetAndViewport( ITexture *pTexture ) override;
	void PushRenderTargetAndViewport( ITexture *pTexture, int nViewX, int nViewY, int nViewW, int nViewH ) override;
	void PushRenderTargetAndViewport( ITexture *pTexture, ITexture *pDepthTexture, int nViewX, int nViewY, int nViewW, int nViewH ) override;
	void PopRenderTargetAndViewport( void ) override;
	void BindLightmapTexture( ITexture *pLightmapTexture ) override;
	void CopyRenderTargetToTextureEx( ITexture *pTexture, int nRenderTargetID, Rect_t *pSrcRect, Rect_t *pDstRect = NULL ) override;
	void CopyTextureToRenderTargetEx( int nRenderTargetID, ITexture *pTexture, Rect_t *pSrcRect, Rect_t *pDstRect = NULL ) override;
	void PerspectiveOffCenterX( double fovx, double aspect, double zNear, double zFar, double bottom, double top, double left, double right ) override;
	void SetFloatRenderingParameter(int parm_number, float value) override;
	void SetIntRenderingParameter(int parm_number, int value) override;
	void SetVectorRenderingParameter(int parm_number, Vector const &value) override;
	void SetStencilState( const ShaderStencilState_t &state ) override;
	void ClearStencilBufferRectangle(int xmin, int ymin, int xmax, int ymax,int value) override;
	void SetRenderTargetEx( int nRenderTargetID, ITexture *pTexture ) override;
	void PushCustomClipPlane( const float *pPlane ) override;
	void PopCustomClipPlane( void ) override;
	void GetMaxToRender( IMesh *pMesh, bool bMaxUntilFlush, int *pMaxVerts, int *pMaxIndices ) override;
	int GetMaxVerticesToRender( IMaterial *pMaterial ) override;
	int GetMaxIndicesToRender( ) override;
	void DisableAllLocalLights() override;
	int CompareMaterialCombos( IMaterial *pMaterial1, IMaterial *pMaterial2, int lightMapID1, int lightMapID2 ) override;
	IMesh *GetFlexMesh() override;
	void SetFlashlightStateEx( const FlashlightState_t &state, const VMatrix &worldToTexture, ITexture *pFlashlightDepthTexture ) override;
	ITexture *GetLocalCubemap( ) override;
	void ClearBuffersObeyStencil( bool bClearColor, bool bClearDepth ) override;
	bool EnableClipping( bool bEnable ) override;
	void GetFogDistances( float *fStart, float *fEnd, float *fFogZ ) override;
	void BeginPIXEvent( unsigned long color, const char *szName ) override;
	void EndPIXEvent() override;
	void SetPIXMarker( unsigned long color, const char *szName ) override;
	void BeginBatch( IMesh* pIndices ) override;
	void BindBatch( IMesh* pVertices, IMaterial *pAutoBind = NULL ) override;
	void DrawBatch( MaterialPrimitiveType_t primType, int firstIndex, int numIndices ) override;
	void EndBatch() override;
	ICallQueue *GetCallQueue() override;
	void GetWorldSpaceCameraPosition( Vector *pCameraPos ) override;
	void GetWorldSpaceCameraVectors( Vector *pVecForward, Vector *pVecRight, Vector *pVecUp ) override;
	void SetToneMappingScaleLinear( const Vector &scale ) override;
	Vector GetToneMappingScaleLinear( void ) override;
	void SetShadowDepthBiasFactors( float fSlopeScaleDepthBias, float fDepthBias ) override;
	void PerformFullScreenStencilOperation( void ) override;
	void SetLightingOrigin( Vector vLightingOrigin ) override;
	void PushScissorRect( const int nLeft, const int nTop, const int nRight, const int nBottom ) override;
	void PopScissorRect() override;
	void ForceCommitScissorRect() override;
	void BeginMorphAccumulation() override;
	void EndMorphAccumulation() override;
	void AccumulateMorph( IMorph* pMorph, int nMorphCount, const MorphWeight_t* pWeights ) override;
	void PushDeformation( DeformationBase_t const *Deformation ) override;
	void PopDeformation( ) override;
	int GetNumActiveDeformations() const override;
	bool GetMorphAccumulatorTexCoord( Vector2D *pTexCoord, IMorph *pMorph, int nVertex ) override;
	IMesh* GetDynamicMeshEx( VertexFormat_t vertexFormat, bool bBuffered = true, IMesh* pVertexOverride = 0, IMesh* pIndexOverride = 0, IMaterial *pAutoBind = 0 ) override;
	void FogMaxDensity( float flMaxDensity ) override;
	void AntiAliasingHint( int nHint ) override;
	IMaterial *GetCurrentMaterial() override;
	int GetCurrentNumBones() const override;
	void *GetCurrentProxy() override;
	void EnableColorCorrection( bool bEnable ) override;
	ColorCorrectionHandle_t AddLookup( const char *pName ) override;
	bool RemoveLookup( ColorCorrectionHandle_t handle ) override;
	void LockLookup( ColorCorrectionHandle_t handle ) override;
	void LoadLookup( ColorCorrectionHandle_t handle, const char *pLookupName ) override;
	void UnlockLookup( ColorCorrectionHandle_t handle ) override;
	void SetLookupWeight( ColorCorrectionHandle_t handle, float flWeight ) override;
	void ResetLookupWeights( ) override;
	void SetResetable( ColorCorrectionHandle_t handle, bool bResetable ) override;
	void SetFullScreenDepthTextureValidityFlag( bool bIsValid ) override;
	void SetNonInteractiveLogoTexture( ITexture *pTexture, float flNormalizedX, float flNormalizedY, float flNormalizedW, float flNormalizedH ) override;
	void SetNonInteractivePacifierTexture( ITexture *pTexture, float flNormalizedX, float flNormalizedY, float flNormalizedSize ) override;
	void SetNonInteractiveTempFullscreenBuffer( ITexture *pTexture, MaterialNonInteractiveMode_t mode ) override;
	void EnableNonInteractiveMode( MaterialNonInteractiveMode_t mode ) override;
	void RefreshFrontBufferNonInteractive() override;
	void FlipCulling( bool bFlipCulling ) override;
	void SetTextureRenderingParameter(int parm_number, ITexture *pTexture) override;
	void EnableSinglePassFlashlightMode( bool bEnable ) override;
	bool SinglePassFlashlightModeEnabled() const override;
	void DrawInstances( int nInstanceCount, const MeshInstanceData_t *pInstance ) override;
	void OverrideAlphaWriteEnable( bool bOverrideEnable, bool bAlphaWriteEnable ) override;
	void OverrideColorWriteEnable( bool bOverrideEnable, bool bColorWriteEnable ) override;
	void ClearBuffersObeyStencilEx( bool bClearColor, bool bClearAlpha, bool bClearDepth ) override;
	int GetSubDBufferWidth() override;
	float* LockSubDBuffer( int nNumRows ) override;
	void UnlockSubDBuffer() override;
	void UpdateGameTime( float flTime ) override;
	void PrintfVA( char *fmt, va_list vargs ) override;
	void Printf( char *fmt, ... ) override;
	float Knob( char *knobname, float *setvalue = NULL ) override;
	void SetScaleformSlotViewport( int slot, int x, int y, int w, int h ) override;
	void RenderScaleformSlot( int slot ) override;
	void ForkRenderScaleformSlot( int slot ) override;
	void JoinRenderScaleformSlot( int slot ) override;
	void SetScaleformCursorViewport( int x, int y, int w, int h ) override;
	void RenderScaleformCursor() override;
	void AdvanceAndRenderScaleformSlot( int slot ) override;
	void AdvanceAndRenderScaleformCursor() override;
	void PanoramaRunFrame(int nSlot) override;
	void PanoramaRenderFrame(int nSlot) override;
	void SetRenderingPaint( bool bEnable ) override;
	ColorCorrectionHandle_t FindLookup( const char *pName ) override;
	void SetClientRenderStateBufferState( ClientRenderStateBuffer_t eBuffer, void const *pvBufferBase, int numBufferBytes ) override;
	void DrawScreenSpaceRectangle( IMaterial *pMaterial, float flDestX, float flDestY, float flW, float flH, float flU0, float flV0, float flU1, float flV1, void *pClientRenderable = NULL ) override;

	// Ours: 2019 replaced these with SetLightingState/SetLights, SetStencilState and PushScissorRect; the
	// queued mirror records them at their ordered position. The shader API keeps calling them.
	void SetAmbientLight( float r, float g, float b );
	void SetLight( int nLightNum, const LightDesc_t &desc );
	void SetStencilEnable( bool onoff );
	void SetStencilFailOperation( StencilOperation_t op );
	void SetStencilZFailOperation( StencilOperation_t op );
	void SetStencilPassOperation( StencilOperation_t op );
	void SetStencilCompareFunction( StencilComparisonFunction_t cmpfn );
	void SetStencilReferenceValue( int nRef );
	void SetStencilTestMask( uint32 nMask );
	void SetStencilWriteMask( uint32 nMask );
	void SetScissorRect( const int nLeft, const int nTop, const int nRight, const int nBottom,
	    const bool bEnableScissor );
	void ResetToneMappingScale( float flScale );
	void SetGoalToneMappingScale( float flGoal );
	void TurnOnToneMapping();
	void FogRadial( bool bRadial );
	void AsyncCreateTextureFromRenderTarget( ITexture *pSrcRt, const char *pDstName, ImageFormat dstFmt,
	    bool bGenMips, int nAdditionalCreationFlags, IAsyncTextureOperationReceiver *pRecipient,
	    void *pExtraArgs );

private:
	struct State;
	friend struct ContextAccess;
	friend void BeginImmediateFrame( float frameTime );
	friend void ReleaseContextResources();
	friend void RestoreContextResources();
	State *m_State;
};

class CMaterial final : public IMaterial
{
public:
	CMaterial();
	~CMaterial();

	const char *GetName() const override;
	const char *GetTextureGroupName() const override;
	PreviewImageRetVal_t GetPreviewImageProperties( int *width, int *height, ImageFormat *imageFormat,
	    bool *isTranslucent ) const override;
	PreviewImageRetVal_t GetPreviewImage( unsigned char *data, int width, int height,
	    ImageFormat imageFormat ) const override;
	int GetMappingWidth() override;
	int GetMappingHeight() override;
	int GetNumAnimationFrames() override;
	bool InMaterialPage() override;
	void GetMaterialOffset( float *pOffset ) override;
	void GetMaterialScale( float *pScale ) override;
	IMaterial *GetMaterialPage() override;
	IMaterialVar *FindVar( const char *varName, bool *found, bool complain = true ) override;
	void IncrementReferenceCount() override;
	void DecrementReferenceCount() override;
	int GetEnumerationID() const override;
	void GetLowResColorSample( float s, float t, float *color ) const override;
	void RecomputeStateSnapshots() override;
	bool IsTranslucent() override;
	bool IsAlphaTested() override;
	bool IsVertexLit() override;
	VertexFormat_t GetVertexFormat() const override;
	bool HasProxy() const override;
	bool UsesEnvCubemap() override;
	bool NeedsTangentSpace() override;
	bool NeedsPowerOfTwoFrameBufferTexture( bool bCheckSpecificToThisFrame = true ) override;
	bool NeedsFullFrameBufferTexture( bool bCheckSpecificToThisFrame = true ) override;
	bool NeedsSoftwareSkinning() override;
	void AlphaModulate( float alpha ) override;
	void ColorModulate( float r, float g, float b ) override;
	void SetMaterialVarFlag( MaterialVarFlags_t flag, bool on ) override;
	bool GetMaterialVarFlag( MaterialVarFlags_t flag ) const override;
	void GetReflectivity( Vector &reflect ) override;
	bool GetPropertyFlag( MaterialPropertyTypes_t type ) override;
	bool IsTwoSided() override;
	void SetShader( const char *pShaderName ) override;
	int GetNumPasses() override;
	int GetTextureMemoryBytes() override;
	void Refresh() override;
	bool NeedsLightmapBlendAlpha() override;
	bool NeedsSoftwareLighting() override;
	int ShaderParamCount() const override;
	IMaterialVar **GetShaderParams() override;
	bool IsErrorMaterial() const override;
	float GetAlphaModulation() override;
	void GetColorModulation( float *r, float *g, float *b ) override;
	bool IsTranslucentUnderModulation( float fAlphaModulation = 1.0f ) const override;
	IMaterialVar *FindVarFast( char const *pVarName, unsigned int *pToken ) override;
	void SetShaderAndParams( KeyValues *pKeyValues ) override;
	const char *GetShaderName() const override;
	void DeleteIfUnreferenced() override;
	bool IsSpriteCard() override;
	void CallBindProxy( void *proxyData, ICallQueue *pCallQueue ) override;
	void RefreshPreservingMaterialVars() override;
	bool WasReloadedFromWhitelist() override;
	bool SetTempExcluded( bool bSet, int nExcludedDimensionLimit = 0 ) override;
	int GetReferenceCount() const override;

private:
	friend class CMaterialRegistry;
	struct State;
	State *m_State;
};

// Setters maintain IMaterialVar's base caches for FAST_MATERIALVAR_ACCESS consumers.
class CMaterialVar final : public IMaterialVar
{
public:
	CMaterialVar( IMaterial *material, const char *name );
	~CMaterialVar();

	ITexture *GetTextureValue() override;
	bool IsTextureValueInternalEnvCubemap() const override;
	char const *GetName() const override;
	MaterialVarSym_t GetNameAsSymbol() const override;
	void SetFloatValue( float val ) override;
	void SetIntValue( int val ) override;
	void SetStringValue( char const *val ) override;
	char const *GetStringValue() const override;
	void SetFourCCValue( FourCC type, void *pData ) override;
	void GetFourCCValue( FourCC *type, void **ppData ) override;
	void SetVecValue( float const *val, int numcomps ) override;
	void SetVecValue( float x, float y ) override;
	void SetVecValue( float x, float y, float z ) override;
	void SetVecValue( float x, float y, float z, float w ) override;
	void GetLinearVecValue( float *val, int numcomps ) const override;
	void SetTextureValue( ITexture * ) override;
	IMaterial *GetMaterialValue() override;
	void SetMaterialValue( IMaterial * ) override;
	bool IsDefined() const override;
	void SetUndefined() override;
	void SetMatrixValue( VMatrix const &matrix ) override;
	const VMatrix &GetMatrixValue() override;
	bool MatrixIsIdentity() const override;
	void CopyFrom( IMaterialVar *pMaterialVar ) override;
	void SetValueAutodetectType( char const *val ) override;
	IMaterial *GetOwningMaterial() override;
	void SetVecComponentValue( float fVal, int nComponent ) override;
	int GetIntValueInternal() const override;
	float GetFloatValueInternal() const override;
	float const *GetVecValueInternal() const override;
	void GetVecValueInternal( float *val, int numcomps ) const override;
	int VectorSizeInternal() const override;

private:
	friend class CMaterialVarBank;
	struct State;
	State *m_State;
};

class CTexture final : public ITexture
{
public:
	CTexture();
	~CTexture();

	const char *GetName() const override;
	int GetMappingWidth() const override;
	int GetMappingHeight() const override;
	int GetActualWidth() const override;
	int GetActualHeight() const override;
	int GetNumAnimationFrames() const override;
	bool IsTranslucent() const override;
	bool IsMipmapped() const override;
	void GetLowResColorSample( float s, float t, float *color ) const override;
	void *GetResourceData( uint32 eDataType, size_t *pNumBytes ) const override;
	void IncrementReferenceCount() override;
	void DecrementReferenceCount() override;
	void SetTextureRegenerator( ITextureRegenerator *pTextureRegen, bool releaseExisting = true ) override;
	void Download( Rect_t *pRect = 0, int nAdditionalCreationFlags = 0 ) override;
	int GetApproximateVidMemBytes() const override;
	bool IsError() const override;
	bool IsVolumeTexture() const override;
	int GetMappingDepth() const override;
	int GetActualDepth() const override;
	ImageFormat GetImageFormat() const override;
	bool IsRenderTarget() const override;
	bool IsCubeMap() const override;
	bool IsNormalMap() const override;
	bool IsProcedural() const override;
	bool IsDefaultPool() const override;
	void DeleteIfUnreferenced() override;
	void SwapContents( ITexture *pOther ) override;
	unsigned int GetFlags() const override;
	void ForceLODOverride( int iNumLodsOverrideUpOrDown ) override;
	void ForceExcludeOverride( int iExcludeOverride ) override;
	void AddDownsizedSubTarget( const char *szName, int iDownsizePow2, MaterialRenderTargetDepth_t depth ) override;
	void SetActiveSubTarget( const char *szName ) override;
	int GetReferenceCount() const override;
	bool IsTempExcluded() const override;
	bool CanBeTempExcluded() const override;
	bool FinishAsyncDownload( AsyncTextureContext_t *pContext, void *pData, int nNumReadBytes, bool bAbort,
	    float flMaxTimeMs ) override;
	bool IsForceExcluded() const override;
	bool ClearForceExclusion() override;
	void ExcludeTextureFromForceIntoHardware( bool bExclude ) override;
	bool IsExcludedFromForceIntoHardware() const override;

	// Internal writers, not part of the external texture interface.
	bool BDownload( Rect_t *pRect = 0, int nAdditionalCreationFlags = 0 );
	void SetErrorTexture( bool bIsErrorTexture );
	// 2019's ITextureInternal temp-exclude pair: MarkAsTempExcluded only flags, UpdateExcludedState re-downloads.
	bool MarkAsTempExcluded( bool bSet, int nExcludedDimensionLimit );
	bool UpdateExcludedState();

private:
	friend struct TextureAccess;
	struct State;
	State *m_State;
};

class CShaderUtil final : public IShaderUtil
{
public:
	bool Connect( CreateInterfaceFn factory ) override;
	void Disconnect() override;
	void *QueryInterface( const char *pInterfaceName ) override;
	InitReturnVal_t Init() override;
	void Shutdown() override;
	MaterialSystem_Config_t &GetConfig() override;
	bool ConvertImageFormat( unsigned char *src, enum ImageFormat srcImageFormat, unsigned char *dst,
	    enum ImageFormat dstImageFormat, int width, int height, int srcStride = 0, int dstStride = 0 ) override;
	int GetMemRequired( int width, int height, int depth, ImageFormat format, bool mipmap ) override;
	const ImageFormatInfo_t &ImageFormatInfo( ImageFormat fmt ) const override;
	void BindStandardTexture( Sampler_t sampler, StandardTextureId_t id ) override;
	void GetLightmapDimensions( int *w, int *h ) override;
	void ReleaseShaderObjects() override;
	void RestoreShaderObjects( CreateInterfaceFn shaderFactory, int nChangeFlags = 0 ) override;
	bool IsInStubMode() override;
	bool InFlashlightMode() const override;
	void NoteAnisotropicLevel( int currentLevel ) override;
	bool InEditorMode() const override;
	MorphFormat_t GetBoundMorphFormat() override;
	ITexture *GetRenderTargetEx( int nRenderTargetID ) override;
	void DrawClearBufferQuad( unsigned char r, unsigned char g, unsigned char b, unsigned char a, bool bClearColor,
	    bool bClearAlpha, bool bClearDepth ) override;
	bool OnDrawMesh( IMesh *pMesh, int firstIndex, int numIndices ) override;
	bool OnDrawMesh( IMesh *pMesh, CPrimList *pLists, int nLists ) override;
	bool OnDrawMeshModulated( IMesh *pMesh, const Vector4D &diffuseModulation, int firstIndex, int numIndices ) override;
	bool OnSetFlexMesh( IMesh *pStaticMesh, IMesh *pMesh, int nVertexOffsetInBytes ) override;
	bool OnSetColorMesh( IMesh *pStaticMesh, IMesh *pMesh, int nVertexOffsetInBytes ) override;
	bool OnSetPrimitiveType( IMesh *pMesh, MaterialPrimitiveType_t type ) override;
	bool OnFlushBufferedPrimitives() override;
	void SyncMatrices() override;
	void SyncMatrix( MaterialMatrixMode_t ) override;
	void BindStandardVertexTexture( VertexTextureSampler_t sampler, StandardTextureId_t id ) override;
	void GetStandardTextureDimensions( int *pWidth, int *pHeight, StandardTextureId_t id ) override;
	int MaxHWMorphBatchCount() const override;
	void GetCurrentColorCorrection( ShaderColorCorrectionInfo_t *pInfo ) override;
	void OnThreadEvent( uint32 threadEvent ) override;
	MaterialThreadMode_t GetThreadMode() override;
	bool IsRenderThreadSafe() override;
	void UncacheUnusedMaterials( bool bRecomputeStateSnapshots = false ) override;
};

class CColorCorrectionSystem final : public IColorCorrectionSystem
{
public:
	CColorCorrectionSystem();
	~CColorCorrectionSystem();

	void Init() override;
	void Shutdown() override;
	ColorCorrectionHandle_t AddLookup( const char *pName ) override;
	bool RemoveLookup( ColorCorrectionHandle_t handle ) override;
	void SetLookupWeight( ColorCorrectionHandle_t handle, float flWeight ) override;
	float GetLookupWeight( ColorCorrectionHandle_t handle ) override;
	float GetLookupWeight( int i ) override;
	void LockLookup() override;
	void LockLookup( ColorCorrectionHandle_t handle ) override;
	void UnlockLookup() override;
	void UnlockLookup( ColorCorrectionHandle_t handle, bool bDownload = true ) override;
	void SetLookup( RGBX5551_t inColor, color24 outColor ) override;
	void SetLookup( ColorCorrectionHandle_t handle, RGBX5551_t inColor, color24 outColor ) override;
	color24 GetLookup( RGBX5551_t inColor ) override;
	color24 GetLookup( ColorCorrectionHandle_t handle, RGBX5551_t inColor ) override;
	void LoadLookup( const char *pLookupName ) override;
	void LoadLookup( ColorCorrectionHandle_t handle, const char *pLookupName ) override;
	void CopyLookup( const color24 *pSrcColorCorrection ) override;
	void CopyLookup( ColorCorrectionHandle_t handle, const color24 *pSrcColorCorrection ) override;
	void ResetLookup( ColorCorrectionHandle_t handle ) override;
	void ResetLookup() override;
	void ReleaseTextures() override;
	void RestoreTextures() override;
	void ResetLookupWeights() override;
	int GetNumLookups() override;
	color24 ConvertToColor24( RGBX5551_t inColor ) override;
	void SetResetable( ColorCorrectionHandle_t handle, bool bResetable ) override;
	void EnableColorCorrection( bool bEnable ) override;
	void GetCurrentColorCorrection( ShaderColorCorrectionInfo_t *pInfo ) override;
	void OnProceduralRegenComplete( ColorCorrectionHandle_t handle ) override;
	ColorCorrectionHandle_t FindLookup( const char *pName ) override;

private:
	struct State;
	State *m_State;
};

class CShaderInit final : public IShaderInit
{
public:
	void LoadTexture( IMaterialVar *pTextureVar, const char *pTextureGroupName,
	    int nAdditionalCreationFlags = 0 ) override;
	void LoadBumpMap( IMaterialVar *pTextureVar, const char *pTextureGroupName ) override;
	void LoadCubeMap( IMaterialVar **ppParams, IMaterialVar *pTextureVar, int nAdditionalCreationFlags = 0 ) override;
};

// Shaderlib's private consumption ABI. Neither interface has a virtual destructor.
inline constexpr char kShaderSystemVersion[] = "ShaderSystem002";
inline constexpr char kShaderDLLVersion[] = "ShaderDLL004";

class IShaderSystem
{
public:
	virtual ShaderAPITextureHandle_t GetShaderAPITextureBindHandle( ITexture *texture, int frame,
	    int channel = 0 ) = 0;
	virtual void BindTexture( Sampler_t sampler, ITexture *texture, int frame = 0 ) = 0;
	virtual void BindTexture( Sampler_t first, Sampler_t second, ITexture *texture, int frame = 0 ) = 0;
	virtual void TakeSnapshot() = 0;
	virtual void DrawSnapshot( bool draw = true ) = 0;
	virtual bool IsUsingGraphics() const = 0;
	virtual bool CanUseEditorMaterials() const = 0;
};

class CShaderSystem final : public IShaderSystem
{
public:
	ShaderAPITextureHandle_t GetShaderAPITextureBindHandle( ITexture *texture, int frame, int channel ) override;
	void BindTexture( Sampler_t sampler, ITexture *texture, int frame ) override;
	void BindTexture( Sampler_t first, Sampler_t second, ITexture *texture, int frame ) override;
	void TakeSnapshot() override;
	void DrawSnapshot( bool draw ) override;
	bool IsUsingGraphics() const override;
	bool CanUseEditorMaterials() const override;
};

// Consume the first four slots from built-in and GAMEBIN shader DLLs. The SDK factory's
// additional compatibility entry points are not part of the contract used to load shader DLLs.
class IShaderDLLInternal
{
public:
	virtual bool Connect( CreateInterfaceFn factory, bool materialSystem ) = 0;
	virtual void Disconnect( bool materialSystem ) = 0;
	virtual int ShaderCount() const = 0;
	virtual IShader *GetShader( int index ) = 0;
};
} // namespace materialsystem_mod
