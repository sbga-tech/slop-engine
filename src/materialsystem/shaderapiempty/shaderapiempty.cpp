// Null shader backend: the material system and dedicated server run with no device, no rendering and no
// texture allocation. Every method answers with the value the device would report with the feature off.
//
// Implements the private shader-facing interfaces the material system asks a backend factory for, plus the
// 2019-shaped IMaterialSystemHardwareConfig and IDebugTextureInfo it re-exports.

#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterialsystemhardwareconfig.h"
#include "materialsystem/imesh.h"
#include "materialsystem/idebugtextureinfo.h"
#include "materialsystem/deformations.h"
#include "shaderapi/ishaderapi.h"
#include "shaderapi/ishadershadow.h"
#include "shaderapi/ishaderutil.h"
#include "appframework/IAppSystem.h"
#include "tier0/dbg.h"
#include "tier0/platform.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

class CEmptyMesh : public IMesh
{
public:
	explicit CEmptyMesh( bool bIsDynamic );
	virtual ~CEmptyMesh();

	virtual bool Lock( int nMaxIndexCount, bool bAppend, IndexDesc_t &desc ) override;
	virtual void Unlock( int nWrittenIndexCount, IndexDesc_t &desc ) override;
	virtual void ModifyBegin( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t &desc ) override;
	virtual void ModifyEnd( IndexDesc_t &desc ) override;
	virtual void Spew( int nIndexCount, const IndexDesc_t &desc ) override;
	virtual void ValidateData( int nIndexCount, const IndexDesc_t &desc ) override;
	virtual bool Lock( int nVertexCount, bool bAppend, VertexDesc_t &desc ) override;
	virtual void Unlock( int nVertexCount, VertexDesc_t &desc ) override;
	virtual void Spew( int nVertexCount, const VertexDesc_t &desc ) override;
	virtual void ValidateData( int nVertexCount, const VertexDesc_t &desc ) override;

	virtual bool IsDynamic() const override { return m_bIsDynamic; }

	virtual void BeginCastBuffer( VertexFormat_t format ) override { (void)format; }

	virtual void BeginCastBuffer( MaterialIndexFormat_t format ) override { (void)format; }

	virtual void EndCastBuffer() override {}

	virtual int GetRoomRemaining() const override { return 0; }

	virtual MaterialIndexFormat_t IndexFormat() const override { return MATERIAL_INDEX_FORMAT_UNKNOWN; }

	void LockMesh( int numVerts, int numIndices, MeshDesc_t &desc, MeshBuffersAllocationSettings_t *pSettings = nullptr );
	void UnlockMesh( int numVerts, int numIndices, MeshDesc_t &desc );

	void ModifyBeginEx( bool bReadOnly, int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t &desc );
	void ModifyBegin( int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t &desc );
	void ModifyEnd( MeshDesc_t &desc );

	int VertexCount() const override;
	void SetPrimitiveType( MaterialPrimitiveType_t type ) override;
	void Draw( int firstIndex, int numIndices ) override;
	void DrawModulated( const Vector4D &vecDiffuseModulation, int firstIndex, int numIndices ) override;
	void Draw( CPrimList *pPrims, int nPrims ) override;
	virtual void CopyToMeshBuilder( int iStartVert, int nVerts, int iStartIndex, int nIndices, int indexOffset,
	    CMeshBuilder &builder ) override;
	void Spew( int numVerts, int numIndices, const MeshDesc_t &desc ) override;
	void ValidateData( int numVerts, int numIndices, const MeshDesc_t &desc ) override;

	void SetColorMesh( IMesh *pColorMesh, int nVertexOffset ) override
	{
		(void)pColorMesh;
		(void)nVertexOffset;
	}

	int IndexCount() const override { return 0; }

	void SetFlexMesh( IMesh *pMesh, int nVertexOffset ) override
	{
		(void)pMesh;
		(void)nVertexOffset;
	}

	void DisableFlexMesh() override {}

	void MarkAsDrawn() override {}

	VertexFormat_t GetVertexFormat() const override { return VERTEX_POSITION; }

	IMesh *GetMesh() override { return this; }

	unsigned int ComputeMemoryUsed() override { return 0; }

	void *AccessRawHardwareDataStream( uint8 nRawStreamIndex, uint32 numBytes, uint32 uiFlags, void *pvContext ) override
	{
		(void)nRawStreamIndex;
		(void)numBytes;
		(void)uiFlags;
		(void)pvContext;
		return nullptr;
	}

	ICachedPerFrameMeshData *GetCachedPerFrameMeshData() override { return nullptr; }

	void ReconstructFromCachedPerFrameMeshData( ICachedPerFrameMeshData *pData ) override { (void)pData; }

private:
	enum
	{
		VERTEX_BUFFER_SIZE = 1024
	};

	unsigned char *m_pVertexMemory;
	bool m_bIsDynamic;
};

class CShaderShadowEmpty : public IShaderShadow
{
public:
	CShaderShadowEmpty();
	virtual ~CShaderShadowEmpty();

	void SetDefaultState() override;
	void DepthFunc( ShaderDepthFunc_t depthFunc ) override;
	void EnableDepthWrites( bool bEnable ) override;
	void EnableDepthTest( bool bEnable ) override;
	void EnablePolyOffset( PolygonOffsetMode_t nOffsetMode ) override;
	void EnableStencil( bool bEnable ) override;
	void StencilFunc( ShaderStencilFunc_t stencilFunc ) override;
	void StencilPassOp( ShaderStencilOp_t stencilOp ) override;
	void StencilFailOp( ShaderStencilOp_t stencilOp ) override;
	void StencilDepthFailOp( ShaderStencilOp_t stencilOp ) override;
	void StencilReference( int nReference ) override;
	void StencilMask( int nMask ) override;
	void StencilWriteMask( int nMask ) override;
	void EnableColorWrites( bool bEnable ) override;
	void EnableAlphaWrites( bool bEnable ) override;
	void EnableBlending( bool bEnable ) override;
	void BlendFunc( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor ) override;
	void EnableAlphaTest( bool bEnable ) override;
	void AlphaFunc( ShaderAlphaFunc_t alphaFunc, float alphaRef ) override;
	void PolyMode( ShaderPolyModeFace_t face, ShaderPolyMode_t polyMode ) override;
	void EnableCulling( bool bEnable ) override;
	void EnableConstantColor( bool bEnable ) override;
	void VertexShaderVertexFormat( unsigned int nFlags, int nTexCoordCount, int *pTexCoordDimensions,
	    int nUserDataSize ) override;
	void SetVertexShader( const char *pFileName, int nStaticVshIndex ) override;
	void SetPixelShader( const char *pFileName, int nStaticPshIndex = 0 ) override;
	void EnableLighting( bool bEnable ) override;
	void EnableSpecular( bool bEnable ) override;
	void EnableSRGBWrite( bool bEnable ) override;
	void EnableSRGBRead( Sampler_t sampler, bool bEnable ) override;
	void EnableVertexBlend( bool bEnable ) override;
	void OverbrightValue( TextureStage_t stage, float value ) override;
	void EnableTexture( Sampler_t sampler, bool bEnable ) override;
	void EnableTexGen( TextureStage_t stage, bool bEnable ) override;
	void TexGen( TextureStage_t stage, ShaderTexGenParam_t param ) override;
	void EnableCustomPixelPipe( bool bEnable ) override;
	void CustomTextureStages( int stageCount ) override;
	void CustomTextureOperation( TextureStage_t stage, ShaderTexChannel_t channel, ShaderTexOp_t op,
	    ShaderTexArg_t arg1, ShaderTexArg_t arg2 ) override;
	void DrawFlags( unsigned int drawFlags ) override;
	void EnableAlphaPipe( bool bEnable ) override;
	void EnableConstantAlpha( bool bEnable ) override;
	void EnableVertexAlpha( bool bEnable ) override;
	void EnableTextureAlpha( TextureStage_t stage, bool bEnable ) override;
	void EnableBlendingSeparateAlpha( bool bEnable ) override;
	void BlendFuncSeparateAlpha( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor ) override;
	void FogMode( ShaderFogMode_t fogMode ) override;
	void SetDiffuseMaterialSource( ShaderMaterialSource_t materialSource ) override;
	void SetMorphFormat( MorphFormat_t flags ) override;
	void DisableFogGammaCorrection( bool bDisable ) override;
	void EnableAlphaToCoverage( bool bEnable ) override;
	void SetShadowDepthFiltering( Sampler_t stage ) override;
	void BlendOp( ShaderBlendOp_t blendOp ) override;
	void BlendOpSeparateAlpha( ShaderBlendOp_t blendOp ) override;

	// Read by the snapshot encoding in CShaderAPIEmpty.
	bool m_IsTranslucent;
	bool m_IsAlphaTested;
	bool m_bIsDepthWriteEnabled;
	bool m_bUsesVertexAndPixelShaders;
};

class CShaderDeviceEmpty : public IShaderDevice
{
public:
	CShaderDeviceEmpty() : m_Mesh( false ), m_DynamicMesh( true ) {}

	int GetCurrentAdapter() const override { return 0; }

	bool IsUsingGraphics() const override { return false; }

	void SpewDriverInfo() const override;

	ImageFormat GetBackBufferFormat() const override { return IMAGE_FORMAT_RGB888; }

	void GetBackBufferDimensions( int &width, int &height ) const override;

	int StencilBufferBits() const override { return 0; }

	bool IsAAEnabled() const override { return false; }

	void Present() override {}

	void GetWindowSize( int &width, int &height ) const override;

	void SetHardwareGammaRamp( float fGamma, float fGammaTVRangeMin, float fGammaTVRangeMax, float fGammaTVExponent,
	    bool bTVEnabled ) override
	{
	}

	bool AddView( void *hwnd ) override;
	void RemoveView( void *hwnd ) override;
	void SetView( void *hwnd ) override;

	IShaderBuffer *CompileShader( const char *pProgram, size_t nBufLen, const char *pShaderVersion ) override
	{
		return nullptr;
	}

	VertexShaderHandle_t CreateVertexShader( IShaderBuffer *pShaderBuffer ) override
	{
		return VERTEX_SHADER_HANDLE_INVALID;
	}

	void DestroyVertexShader( VertexShaderHandle_t hShader ) override {}

