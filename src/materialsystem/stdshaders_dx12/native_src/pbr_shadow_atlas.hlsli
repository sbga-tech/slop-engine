// Space-2 textures of the ABI 7 light table (L4D2_LIGHTING_REDESIGN.md 6.3). The per-view view block, the
// comparison sampler and the record/culling buffers live in pbr_sun_shadow.hlsli and pbr_light_record.hlsli;
// this header only names the two chart pages the light loop and the legacy receivers compare against.
// t0 cached static charts of the runtime lights, t1 per-frame charts of the overlay (top-N) lights.
#ifndef PBR_SHADOW_ATLAS_HLSLI
#define PBR_SHADOW_ATLAS_HLSLI
Texture2D<float4> g_PbrStaticAtlas : register( t0, space2 );
Texture2D<float> g_PbrWorkPage : register( t1, space2 );
#endif
