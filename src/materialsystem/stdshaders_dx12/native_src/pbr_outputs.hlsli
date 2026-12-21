// The colour signature exports only the RTV slots attached by the selected draw profile: scene colour alone (forward
// draws), or scene colour plus the deferred attributes of the main opaque pass (pbr_attributes.hlsli). Slot 6 is
// unbound: the SSR readers reconstruct the environment response from slots 3 and 4, so no handover target exists.
#ifndef PBR_OUTPUTS_HLSLI
#define PBR_OUTPUTS_HLSLI

// The deferred G-buffer profile (pbr_rtv_layouts_dx12.h); a draw with no attributes of its own carries 0x01 or 0x00.
#ifndef PBR_RTV_MASK
#define PBR_RTV_MASK 0xbf
#endif

// Depth-only draws return void rather than using this colour signature.
struct PBR_PSOut
{
	float4 color : SV_Target0;
#if PBR_RTV_MASK & 0x02
#if defined( PBR_MATERIAL_DECAL )
	float4 normal : SV_Target1; // Alpha drives blending; the target itself stores only RG.
#else
	float2 normal : SV_Target1;
#endif
#endif
#if PBR_RTV_MASK & 0x04
	float4 spec : SV_Target2;
#endif
	// Lighting inputs of pbr_deferred_ps51 (pbr_attributes.hlsli). All zero = lit forward.
#if PBR_RTV_MASK & 0x08
	float3 environment : SV_Target3;    // R11G11B10F: prefiltered cube radiance * ENV_MAP_SCALE, no response
#endif
#if PBR_RTV_MASK & 0x10
	float4 reflectionMask : SV_Target4; // Reflection, material flags and independently blended coverage
#endif
#if PBR_RTV_MASK & 0x20
	float4 receiver : SV_Target5;
#endif
#if PBR_RTV_MASK & 0x80
	float4 albedo : SV_Target7;
#endif
};

#endif