	GeometryShaderHandle_t CreateGeometryShader( IShaderBuffer *pShaderBuffer ) override
	{
		return GEOMETRY_SHADER_HANDLE_INVALID;
	}

	void DestroyGeometryShader( GeometryShaderHandle_t hShader ) override {}

	PixelShaderHandle_t CreatePixelShader( IShaderBuffer *pShaderBuffer ) override
	{
		return PIXEL_SHADER_HANDLE_INVALID;
	}

	void DestroyPixelShader( PixelShaderHandle_t hShader ) override {}

	void ReleaseResources() override;
	void ReacquireResources() override;
	IMesh *CreateStaticMesh( VertexFormat_t fmt, const char *pTextureBudgetGroup, IMaterial *pMaterial ) override;
	void DestroyStaticMesh( IMesh *mesh ) override;
	IVertexBuffer *CreateVertexBuffer( ShaderBufferType_t type, VertexFormat_t fmt, int nVertexCount,
	    const char *pBudgetGroup ) override;
	void DestroyVertexBuffer( IVertexBuffer *pVertexBuffer ) override;
	IIndexBuffer *CreateIndexBuffer( ShaderBufferType_t bufferType, MaterialIndexFormat_t fmt, int nIndexCount,
	    const char *pBudgetGroup ) override;
	void DestroyIndexBuffer( IIndexBuffer *pIndexBuffer ) override;
	IVertexBuffer *GetDynamicVertexBuffer( int streamID, VertexFormat_t vertexFormat, bool bBuffered ) override;
	IIndexBuffer *GetDynamicIndexBuffer( MaterialIndexFormat_t fmt, bool bBuffered ) override;

	void EnableNonInteractiveMode( MaterialNonInteractiveMode_t mode, ShaderNonInteractiveInfo_t *pInfo ) override {}

	void RefreshFrontBufferNonInteractive() override {}

	void HandleThreadEvent( uint32 threadEvent ) override {}

	char *GetDisplayDeviceName() override;

private:
	CEmptyMesh m_Mesh;
	CEmptyMesh m_DynamicMesh;
};

class CShaderDeviceMgrEmpty : public CBaseAppSystem<IShaderDeviceMgr>
{
public:
	bool Connect( CreateInterfaceFn factory ) override;
	void Disconnect() override;
	void *QueryInterface( const char *pInterfaceName ) override;
	InitReturnVal_t Init() override;
	void Shutdown() override;

	int GetAdapterCount() const override;
	void GetAdapterInfo( int nAdapter, MaterialAdapterInfo_t &info ) const override;
	bool GetRecommendedConfigurationInfo( int nAdapter, int nDXLevel, KeyValues *pConfiguration ) override;
	int GetModeCount( int nAdapter ) const override;
	void GetModeInfo( ShaderDisplayMode_t *pInfo, int nAdapter, int nMode ) const override;
	void GetCurrentModeInfo( ShaderDisplayMode_t *pInfo, int nAdapter ) const override;
	bool SetAdapter( int nAdapter, int nFlags ) override;
	CreateInterfaceFn SetMode( void *hWnd, int nAdapter, const ShaderDeviceInfo_t &mode ) override;

	void AddModeChangeCallback( ShaderModeChangeCallbackFunc_t func ) override {}

	void RemoveModeChangeCallback( ShaderModeChangeCallbackFunc_t func ) override {}
};

class CShaderAPIEmpty : public IShaderAPI, public IMaterialSystemHardwareConfig, public IDebugTextureInfo
{
public:
	CShaderAPIEmpty();
	virtual ~CShaderAPIEmpty();

	// IDebugTextureInfo
	bool IsDebugTextureListFresh( int numFramesAllowed = 1 ) override { return false; }

	bool SetDebugTextureRendering( bool bEnable ) override { return false; }

	void EnableDebugTextureList( bool bEnable ) override {}

	void EnableGetAllTextures( bool bEnable ) override {}

	KeyValues *LockDebugTextureList() override { return nullptr; }

	void UnlockDebugTextureList() override {}

	int GetTextureMemoryUsed( TextureMemoryType eTextureMemory ) override { return 0; }

	// IShaderDynamicAPI
	void SetViewports( int nCount, const ShaderViewport_t *pViewports ) override;
	int GetViewports( ShaderViewport_t *pViewports, int nMax ) const override;
	double CurrentTime() const override;
	void GetLightmapDimensions( int *w, int *h ) override;
	MaterialFogMode_t GetSceneFogMode() override;
	void GetSceneFogColor( unsigned char *rgb ) override;
	void MatrixMode( MaterialMatrixMode_t matrixMode ) override;
	void PushMatrix() override;
	void PopMatrix() override;
	void LoadMatrix( float *m ) override;
	void MultMatrix( float *m ) override;
	void MultMatrixLocal( float *m ) override;
	void GetMatrix( MaterialMatrixMode_t matrixMode, float *dst ) override;
	void LoadIdentity() override;
	void LoadCameraToWorld() override;
	void Ortho( double left, double right, double bottom, double top, double zNear, double zFar ) override;
	void PerspectiveX( double fovx, double aspect, double zNear, double zFar ) override;
	void PickMatrix( int x, int y, int width, int height ) override;
	void Rotate( float angle, float x, float y, float z ) override;
	void Translate( float x, float y, float z ) override;
	void Scale( float x, float y, float z ) override;
	void ScaleXY( float x, float y ) override;
	void Color3f( float r, float g, float b ) override;
	void Color3fv( float const *pColor ) override;
	void Color4f( float r, float g, float b, float a ) override;
	void Color4fv( float const *pColor ) override;
	void Color3ub( unsigned char r, unsigned char g, unsigned char b ) override;
	void Color3ubv( unsigned char const *pColor ) override;
	void Color4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a ) override;
	void Color4ubv( unsigned char const *pColor ) override;
	void SetVertexShaderConstant( int var, float const *pVec, int numConst = 1, bool bForce = false ) override;
	void SetPixelShaderConstant( int var, float const *pVec, int numConst = 1, bool bForce = false ) override;
	void SetDefaultState() override;
	void GetWorldSpaceCameraPosition( float *pPos ) const override;
	int GetCurrentNumBones() const override;
	int GetCurrentLightCombo() const override;
	MaterialFogMode_t GetCurrentFogType() const override;
	void SetTextureTransformDimension( TextureStage_t textureStage, int dimension, bool projected ) override;
	void DisableTextureTransform( TextureStage_t textureStage ) override;
	void SetBumpEnvMatrix( TextureStage_t textureStage, float m00, float m01, float m10, float m11 ) override;
	void SetVertexShaderIndex( int vshIndex = -1 ) override;
	void SetPixelShaderIndex( int pshIndex = 0 ) override;
	void GetBackBufferDimensions( int &width, int &height ) const override;
	int GetMaxLights() const override;
	const LightDesc_t &GetLight( int lightNum ) const override;
	void SetPixelShaderFogParams( int reg ) override;
	void SetVertexShaderStateAmbientLightCube() override;
	void SetPixelShaderStateAmbientLightCube( int pshReg, bool bForceToBlack = false ) override;
	void CommitPixelShaderLighting( int pshReg ) override;
	CMeshBuilder *GetVertexModifyBuilder() override;
	bool InFlashlightMode() const override;
	const FlashlightState_t &GetFlashlightState( VMatrix &worldToTexture ) const override;
	bool InEditorMode() const override;
	MorphFormat_t GetBoundMorphFormat() override;
	void BindStandardTexture( Sampler_t sampler, StandardTextureId_t id ) override;
	ITexture *GetRenderTargetEx( int nRenderTargetID ) override;
	void SetToneMappingScaleLinear( const Vector &scale ) override;
	const Vector &GetToneMappingScaleLinear() const override;
	void LoadBoneMatrix( int boneIndex, const float *m ) override;
	void PerspectiveOffCenterX( double fovx, double aspect, double zNear, double zFar, double bottom, double top,
	    double left, double right ) override;
	void SetFloatRenderingParameter( int parm_number, float value ) override;
	void SetIntRenderingParameter( int parm_number, int value ) override;
	void SetVectorRenderingParameter( int parm_number, Vector const &value ) override;
	float GetFloatRenderingParameter( int parm_number ) const override;
	int GetIntRenderingParameter( int parm_number ) const override;
	Vector GetVectorRenderingParameter( int parm_number ) const override;
	void SetStencilEnable( bool onoff ) override;
	void SetStencilFailOperation( StencilOperation_t op ) override;
	void SetStencilZFailOperation( StencilOperation_t op ) override;
	void SetStencilPassOperation( StencilOperation_t op ) override;
	void SetStencilCompareFunction( StencilComparisonFunction_t cmpfn ) override;
	void SetStencilReferenceValue( int ref ) override;
	void SetStencilTestMask( uint32 msk ) override;
	void SetStencilWriteMask( uint32 msk ) override;
	void ClearStencilBufferRectangle( int xmin, int ymin, int xmax, int ymax, int value ) override;
	void GetDXLevelDefaults( uint &max_dxlevel, uint &recommended_dxlevel ) override;
	const FlashlightState_t &GetFlashlightStateEx( VMatrix &worldToTexture,
	    ITexture **pFlashlightDepthTexture ) const override;
	float GetAmbientLightCubeLuminance() override;
	void GetDX9LightState( LightState_t *state ) const override;
	int GetPixelFogCombo() override;
	void BindStandardVertexTexture( VertexTextureSampler_t sampler, StandardTextureId_t id ) override;
	bool IsHWMorphingEnabled() const override;
	void GetStandardTextureDimensions( int *pWidth, int *pHeight, StandardTextureId_t id ) override;
	void SetBooleanVertexShaderConstant( int var, BOOL const *pVec, int numBools = 1, bool bForce = false ) override;
	void SetIntegerVertexShaderConstant( int var, int const *pVec, int numIntVecs = 1, bool bForce = false ) override;
	void SetBooleanPixelShaderConstant( int var, BOOL const *pVec, int numBools = 1, bool bForce = false ) override;
	void SetIntegerPixelShaderConstant( int var, int const *pVec, int numIntVecs = 1, bool bForce = false ) override;
	bool ShouldWriteDepthToDestAlpha() const override;
	void PushDeformation( DeformationBase_t const *Deformation ) override;
	void PopDeformation() override;
	int GetNumActiveDeformations() const override;
	int GetPackedDeformationInformation( int nMaskOfUnderstoodDeformations, float *pConstantValuesOut, int nBufferSize,
	    int nMaximumDeformations, int *pNumDefsOut ) const override;
	void MarkUnusedVertexFields( unsigned int nFlags, int nTexCoordCount, bool *pUnusedTexCoords ) override;
	void ExecuteCommandBuffer( uint8 *pCmdBuffer ) override;
	void SetStandardTextureHandle( StandardTextureId_t nId, ShaderAPITextureHandle_t nHandle ) override;
	void GetCurrentColorCorrection( ShaderColorCorrectionInfo_t *pInfo ) override;
	void SetPSNearAndFarZ( int pshReg ) override;
	void SetDepthFeatheringPixelShaderConstant( int iConstant, float fDepthBlendScale ) override;
	int GetPixelFogCombo1( bool bSupportsRadial ) override;

	// IShaderAPI
	void ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil, int renderTargetWidth,
	    int renderTargetHeight ) override;
	void ClearColor3ub( unsigned char r, unsigned char g, unsigned char b ) override;
	void ClearColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a ) override;

	void BindVertexShader( VertexShaderHandle_t hVertexShader ) override {}

	void BindGeometryShader( GeometryShaderHandle_t hGeometryShader ) override {}

	void BindPixelShader( PixelShaderHandle_t hPixelShader ) override {}

	void SetRasterState( const ShaderRasterState_t &state ) override {}

	bool SetMode( void *hwnd, int nAdapter, const ShaderDeviceInfo_t &info ) override { return true; }

	void ChangeVideoMode( const ShaderDeviceInfo_t &info ) override {}

	StateSnapshot_t TakeSnapshot() override;
	void TexMinFilter( ShaderTexFilterMode_t texFilterMode ) override;
	void TexMagFilter( ShaderTexFilterMode_t texFilterMode ) override;
	void TexWrap( ShaderTexCoordComponent_t coord, ShaderTexWrapMode_t wrapMode ) override;

	void CopyRenderTargetToTexture( ShaderAPITextureHandle_t textureHandle ) override {}

	void Bind( IMaterial *pMaterial ) override;

	void FlushBufferedPrimitives() override {}

	IMesh *GetDynamicMesh( IMaterial *pMaterial, int nHWSkinBoneCount, bool bBuffered = true,
	    IMesh *pVertexOverride = 0, IMesh *pIndexOverride = 0 ) override;
	IMesh *GetDynamicMeshEx( IMaterial *pMaterial, VertexFormat_t vertexFormat, int nHWSkinBoneCount,
	    bool bBuffered = true, IMesh *pVertexOverride = 0, IMesh *pIndexOverride = 0 ) override;
	bool IsTranslucent( StateSnapshot_t id ) const override;
	bool IsAlphaTested( StateSnapshot_t id ) const override;
	bool UsesVertexAndPixelShaders( StateSnapshot_t id ) const override;
	bool IsDepthWriteEnabled( StateSnapshot_t id ) const override;
	VertexFormat_t ComputeVertexFormat( int numSnapshots, StateSnapshot_t *pIds ) const override;
	VertexFormat_t ComputeVertexUsage( int numSnapshots, StateSnapshot_t *pIds ) const override;
	void BeginPass( StateSnapshot_t snapshot ) override;
	void RenderPass( int nPass, int nPassCount ) override;
	void SetNumBoneWeights( int numBones ) override;
	void SetLight( int lightNum, const LightDesc_t &desc ) override;
	void SetLightingOrigin( Vector vLightingOrigin ) override;
	void SetAmbientLight( float r, float g, float b ) override;
	void SetAmbientLightCube( Vector4D cube[6] ) override;
	void ShadeMode( ShaderShadeMode_t mode ) override;
	void CullMode( MaterialCullMode_t cullMode ) override;
	void ForceDepthFuncEquals( bool bEnable ) override;
	void OverrideDepthEnable( bool bEnable, bool bDepthEnable ) override;
	void SetHeightClipZ( float z ) override;
	void SetHeightClipMode( enum MaterialHeightClipMode_t heightClipMode ) override;
	void SetClipPlane( int index, const float *pPlane ) override;
	void EnableClipPlane( int index, bool bEnable ) override;

	void SetSkinningMatrices() override {}

	ImageFormat GetNearestSupportedFormat( ImageFormat fmt, bool bFilteringRequired = true ) const override;
	ImageFormat GetNearestRenderTargetFormat( ImageFormat fmt ) const override;

	bool DoRenderTargetsNeedSeparateDepthBuffer() const override { return false; }

	ShaderAPITextureHandle_t CreateTexture( int width, int height, int depth, ImageFormat dstImageFormat,
	    int numMipLevels, int numCopies, int flags, const char *pDebugName,
	    const char *pTextureGroupName ) override;

	void DeleteTexture( ShaderAPITextureHandle_t textureHandle ) override {}

	ShaderAPITextureHandle_t CreateDepthTexture( ImageFormat renderTargetFormat, int width, int height,
	    const char *pDebugName, bool bTexture ) override;
	bool IsTexture( ShaderAPITextureHandle_t textureHandle ) override;
	bool IsTextureResident( ShaderAPITextureHandle_t textureHandle ) override;

	void ModifyTexture( ShaderAPITextureHandle_t textureHandle ) override {}

	void TexImage2D( int level, int cubeFaceID, ImageFormat dstFormat, int zOffset, int width, int height,
	    ImageFormat srcFormat, bool bSrcIsTiled, void *imageData ) override;
	void TexSubImage2D( int level, int cubeFaceID, int xOffset, int yOffset, int zOffset, int width, int height,
	    ImageFormat srcFormat, int srcStride, bool bSrcIsTiled, void *imageData ) override;

	void TexImageFromVTF( IVTFTexture *pVTF, int iVTFFrame ) override {}

	bool TexLock( int level, int cubeFaceID, int xOffset, int yOffset, int width, int height,
	    CPixelWriter &writer ) override;

	void TexUnlock() override {}

	void TexSetPriority( int priority ) override {}

	void BindTexture( Sampler_t sampler, ShaderAPITextureHandle_t textureHandle ) override {}

	void SetRenderTarget( ShaderAPITextureHandle_t colorTextureHandle = SHADER_RENDERTARGET_BACKBUFFER,
	    ShaderAPITextureHandle_t depthTextureHandle = SHADER_RENDERTARGET_DEPTHBUFFER ) override
	{
	}

	void ClearBuffersObeyStencil( bool bClearColor, bool bClearDepth ) override {}

	void ReadPixels( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat ) override;
	void ReadPixels( Rect_t *pSrcRect, Rect_t *pDstRect, unsigned char *data, ImageFormat dstFormat,
	    int nDstStride ) override;

	void FlushHardware() override {}

	void BeginFrame() override {}

	void EndFrame() override {}

	int SelectionMode( bool selectionMode ) override;

	void SelectionBuffer( unsigned int *pBuffer, int size ) override {}

	void ClearSelectionNames() override {}

	void LoadSelectionName( int name ) override {}

	void PushSelectionName( int name ) override {}

	void PopSelectionName() override {}

	void ForceHardwareSync() override {}

	void ClearSnapshots() override {}

	void FogStart( float fStart ) override {}

	void FogEnd( float fEnd ) override {}

	void SetFogZ( float fogZ ) override {}

	void SceneFogColor3ub( unsigned char r, unsigned char g, unsigned char b ) override {}

	void SceneFogMode( MaterialFogMode_t fogMode ) override {}

	bool CanDownloadTextures() const override { return false; }

	void ResetRenderState( bool bFullReset = true ) override {}

	int GetCurrentDynamicVBSize() override { return 0; }

	void DestroyVertexBuffers( bool bExitingLevel = false ) override {}

	void EvictManagedResources() override {}

	void SetAnisotropicLevel( int nAnisotropyLevel ) override {}

	void SyncToken( const char *pToken ) override {}

	void SetStandardVertexShaderConstants( float fOverbright ) override {}

	ShaderAPIOcclusionQuery_t CreateOcclusionQueryObject() override
	{
		return INVALID_SHADERAPI_OCCLUSION_QUERY_HANDLE;
	}

	void DestroyOcclusionQueryObject( ShaderAPIOcclusionQuery_t hQuery ) override {}

	void BeginOcclusionQueryDrawing( ShaderAPIOcclusionQuery_t hQuery ) override {}

	void EndOcclusionQueryDrawing( ShaderAPIOcclusionQuery_t hQuery ) override {}

	int OcclusionQuery_GetNumPixelsRendered( ShaderAPIOcclusionQuery_t hQuery, bool bFlush = false ) override
	{
		return 0;
	}

	void SetFlashlightState( const FlashlightState_t &state, const VMatrix &worldToTexture ) override {}

	void ClearVertexAndPixelShaderRefCounts() override {}

	void PurgeUnusedVertexAndPixelShaders() override {}

	void DXSupportLevelChanged() override {}

	void EnableUserClipTransformOverride( bool bEnable ) override {}

	void UserClipTransform( const VMatrix &worldToView ) override {}

	MorphFormat_t ComputeMorphFormat( int numSnapshots, StateSnapshot_t *pIds ) const override;

	void SetRenderTargetEx( int nRenderTargetID,
	    ShaderAPITextureHandle_t colorTextureHandle = SHADER_RENDERTARGET_BACKBUFFER,
	    ShaderAPITextureHandle_t depthTextureHandle = SHADER_RENDERTARGET_DEPTHBUFFER ) override
	{
	}

	void CopyRenderTargetToTextureEx( ShaderAPITextureHandle_t textureHandle, int nRenderTargetID,
	    Rect_t *pSrcRect = NULL, Rect_t *pDstRect = NULL ) override
	{
	}

	void CopyTextureToRenderTargetEx( int nRenderTargetID, ShaderAPITextureHandle_t textureHandle,
	    Rect_t *pSrcRect = NULL, Rect_t *pDstRect = NULL ) override
	{
	}

	void HandleDeviceLost() override {}

	void EnableLinearColorSpaceFrameBuffer( bool bEnable ) override {}

	void SetFullScreenTextureHandle( ShaderAPITextureHandle_t h ) override {}

	void SetFastClipPlane( const float *pPlane ) override {}

	void EnableFastClip( bool bEnable ) override {}

	void GetMaxToRender( IMesh *pMesh, bool bMaxUntilFlush, int *pMaxVerts, int *pMaxIndices ) override;

	int GetMaxVerticesToRender( IMaterial *pMaterial ) override { return 32768; }

	int GetMaxIndicesToRender() override { return 32768; }

	void DisableAllLocalLights() override {}

	int CompareSnapshots( StateSnapshot_t snapshot0, StateSnapshot_t snapshot1 ) override { return 0; }

	IMesh *GetFlexMesh() override;

	void SetFlashlightStateEx( const FlashlightState_t &state, const VMatrix &worldToTexture,
	    ITexture *pFlashlightDepthTexture ) override
	{
	}

	bool SupportsMSAAMode( int nMSAAMode ) override { return false; }

	bool OwnGPUResources( bool bEnable ) override { return false; }

	void GetFogDistances( float *fStart, float *fEnd, float *fFogZ ) override;

	void BeginPIXEvent( unsigned long color, const char *szName ) override {}

	void EndPIXEvent() override {}

	void SetPIXMarker( unsigned long color, const char *szName ) override {}

	void EnableAlphaToCoverage() override {}

	void DisableAlphaToCoverage() override {}

	void ComputeVertexDescription( unsigned char *pBuffer, VertexFormat_t vertexFormat, MeshDesc_t &desc ) const override
	{
	}

	bool SupportsShadowDepthTextures() override { return false; }

	void SetDisallowAccess( bool bDisallow ) override {}

	void EnableShaderShaderMutex( bool bEnable ) override {}

	void ShaderLock() override {}

	void ShaderUnlock() override {}

	ImageFormat GetShadowDepthTextureFormat() override { return IMAGE_FORMAT_UNKNOWN; }

	bool SupportsFetch4() override { return false; }

	void SetShadowDepthBiasFactors( float fShadowSlopeScaleDepthBias, float fShadowDepthBias ) override {}

	void BindVertexBuffer( int nStreamID, IVertexBuffer *pVertexBuffer, int nOffsetInBytes, int nFirstVertex,
	    int nVertexCount, VertexFormat_t fmt, int nRepetitions = 1 ) override
	{
	}

	void BindIndexBuffer( IIndexBuffer *pIndexBuffer, int nOffsetInBytes ) override {}

	void Draw( MaterialPrimitiveType_t primitiveType, int nFirstIndex, int nIndexCount ) override {}

	void PerformFullScreenStencilOperation() override {}

	void SetScissorRect( const int nLeft, const int nTop, const int nRight, const int nBottom,
	    const bool bEnableScissor ) override
	{
	}

	bool SupportsCSAAMode( int nNumSamples, int nQualityLevel ) override { return false; }

	void InvalidateDelayedShaderConstants() override {}

	float GammaToLinear_HardwareSpecific( float fGamma ) const override { return 0.0f; }

	float LinearToGamma_HardwareSpecific( float fLinear ) const override { return 0.0f; }

	void SetLinearToGammaConversionTextures( ShaderAPITextureHandle_t hSRGBWriteEnabledTexture,
	    ShaderAPITextureHandle_t hIdentityTexture ) override
	{
	}

	ImageFormat GetNullTextureFormat() override { return IMAGE_FORMAT_UNKNOWN; }

	void BindVertexTexture( VertexTextureSampler_t nSampler, ShaderAPITextureHandle_t textureHandle ) override {}

	void EnableHWMorphing( bool bEnable ) override {}

	void SetFlexWeights( int nFirstWeight, int nCount, const MorphWeight_t *pWeights ) override {}

	void FogMaxDensity( float flMaxDensity ) override {}

	void CreateTextures( ShaderAPITextureHandle_t *pHandles, int count, int width, int height, int depth,
	    ImageFormat dstImageFormat, int numMipLevels, int numCopies, int flags, const char *pDebugName,
	    const char *pTextureGroupName ) override;

	void AcquireThreadOwnership() override {}

	void ReleaseThreadOwnership() override {}

	void EnableBuffer2FramesAhead( bool bEnable ) override {}

	void PrintfVA( char *fmt, va_list vargs ) override {}

	void Printf( PRINTF_FORMAT_STRING const char *fmt, ... ) override {}

	float Knob( char *knobname, float *setvalue = NULL ) override { return 0.0f; }

	void OverrideAlphaWriteEnable( bool bEnable, bool bAlphaWriteEnable ) override {}

	void OverrideColorWriteEnable( bool bOverrideEnable, bool bColorWriteEnable ) override {}

	void ClearBuffersObeyStencilEx( bool bClearColor, bool bClearAlpha, bool bClearDepth ) override {}

	void CopyRenderTargetToScratchTexture( ShaderAPITextureHandle_t srcRt, ShaderAPITextureHandle_t dstTex,
	    Rect_t *pSrcRect = NULL, Rect_t *pDstRect = NULL ) override
	{
	}

	void LockRect( void **pOutBits, int *pOutPitch, ShaderAPITextureHandle_t texHandle, int mipmap, int x, int y,
	    int w, int h, bool bWrite, bool bRead ) override;

	void UnlockRect( ShaderAPITextureHandle_t texHandle, int mipmap ) override {}

	void TexLodClamp( int finest ) override {}

	void TexLodBias( float bias ) override {}

	void CopyTextureToTexture( ShaderAPITextureHandle_t srcTex, ShaderAPITextureHandle_t dstTex ) override {}

	int VertexFormatSize( VertexFormat_t vertexFormat ) const override { return 0; }

	void SceneFogRadial( bool bRadial ) override {}

	bool GetSceneFogRadial() override { return false; }

	// IMaterialSystemHardwareConfig
	int GetFrameBufferColorDepth() const override { return 0; }

	bool SupportsStaticControlFlow() const override { return true; }

	int GetDXSupportLevel() const override { return 95; }

	bool SupportsHDR() const override { return false; }

	bool SupportsSRGB() const override { return false; }

	bool FakeSRGBWrite() const override { return false; }

	bool CanDoSRGBReadFromRTs() const override { return true; }

	bool UsesSRGBCorrectBlending() const override { return false; }

	int GetSamplerCount() const override { return 4; }

	bool HasSetDeviceGammaRamp() const override { return false; }

	VertexCompressionType_t SupportsCompressedVertices() const override { return VERTEX_COMPRESSION_NONE; }

	int MaximumAnisotropicLevel() const override { return 0; }

	int MaxTextureWidth() const override { return 16384; }

	int MaxTextureHeight() const override { return 16384; }

	int TextureMemorySize() const override { return 1024 * 1024 * 1024; }

	bool SupportsMipmappedCubemaps() const override { return true; }

	bool SupportsNPO2Textures() const override { return true; }

	int NumVertexShaderConstants() const override { return 128; }

	int NumPixelShaderConstants() const override { return 8; }

	int MaxNumLights() const override { return 4; }

	int MaxTextureAspectRatio() const override { return 16384; }

	int MaxVertexShaderBlendMatrices() const override { return 0; }

	int MaxUserClipPlanes() const override { return 0; }

	bool UseFastClipping() const override { return false; }

	const char *GetShaderDLLName() const override { return "UNKNOWN"; }

	bool ReadPixelsFromFrontBuffer() const override { return true; }

	bool PreferDynamicTextures() const override { return false; }

	bool NeedsAAClamp() const override { return false; }

	bool NeedsATICentroidHack() const override { return false; }

	int GetMaxDXSupportLevel() const override { return 90; }

	bool SpecifiesFogColorInLinearSpace() const override { return false; }

	bool SupportsGLMixedSizeTargets() const override { return false; }

	bool IsAAEnabled() const override { return false; }

	int GetVertexSamplerCount() const override { return 0; }

	int GetMaxVertexTextureDimension() const override { return 0; }

	int GetFirstVertexSampler() const override { return 0; }

	bool HasSharedVertexSamplers() const override { return false; }

	int MaxTextureDepth() const override { return 0; }

	HDRType_t GetHDRType() const override { return HDR_TYPE_NONE; }

	HDRType_t GetHardwareHDRType() const override { return HDR_TYPE_NONE; }

	bool SupportsStreamOffset() const override { return false; }

	int StencilBufferBits() const override { return 0; }

	int MaxViewports() const override { return 1; }

	void OverrideStreamOffsetSupport( bool bOverrideEnabled, bool bEnableSupport ) override {}

	ShadowFilterMode_t GetShadowFilterMode( bool bForceLowQualityShadows, bool bPS30 ) const override
	{
		return SHADOWFILTERMODE_DEFAULT;
	}

	int NeedsShaderSRGBConversion() const override { return 0; }

	bool HasFastVertexTextures() const override { return false; }

	int MaxHWMorphBatchCount() const override { return 0; }

	bool SupportsHDRMode( HDRType_t nHDRMode ) const override { return false; }

	bool GetHDREnabled() const override { return true; }

	void SetHDREnabled( bool bEnable ) override {}

	bool SupportsBorderColor() const override { return false; }

	bool SupportsFetch4() const override { return false; }

	float GetShadowDepthBias() const override { return 0.0f; }

	float GetShadowSlopeScaleDepthBias() const override { return 0.0f; }

	bool PreferZPrepass() const override { return false; }

	bool SuppressPixelShaderCentroidHackFixup() const override { return true; }

	bool PreferTexturesInHWMemory() const override { return false; }

	bool PreferHardwareSync() const override { return false; }

	bool ActualHasFastVertexTextures() const override { return false; }

	bool SupportsShadowDepthTextures() const override { return false; }

	ImageFormat GetShadowDepthTextureFormat() const override { return IMAGE_FORMAT_RGBA8888; }

	ImageFormat GetHighPrecisionShadowDepthTextureFormat() const override { return IMAGE_FORMAT_RGBA8888; }

	ImageFormat GetNullTextureFormat() const override { return IMAGE_FORMAT_RGBA8888; }

	int GetMinDXSupportLevel() const override { return 90; }

	bool IsUnsupported() const override { return false; }

	float GetLightMapScaleFactor() const override { return 1.0f; }

	bool SupportsCascadedShadowMapping() const override { return true; }

	CSMQualityMode_t GetCSMQuality() const override { return CSMQUALITY_VERY_LOW; }

	bool SupportsBilinearPCFSampling() const override { return true; }

	CSMShaderMode_t GetCSMShaderMode( CSMQualityMode_t nQualityLevel ) const override
	{
		return CSMSHADERMODE_LOW_OR_VERY_LOW;
	}

	bool GetCSMAccurateBlending() const override { return true; }

	void SetCSMAccurateBlending( bool bEnable ) override {}

	bool SupportsResolveDepth() const override { return false; }

	bool HasFullResolutionDepthTexture() const override { return false; }

private:
	enum
	{
		TRANSLUCENT = 0x1,
		ALPHATESTED = 0x2,
		VERTEX_AND_PIXEL_SHADERS = 0x4,
		DEPTHWRITE = 0x8,
	};

	CEmptyMesh m_Mesh;
};

//-----------------------------------------------------------------------------
// Singletons and factories
//-----------------------------------------------------------------------------
static CShaderDeviceEmpty s_ShaderDeviceEmpty;
static CShaderDeviceMgrEmpty s_ShaderDeviceMgrEmpty;
static CShaderAPIEmpty g_ShaderAPIEmpty;
static CShaderShadowEmpty g_ShaderShadow;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderDeviceMgrEmpty, IShaderDeviceMgr, SHADER_DEVICE_MGR_INTERFACE_VERSION,
    s_ShaderDeviceMgrEmpty )
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderDeviceEmpty, IShaderDevice, SHADER_DEVICE_INTERFACE_VERSION,
    s_ShaderDeviceEmpty )
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderAPIEmpty, IShaderAPI, SHADERAPI_INTERFACE_VERSION, g_ShaderAPIEmpty )
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderAPIEmpty, IShaderDynamicAPI, SHADERDYNAMIC_INTERFACE_VERSION,
    g_ShaderAPIEmpty )
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderShadowEmpty, IShaderShadow, SHADERSHADOW_INTERFACE_VERSION, g_ShaderShadow )
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderAPIEmpty, IMaterialSystemHardwareConfig,
    MATERIALSYSTEM_HARDWARECONFIG_INTERFACE_VERSION, g_ShaderAPIEmpty )
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CShaderAPIEmpty, IDebugTextureInfo, DEBUG_TEXTURE_INFO_VERSION, g_ShaderAPIEmpty )

IShaderUtil *g_pShaderUtil;

static void *ShaderInterfaceFactory( const char *pInterfaceName, int *pReturnCode )
{
	if ( pReturnCode )
	{
		*pReturnCode = IFACE_OK;
	}
	if ( !Q_stricmp( pInterfaceName, SHADER_DEVICE_INTERFACE_VERSION ) )
		return static_cast<IShaderDevice *>( &s_ShaderDeviceEmpty );
	if ( !Q_stricmp( pInterfaceName, SHADERAPI_INTERFACE_VERSION ) )
		return static_cast<IShaderAPI *>( &g_ShaderAPIEmpty );
	if ( !Q_stricmp( pInterfaceName, SHADERDYNAMIC_INTERFACE_VERSION ) )
		return static_cast<IShaderDynamicAPI *>( &g_ShaderAPIEmpty );
	if ( !Q_stricmp( pInterfaceName, SHADERSHADOW_INTERFACE_VERSION ) )
		return static_cast<IShaderShadow *>( &g_ShaderShadow );
	if ( !Q_stricmp( pInterfaceName, MATERIALSYSTEM_HARDWARECONFIG_INTERFACE_VERSION ) )
		return static_cast<IMaterialSystemHardwareConfig *>( &g_ShaderAPIEmpty );
	if ( !Q_stricmp( pInterfaceName, DEBUG_TEXTURE_INFO_VERSION ) )
		return static_cast<IDebugTextureInfo *>( &g_ShaderAPIEmpty );

	if ( pReturnCode )
	{
		*pReturnCode = IFACE_FAILED;
	}
	return nullptr;
}

//-----------------------------------------------------------------------------
// CShaderDeviceMgrEmpty
//-----------------------------------------------------------------------------
bool CShaderDeviceMgrEmpty::Connect( CreateInterfaceFn factory )
{
	g_pShaderUtil = static_cast<IShaderUtil *>( factory( SHADER_UTIL_INTERFACE_VERSION, nullptr ) );
	return true;
}

void CShaderDeviceMgrEmpty::Disconnect()
{
	g_pShaderUtil = nullptr;
}

void *CShaderDeviceMgrEmpty::QueryInterface( const char *pInterfaceName )
{
	if ( !Q_stricmp( pInterfaceName, SHADER_DEVICE_MGR_INTERFACE_VERSION ) )
		return static_cast<IShaderDeviceMgr *>( this );
	if ( !Q_stricmp( pInterfaceName, MATERIALSYSTEM_HARDWARECONFIG_INTERFACE_VERSION ) )
		return static_cast<IMaterialSystemHardwareConfig *>( &g_ShaderAPIEmpty );
	return nullptr;
}

InitReturnVal_t CShaderDeviceMgrEmpty::Init()
{
	return INIT_OK;
}

void CShaderDeviceMgrEmpty::Shutdown()
{
}

bool CShaderDeviceMgrEmpty::SetAdapter( int nAdapter, int nFlags )
{
	return true;
}

CreateInterfaceFn CShaderDeviceMgrEmpty::SetMode( void *hWnd, int nAdapter, const ShaderDeviceInfo_t &mode )
{
	return ShaderInterfaceFactory;
}

int CShaderDeviceMgrEmpty::GetAdapterCount() const
{
	return 0;
}

bool CShaderDeviceMgrEmpty::GetRecommendedConfigurationInfo( int nAdapter, int nDXLevel, KeyValues *pConfiguration )
{
	return true;
}

void CShaderDeviceMgrEmpty::GetAdapterInfo( int adapter, MaterialAdapterInfo_t &info ) const
{
	memset( &info, 0, sizeof( info ) );
	info.m_nDXSupportLevel = 90;
}

int CShaderDeviceMgrEmpty::GetModeCount( int nAdapter ) const
{
	return 0;
}

void CShaderDeviceMgrEmpty::GetModeInfo( ShaderDisplayMode_t *pInfo, int nAdapter, int nMode ) const
{
}

void CShaderDeviceMgrEmpty::GetCurrentModeInfo( ShaderDisplayMode_t *pInfo, int nAdapter ) const
{
}

//-----------------------------------------------------------------------------
// CShaderDeviceEmpty
//-----------------------------------------------------------------------------
void CShaderDeviceEmpty::GetWindowSize( int &width, int &height ) const
{
	width = IsPC() ? 0 : 640;
	height = IsPC() ? 0 : 480;
}

void CShaderDeviceEmpty::GetBackBufferDimensions( int &width, int &height ) const
{
	width = IsPC() ? 1024 : 640;
	height = IsPC() ? 768 : 480;
}

void CShaderDeviceEmpty::SpewDriverInfo() const
{
	Warning( "Empty shader\n" );
}

bool CShaderDeviceEmpty::AddView( void *hwnd )
{
	return true;
}

void CShaderDeviceEmpty::RemoveView( void *hwnd )
{
}

void CShaderDeviceEmpty::SetView( void *hwnd )
{
}

void CShaderDeviceEmpty::ReleaseResources()
{
}

void CShaderDeviceEmpty::ReacquireResources()
{
}

IMesh *CShaderDeviceEmpty::CreateStaticMesh( VertexFormat_t fmt, const char *pTextureBudgetGroup, IMaterial *pMaterial )
{
	return &m_Mesh;
}

void CShaderDeviceEmpty::DestroyStaticMesh( IMesh *mesh )
{
}

IVertexBuffer *CShaderDeviceEmpty::CreateVertexBuffer( ShaderBufferType_t type, VertexFormat_t fmt, int nVertexCount,
    const char *pBudgetGroup )
{
	return ( type == SHADER_BUFFER_TYPE_STATIC || type == SHADER_BUFFER_TYPE_STATIC_TEMP ) ? &m_Mesh : &m_DynamicMesh;
}

void CShaderDeviceEmpty::DestroyVertexBuffer( IVertexBuffer *pVertexBuffer )
{
}

IIndexBuffer *CShaderDeviceEmpty::CreateIndexBuffer( ShaderBufferType_t bufferType, MaterialIndexFormat_t fmt,
    int nIndexCount, const char *pBudgetGroup )
{
	switch ( bufferType )
	{
	case SHADER_BUFFER_TYPE_STATIC:
	case SHADER_BUFFER_TYPE_STATIC_TEMP:
		return &m_Mesh;
	case SHADER_BUFFER_TYPE_DYNAMIC:
	case SHADER_BUFFER_TYPE_DYNAMIC_TEMP:
		return &m_DynamicMesh;
	}
	Assert( 0 );
	return nullptr;
}

void CShaderDeviceEmpty::DestroyIndexBuffer( IIndexBuffer *pIndexBuffer )
{
}

IVertexBuffer *CShaderDeviceEmpty::GetDynamicVertexBuffer( int streamID, VertexFormat_t vertexFormat, bool bBuffered )
{
	return &m_DynamicMesh;
}

IIndexBuffer *CShaderDeviceEmpty::GetDynamicIndexBuffer( MaterialIndexFormat_t fmt, bool bBuffered )
{
	return &m_Mesh;
}

char *CShaderDeviceEmpty::GetDisplayDeviceName()
{
	static char s_DisplayDeviceName[] = "";
	return s_DisplayDeviceName;
}

//-----------------------------------------------------------------------------
// CEmptyMesh
//-----------------------------------------------------------------------------
CEmptyMesh::CEmptyMesh( bool bIsDynamic ) : m_bIsDynamic( bIsDynamic )
{
	m_pVertexMemory = new unsigned char[VERTEX_BUFFER_SIZE];
}

CEmptyMesh::~CEmptyMesh()
{
	delete[] m_pVertexMemory;
}

bool CEmptyMesh::Lock( int nMaxIndexCount, bool bAppend, IndexDesc_t &desc )
{
	static int s_BogusIndex;
	desc.m_pIndices = reinterpret_cast<unsigned short *>( &s_BogusIndex );
	desc.m_nIndexSize = 0;
	desc.m_nFirstIndex = 0;
	desc.m_nOffset = 0;
	return true;
}

void CEmptyMesh::Unlock( int nWrittenIndexCount, IndexDesc_t &desc )
{
}

void CEmptyMesh::ModifyBegin( bool bReadOnly, int nFirstIndex, int nIndexCount, IndexDesc_t &desc )
{
	Lock( nIndexCount, false, desc );
}

void CEmptyMesh::ModifyEnd( IndexDesc_t &desc )
{
}

void CEmptyMesh::Spew( int nIndexCount, const IndexDesc_t &desc )
{
}

void CEmptyMesh::ValidateData( int nIndexCount, const IndexDesc_t &desc )
{
}

bool CEmptyMesh::Lock( int nVertexCount, bool bAppend, VertexDesc_t &desc )
{
	desc.m_pPosition = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_pNormal = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_pColor = m_pVertexMemory;
	for ( int i = 0; i < VERTEX_MAX_TEXTURE_COORDINATES; ++i )
		desc.m_pTexCoord[i] = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_pBoneWeight = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_pBoneMatrixIndex = m_pVertexMemory;
	desc.m_pTangentS = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_pTangentT = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_pUserData = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_pSpecular = m_pVertexMemory;
	desc.m_pWrinkle = reinterpret_cast<float *>( m_pVertexMemory );
	desc.m_NumBoneWeights = 2;

	desc.m_VertexSize_Position = 0;
	desc.m_VertexSize_BoneWeight = 0;
	desc.m_VertexSize_BoneMatrixIndex = 0;
	desc.m_VertexSize_Normal = 0;
	desc.m_VertexSize_Color = 0;
	for ( int i = 0; i < VERTEX_MAX_TEXTURE_COORDINATES; ++i )
		desc.m_VertexSize_TexCoord[i] = 0;
	desc.m_VertexSize_TangentS = 0;
	desc.m_VertexSize_TangentT = 0;
	desc.m_VertexSize_UserData = 0;
	desc.m_VertexSize_Specular = 0;
	desc.m_VertexSize_Wrinkle = 0;
	desc.m_ActualVertexSize = 0;

	desc.m_nFirstVertex = 0;
	desc.m_nOffset = 0;
	return true;
}

void CEmptyMesh::Unlock( int nVertexCount, VertexDesc_t &desc )
{
}

void CEmptyMesh::Spew( int nVertexCount, const VertexDesc_t &desc )
{
}

void CEmptyMesh::ValidateData( int nVertexCount, const VertexDesc_t &desc )
{
}

void CEmptyMesh::LockMesh( int numVerts, int numIndices, MeshDesc_t &desc, MeshBuffersAllocationSettings_t *pSettings )
{
	Lock( numVerts, false, *static_cast<VertexDesc_t *>( &desc ) );
	Lock( numIndices, false, *static_cast<IndexDesc_t *>( &desc ) );
}

void CEmptyMesh::UnlockMesh( int numVerts, int numIndices, MeshDesc_t &desc )
{
}

void CEmptyMesh::ModifyBeginEx( bool bReadOnly, int firstVertex, int numVerts, int firstIndex, int numIndices,
    MeshDesc_t &desc )
{
	Lock( numVerts, false, *static_cast<VertexDesc_t *>( &desc ) );
	Lock( numIndices, false, *static_cast<IndexDesc_t *>( &desc ) );
}

void CEmptyMesh::ModifyBegin( int firstVertex, int numVerts, int firstIndex, int numIndices, MeshDesc_t &desc )
{
	ModifyBeginEx( false, firstVertex, numVerts, firstIndex, numIndices, desc );
}

void CEmptyMesh::ModifyEnd( MeshDesc_t &desc )
{
}

int CEmptyMesh::VertexCount() const
{
	return 0;
}

void CEmptyMesh::SetPrimitiveType( MaterialPrimitiveType_t type )
{
}

void CEmptyMesh::Draw( int firstIndex, int numIndices )
{
}

void CEmptyMesh::DrawModulated( const Vector4D &vecDiffuseModulation, int firstIndex, int numIndices )
{
}

void CEmptyMesh::Draw( CPrimList *pPrims, int nPrims )
{
}

void CEmptyMesh::CopyToMeshBuilder( int iStartVert, int nVerts, int iStartIndex, int nIndices, int indexOffset,
    CMeshBuilder &builder )
{
}

void CEmptyMesh::Spew( int numVerts, int numIndices, const MeshDesc_t &desc )
{
}

void CEmptyMesh::ValidateData( int numVerts, int numIndices, const MeshDesc_t &desc )
{
}

//-----------------------------------------------------------------------------
// CShaderShadowEmpty
//-----------------------------------------------------------------------------
CShaderShadowEmpty::CShaderShadowEmpty()
    : m_IsTranslucent( false ), m_IsAlphaTested( false ), m_bIsDepthWriteEnabled( true ), m_bUsesVertexAndPixelShaders( false )
{
}

CShaderShadowEmpty::~CShaderShadowEmpty()
{
}

void CShaderShadowEmpty::SetDefaultState()
{
	m_IsTranslucent = false;
	m_IsAlphaTested = false;
	m_bIsDepthWriteEnabled = true;
	m_bUsesVertexAndPixelShaders = false;
}

void CShaderShadowEmpty::DepthFunc( ShaderDepthFunc_t depthFunc )
{
}

void CShaderShadowEmpty::EnableDepthWrites( bool bEnable )
{
	m_bIsDepthWriteEnabled = bEnable;
}

void CShaderShadowEmpty::EnableDepthTest( bool bEnable )
{
}

void CShaderShadowEmpty::EnablePolyOffset( PolygonOffsetMode_t nOffsetMode )
{
}

void CShaderShadowEmpty::EnableStencil( bool bEnable )
{
}

void CShaderShadowEmpty::StencilFunc( ShaderStencilFunc_t stencilFunc )
{
}

void CShaderShadowEmpty::StencilPassOp( ShaderStencilOp_t stencilOp )
{
}

void CShaderShadowEmpty::StencilFailOp( ShaderStencilOp_t stencilOp )
{
}

void CShaderShadowEmpty::StencilDepthFailOp( ShaderStencilOp_t stencilOp )
{
}

void CShaderShadowEmpty::StencilReference( int nReference )
{
}

void CShaderShadowEmpty::StencilMask( int nMask )
{
}

void CShaderShadowEmpty::StencilWriteMask( int nMask )
{
}

void CShaderShadowEmpty::EnableColorWrites( bool bEnable )
{
}

void CShaderShadowEmpty::EnableAlphaWrites( bool bEnable )
{
}

void CShaderShadowEmpty::EnableBlending( bool bEnable )
{
	m_IsTranslucent = bEnable;
}

void CShaderShadowEmpty::BlendFunc( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
}

void CShaderShadowEmpty::EnableAlphaTest( bool bEnable )
{
	m_IsAlphaTested = bEnable;
}

void CShaderShadowEmpty::AlphaFunc( ShaderAlphaFunc_t alphaFunc, float alphaRef )
{
}

void CShaderShadowEmpty::PolyMode( ShaderPolyModeFace_t face, ShaderPolyMode_t polyMode )
{
}

void CShaderShadowEmpty::EnableCulling( bool bEnable )
{
}

void CShaderShadowEmpty::EnableConstantColor( bool bEnable )
{
}

void CShaderShadowEmpty::VertexShaderVertexFormat( unsigned int nFlags, int nTexCoordCount, int *pTexCoordDimensions,
    int nUserDataSize )
{
}

void CShaderShadowEmpty::SetVertexShader( const char *pShaderName, int vshIndex )
{
	m_bUsesVertexAndPixelShaders = ( pShaderName != nullptr );
}

void CShaderShadowEmpty::SetPixelShader( const char *pShaderName, int pshIndex )
{
	m_bUsesVertexAndPixelShaders = ( pShaderName != nullptr );
}

void CShaderShadowEmpty::EnableLighting( bool bEnable )
{
}

void CShaderShadowEmpty::EnableSpecular( bool bEnable )
{
}

void CShaderShadowEmpty::EnableSRGBWrite( bool bEnable )
{
}

void CShaderShadowEmpty::EnableSRGBRead( Sampler_t sampler, bool bEnable )
{
}

void CShaderShadowEmpty::EnableVertexBlend( bool bEnable )
{
}

void CShaderShadowEmpty::OverbrightValue( TextureStage_t stage, float value )
{
}

void CShaderShadowEmpty::EnableTexture( Sampler_t sampler, bool bEnable )
{
}

void CShaderShadowEmpty::EnableTexGen( TextureStage_t stage, bool bEnable )
{
}

void CShaderShadowEmpty::TexGen( TextureStage_t stage, ShaderTexGenParam_t param )
{
}

void CShaderShadowEmpty::EnableCustomPixelPipe( bool bEnable )
{
}

void CShaderShadowEmpty::CustomTextureStages( int stageCount )
{
}

void CShaderShadowEmpty::CustomTextureOperation( TextureStage_t stage, ShaderTexChannel_t channel, ShaderTexOp_t op,
    ShaderTexArg_t arg1, ShaderTexArg_t arg2 )
{
}

void CShaderShadowEmpty::DrawFlags( unsigned int drawFlags )
{
}

void CShaderShadowEmpty::EnableAlphaPipe( bool bEnable )
{
}

void CShaderShadowEmpty::EnableConstantAlpha( bool bEnable )
{
}

void CShaderShadowEmpty::EnableVertexAlpha( bool bEnable )
{
}

void CShaderShadowEmpty::EnableTextureAlpha( TextureStage_t stage, bool bEnable )
{
}

void CShaderShadowEmpty::EnableBlendingSeparateAlpha( bool bEnable )
{
}

void CShaderShadowEmpty::BlendFuncSeparateAlpha( ShaderBlendFactor_t srcFactor, ShaderBlendFactor_t dstFactor )
{
}

void CShaderShadowEmpty::FogMode( ShaderFogMode_t fogMode )
{
}

void CShaderShadowEmpty::SetDiffuseMaterialSource( ShaderMaterialSource_t materialSource )
{
}

void CShaderShadowEmpty::SetMorphFormat( MorphFormat_t flags )
{
}

void CShaderShadowEmpty::DisableFogGammaCorrection( bool bDisable )
{
}

void CShaderShadowEmpty::EnableAlphaToCoverage( bool bEnable )
{
}

void CShaderShadowEmpty::SetShadowDepthFiltering( Sampler_t stage )
{
}

void CShaderShadowEmpty::BlendOp( ShaderBlendOp_t blendOp )
{
}

void CShaderShadowEmpty::BlendOpSeparateAlpha( ShaderBlendOp_t blendOp )
{
}

//-----------------------------------------------------------------------------
// CShaderAPIEmpty
//-----------------------------------------------------------------------------
CShaderAPIEmpty::CShaderAPIEmpty() : m_Mesh( false )
{
}

CShaderAPIEmpty::~CShaderAPIEmpty()
{
}

StateSnapshot_t CShaderAPIEmpty::TakeSnapshot()
{
	StateSnapshot_t id = 0;
	if ( g_ShaderShadow.m_IsTranslucent )
		id |= TRANSLUCENT;
	if ( g_ShaderShadow.m_IsAlphaTested )
		id |= ALPHATESTED;
	if ( g_ShaderShadow.m_bUsesVertexAndPixelShaders )
		id |= VERTEX_AND_PIXEL_SHADERS;
	if ( g_ShaderShadow.m_bIsDepthWriteEnabled )
		id |= DEPTHWRITE;
	return id;
}

bool CShaderAPIEmpty::IsTranslucent( StateSnapshot_t id ) const
{
	return ( id & TRANSLUCENT ) != 0;
}

bool CShaderAPIEmpty::IsAlphaTested( StateSnapshot_t id ) const
{
	return ( id & ALPHATESTED ) != 0;
}

bool CShaderAPIEmpty::IsDepthWriteEnabled( StateSnapshot_t id ) const
{
	return ( id & DEPTHWRITE ) != 0;
}

bool CShaderAPIEmpty::UsesVertexAndPixelShaders( StateSnapshot_t id ) const
{
	return ( id & VERTEX_AND_PIXEL_SHADERS ) != 0;
}

VertexFormat_t CShaderAPIEmpty::ComputeVertexFormat( int numSnapshots, StateSnapshot_t *pIds ) const
{
	return 0;
}

VertexFormat_t CShaderAPIEmpty::ComputeVertexUsage( int numSnapshots, StateSnapshot_t *pIds ) const
{
	return 0;
}

MorphFormat_t CShaderAPIEmpty::ComputeMorphFormat( int numSnapshots, StateSnapshot_t *pIds ) const
{
	return 0;
}

void CShaderAPIEmpty::SetViewports( int nCount, const ShaderViewport_t *pViewports )
{
}

int CShaderAPIEmpty::GetViewports( ShaderViewport_t *pViewports, int nMax ) const
{
	return 1;
}

double CShaderAPIEmpty::CurrentTime() const
{
	return Sys_FloatTime();
}

void CShaderAPIEmpty::GetLightmapDimensions( int *w, int *h )
{
	if ( g_pShaderUtil )
		g_pShaderUtil->GetLightmapDimensions( w, h );
	else
		*w = *h = 0;
}

MaterialFogMode_t CShaderAPIEmpty::GetSceneFogMode()
{
	return MATERIAL_FOG_NONE;
}

void CShaderAPIEmpty::GetSceneFogColor( unsigned char *rgb )
{
	rgb[0] = rgb[1] = rgb[2] = 0;
}

void CShaderAPIEmpty::MatrixMode( MaterialMatrixMode_t matrixMode )
{
}

void CShaderAPIEmpty::PushMatrix()
{
}

void CShaderAPIEmpty::PopMatrix()
{
}

void CShaderAPIEmpty::LoadMatrix( float *m )
{
}

void CShaderAPIEmpty::MultMatrix( float *m )
{
}

void CShaderAPIEmpty::MultMatrixLocal( float *m )
{
}

void CShaderAPIEmpty::GetMatrix( MaterialMatrixMode_t matrixMode, float *dst )
{
	memset( dst, 0, sizeof( float ) * 16 );
}

void CShaderAPIEmpty::LoadIdentity()
{
}

void CShaderAPIEmpty::LoadCameraToWorld()
{
}

void CShaderAPIEmpty::Ortho( double left, double right, double bottom, double top, double zNear, double zFar )
{
}

void CShaderAPIEmpty::PerspectiveX( double fovx, double aspect, double zNear, double zFar )
{
}

void CShaderAPIEmpty::PerspectiveOffCenterX( double fovx, double aspect, double zNear, double zFar, double bottom,
    double top, double left, double right )
{
}

void CShaderAPIEmpty::PickMatrix( int x, int y, int width, int height )
{
}

void CShaderAPIEmpty::Rotate( float angle, float x, float y, float z )
{
}

void CShaderAPIEmpty::Translate( float x, float y, float z )
{
}

void CShaderAPIEmpty::Scale( float x, float y, float z )
{
}

void CShaderAPIEmpty::ScaleXY( float x, float y )
{
}

void CShaderAPIEmpty::Color3f( float r, float g, float b )
{
}

void CShaderAPIEmpty::Color3fv( float const *pColor )
{
}

void CShaderAPIEmpty::Color4f( float r, float g, float b, float a )
{
}

void CShaderAPIEmpty::Color4fv( float const *pColor )
{
}

void CShaderAPIEmpty::Color3ub( unsigned char r, unsigned char g, unsigned char b )
{
}

void CShaderAPIEmpty::Color3ubv( unsigned char const *pColor )
{
}

void CShaderAPIEmpty::Color4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
}

void CShaderAPIEmpty::Color4ubv( unsigned char const *pColor )
{
}

void CShaderAPIEmpty::SetVertexShaderConstant( int var, float const *pVec, int numConst, bool bForce )
{
}

void CShaderAPIEmpty::SetPixelShaderConstant( int var, float const *pVec, int numConst, bool bForce )
{
}

void CShaderAPIEmpty::SetDefaultState()
{
}

void CShaderAPIEmpty::GetWorldSpaceCameraPosition( float *pPos ) const
{
	pPos[0] = pPos[1] = pPos[2] = 0.0f;
}

int CShaderAPIEmpty::GetCurrentNumBones() const
{
	return 0;
}

int CShaderAPIEmpty::GetCurrentLightCombo() const
{
	return 0;
}

MaterialFogMode_t CShaderAPIEmpty::GetCurrentFogType() const
{
	return MATERIAL_FOG_NONE;
}

void CShaderAPIEmpty::SetTextureTransformDimension( TextureStage_t textureStage, int dimension, bool projected )
{
}

void CShaderAPIEmpty::DisableTextureTransform( TextureStage_t textureStage )
{
}

void CShaderAPIEmpty::SetBumpEnvMatrix( TextureStage_t textureStage, float m00, float m01, float m10, float m11 )
{
}

void CShaderAPIEmpty::SetVertexShaderIndex( int vshIndex )
{
}

void CShaderAPIEmpty::SetPixelShaderIndex( int pshIndex )
{
}

void CShaderAPIEmpty::GetBackBufferDimensions( int &width, int &height ) const
{
	s_ShaderDeviceEmpty.GetBackBufferDimensions( width, height );
}

int CShaderAPIEmpty::GetMaxLights() const
{
	return 4;
}

const LightDesc_t &CShaderAPIEmpty::GetLight( int lightNum ) const
{
	static const LightDesc_t disabled{};
	return disabled;
}

void CShaderAPIEmpty::SetPixelShaderFogParams( int reg )
{
}

void CShaderAPIEmpty::SetVertexShaderStateAmbientLightCube()
{
}

void CShaderAPIEmpty::SetPixelShaderStateAmbientLightCube( int pshReg, bool bForceToBlack )
{
}

void CShaderAPIEmpty::CommitPixelShaderLighting( int pshReg )
{
}

CMeshBuilder *CShaderAPIEmpty::GetVertexModifyBuilder()
{
	return nullptr;
}

bool CShaderAPIEmpty::InFlashlightMode() const
{
	return false;
}

const FlashlightState_t &CShaderAPIEmpty::GetFlashlightState( VMatrix &worldToTexture ) const
{
	static FlashlightState_t state;
	return state;
}

bool CShaderAPIEmpty::InEditorMode() const
{
	return false;
}

MorphFormat_t CShaderAPIEmpty::GetBoundMorphFormat()
{
	return 0;
}

void CShaderAPIEmpty::BindStandardTexture( Sampler_t sampler, StandardTextureId_t id )
{
}

ITexture *CShaderAPIEmpty::GetRenderTargetEx( int nRenderTargetID )
{
	return nullptr;
}

void CShaderAPIEmpty::SetToneMappingScaleLinear( const Vector &scale )
{
}

const Vector &CShaderAPIEmpty::GetToneMappingScaleLinear() const
{
	static Vector scale( 0.0f, 0.0f, 0.0f );
	return scale;
}

void CShaderAPIEmpty::LoadBoneMatrix( int boneIndex, const float *m )
{
}

void CShaderAPIEmpty::SetFloatRenderingParameter( int parm_number, float value )
{
}

void CShaderAPIEmpty::SetIntRenderingParameter( int parm_number, int value )
{
}

void CShaderAPIEmpty::SetVectorRenderingParameter( int parm_number, Vector const &value )
{
}

float CShaderAPIEmpty::GetFloatRenderingParameter( int parm_number ) const
{
	return 0.0f;
}

int CShaderAPIEmpty::GetIntRenderingParameter( int parm_number ) const
{
	return 0;
}

Vector CShaderAPIEmpty::GetVectorRenderingParameter( int parm_number ) const
{
	return Vector( 0.0f, 0.0f, 0.0f );
}

void CShaderAPIEmpty::SetStencilEnable( bool onoff )
{
}

void CShaderAPIEmpty::SetStencilFailOperation( StencilOperation_t op )
{
}

void CShaderAPIEmpty::SetStencilZFailOperation( StencilOperation_t op )
{
}

void CShaderAPIEmpty::SetStencilPassOperation( StencilOperation_t op )
{
}

void CShaderAPIEmpty::SetStencilCompareFunction( StencilComparisonFunction_t cmpfn )
{
}

void CShaderAPIEmpty::SetStencilReferenceValue( int ref )
{
}

void CShaderAPIEmpty::SetStencilTestMask( uint32 msk )
{
}

void CShaderAPIEmpty::SetStencilWriteMask( uint32 msk )
{
}

void CShaderAPIEmpty::ClearStencilBufferRectangle( int xmin, int ymin, int xmax, int ymax, int value )
{
}

void CShaderAPIEmpty::GetDXLevelDefaults( uint &max_dxlevel, uint &recommended_dxlevel )
{
	max_dxlevel = 95;
	recommended_dxlevel = 95;
}

const FlashlightState_t &CShaderAPIEmpty::GetFlashlightStateEx( VMatrix &worldToTexture,
    ITexture **pFlashlightDepthTexture ) const
{
	static FlashlightState_t state;
	if ( pFlashlightDepthTexture )
		*pFlashlightDepthTexture = nullptr;
	return state;
}

float CShaderAPIEmpty::GetAmbientLightCubeLuminance()
{
	return 0.0f;
}

void CShaderAPIEmpty::GetDX9LightState( LightState_t *state ) const
{
	state->m_nNumLights = 0;
	state->m_bAmbientLight = false;
	state->m_bStaticLightVertex = false;
	state->m_bStaticLightTexel = false;
}

int CShaderAPIEmpty::GetPixelFogCombo()
{
	return 0;
}

void CShaderAPIEmpty::BindStandardVertexTexture( VertexTextureSampler_t sampler, StandardTextureId_t id )
{
}

bool CShaderAPIEmpty::IsHWMorphingEnabled() const
{
	return false;
}

void CShaderAPIEmpty::GetStandardTextureDimensions( int *pWidth, int *pHeight, StandardTextureId_t id )
{
	*pWidth = *pHeight = 0;
}

void CShaderAPIEmpty::SetBooleanVertexShaderConstant( int var, BOOL const *pVec, int numBools, bool bForce )
{
}

void CShaderAPIEmpty::SetIntegerVertexShaderConstant( int var, int const *pVec, int numIntVecs, bool bForce )
{
}

void CShaderAPIEmpty::SetBooleanPixelShaderConstant( int var, BOOL const *pVec, int numBools, bool bForce )
{
}

void CShaderAPIEmpty::SetIntegerPixelShaderConstant( int var, int const *pVec, int numIntVecs, bool bForce )
{
}

bool CShaderAPIEmpty::ShouldWriteDepthToDestAlpha() const
{
	return false;
}

void CShaderAPIEmpty::PushDeformation( DeformationBase_t const *Deformation )
{
}

void CShaderAPIEmpty::PopDeformation()
{
}

int CShaderAPIEmpty::GetNumActiveDeformations() const
{
	return 0;
}

int CShaderAPIEmpty::GetPackedDeformationInformation( int nMaskOfUnderstoodDeformations, float *pConstantValuesOut,
    int nBufferSize, int nMaximumDeformations, int *pNumDefsOut ) const
{
	*pNumDefsOut = 0;
	return 0;
}

void CShaderAPIEmpty::MarkUnusedVertexFields( unsigned int nFlags, int nTexCoordCount, bool *pUnusedTexCoords )
{
}

void CShaderAPIEmpty::ExecuteCommandBuffer( uint8 *pCmdBuffer )
{
}

void CShaderAPIEmpty::SetStandardTextureHandle( StandardTextureId_t nId, ShaderAPITextureHandle_t nHandle )
{
}

void CShaderAPIEmpty::GetCurrentColorCorrection( ShaderColorCorrectionInfo_t *pInfo )
{
	pInfo->m_bIsEnabled = false;
	pInfo->m_nLookupCount = 0;
	pInfo->m_flDefaultWeight = 0.0f;
}

void CShaderAPIEmpty::SetPSNearAndFarZ( int pshReg )
{
}

void CShaderAPIEmpty::SetDepthFeatheringPixelShaderConstant( int iConstant, float fDepthBlendScale )
{
}

int CShaderAPIEmpty::GetPixelFogCombo1( bool bSupportsRadial )
{
	return 0;
}

void CShaderAPIEmpty::ClearBuffers( bool bClearColor, bool bClearDepth, bool bClearStencil, int renderTargetWidth,
    int renderTargetHeight )
{
}

void CShaderAPIEmpty::ClearColor3ub( unsigned char r, unsigned char g, unsigned char b )
{
}

void CShaderAPIEmpty::ClearColor4ub( unsigned char r, unsigned char g, unsigned char b, unsigned char a )
{
}

void CShaderAPIEmpty::TexMinFilter( ShaderTexFilterMode_t texFilterMode )
{
}

void CShaderAPIEmpty::TexMagFilter( ShaderTexFilterMode_t texFilterMode )
{
}

void CShaderAPIEmpty::TexWrap( ShaderTexCoordComponent_t coord, ShaderTexWrapMode_t wrapMode )
{
}

void CShaderAPIEmpty::Bind( IMaterial *pMaterial )
{
}

IMesh *CShaderAPIEmpty::GetDynamicMesh( IMaterial *pMaterial, int nHWSkinBoneCount, bool bBuffered,
    IMesh *pVertexOverride, IMesh *pIndexOverride )
{
	return &m_Mesh;
}

IMesh *CShaderAPIEmpty::GetDynamicMeshEx( IMaterial *pMaterial, VertexFormat_t vertexFormat, int nHWSkinBoneCount,
    bool bBuffered, IMesh *pVertexOverride, IMesh *pIndexOverride )
{
	return &m_Mesh;
}

IMesh *CShaderAPIEmpty::GetFlexMesh()
{
	return &m_Mesh;
}

void CShaderAPIEmpty::BeginPass( StateSnapshot_t snapshot )
{
}

void CShaderAPIEmpty::RenderPass( int nPass, int nPassCount )
{
}

void CShaderAPIEmpty::SetNumBoneWeights( int numBones )
{
}

void CShaderAPIEmpty::SetLight( int lightNum, const LightDesc_t &desc )
{
}

void CShaderAPIEmpty::SetLightingOrigin( Vector vLightingOrigin )
{
}

void CShaderAPIEmpty::SetAmbientLight( float r, float g, float b )
{
}

void CShaderAPIEmpty::SetAmbientLightCube( Vector4D cube[6] )
{
}

void CShaderAPIEmpty::ShadeMode( ShaderShadeMode_t mode )
{
}

void CShaderAPIEmpty::CullMode( MaterialCullMode_t cullMode )
{
}

void CShaderAPIEmpty::ForceDepthFuncEquals( bool bEnable )
{
}

void CShaderAPIEmpty::OverrideDepthEnable( bool bEnable, bool bDepthEnable )
{
}

void CShaderAPIEmpty::SetHeightClipZ( float z )
{
}

void CShaderAPIEmpty::SetHeightClipMode( enum MaterialHeightClipMode_t heightClipMode )
{
}

void CShaderAPIEmpty::SetClipPlane( int index, const float *pPlane )
{
}

void CShaderAPIEmpty::EnableClipPlane( int index, bool bEnable )
{
}

ImageFormat CShaderAPIEmpty::GetNearestSupportedFormat( ImageFormat fmt, bool bFilteringRequired ) const
{
	return fmt;
}

ImageFormat CShaderAPIEmpty::GetNearestRenderTargetFormat( ImageFormat fmt ) const
{
	return fmt;
}

ShaderAPITextureHandle_t CShaderAPIEmpty::CreateTexture( int width, int height, int depth,
    ImageFormat dstImageFormat, int numMipLevels, int numCopies, int flags, const char *pDebugName,
    const char *pTextureGroupName )
{
	return INVALID_SHADERAPI_TEXTURE_HANDLE;
}

void CShaderAPIEmpty::CreateTextures( ShaderAPITextureHandle_t *pHandles, int count, int width, int height, int depth,
    ImageFormat dstImageFormat, int numMipLevels, int numCopies, int flags, const char *pDebugName,
    const char *pTextureGroupName )
{
	for ( int i = 0; i < count; ++i )
		pHandles[i] = INVALID_SHADERAPI_TEXTURE_HANDLE;
}

ShaderAPITextureHandle_t CShaderAPIEmpty::CreateDepthTexture( ImageFormat renderTargetFormat, int width, int height,
    const char *pDebugName, bool bTexture )
{
	return INVALID_SHADERAPI_TEXTURE_HANDLE;
}

bool CShaderAPIEmpty::IsTexture( ShaderAPITextureHandle_t textureHandle )
{
	return true;
}

bool CShaderAPIEmpty::IsTextureResident( ShaderAPITextureHandle_t textureHandle )
{
	return false;
}

void CShaderAPIEmpty::TexImage2D( int level, int cubeFaceID, ImageFormat dstFormat, int zOffset, int width, int height,
    ImageFormat srcFormat, bool bSrcIsTiled, void *imageData )
{
}

void CShaderAPIEmpty::TexSubImage2D( int level, int cubeFaceID, int xOffset, int yOffset, int zOffset, int width,
    int height, ImageFormat srcFormat, int srcStride, bool bSrcIsTiled, void *imageData )
{
}

bool CShaderAPIEmpty::TexLock( int level, int cubeFaceID, int xOffset, int yOffset, int width, int height,
    CPixelWriter &writer )
{
	return false;
}

void CShaderAPIEmpty::ReadPixels( int x, int y, int width, int height, unsigned char *data, ImageFormat dstFormat )
{
}

void CShaderAPIEmpty::ReadPixels( Rect_t *pSrcRect, Rect_t *pDstRect, unsigned char *data, ImageFormat dstFormat,
    int nDstStride )
{
}

int CShaderAPIEmpty::SelectionMode( bool selectionMode )
{
	return 0;
}

void CShaderAPIEmpty::GetMaxToRender( IMesh *pMesh, bool bMaxUntilFlush, int *pMaxVerts, int *pMaxIndices )
{
	*pMaxVerts = 32768;
	*pMaxIndices = 32768;
}

void CShaderAPIEmpty::GetFogDistances( float *fStart, float *fEnd, float *fFogZ )
{
	*fStart = *fEnd = *fFogZ = 0.0f;
}

void CShaderAPIEmpty::LockRect( void **pOutBits, int *pOutPitch, ShaderAPITextureHandle_t texHandle, int mipmap,
    int x, int y, int w, int h, bool bWrite, bool bRead )
{
	*pOutBits = nullptr;
	*pOutPitch = 0;
}
