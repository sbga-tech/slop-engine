// Use the same reference neighborhood filter in split and fused SMAA.
#include "upscale_smaa_reference.hlsli"

float4 FilterSmaaNeighborhood(int2 pixel, Texture2D<float4> color, Texture2D<float4> weights)
{
    float2 uv = (pixel + 0.5) * gMetrics.xy;
    float4 offset;
    SMAANeighborhoodBlendingVS(uv, offset);
    return SMAANeighborhoodBlendingPS(uv, offset, color, weights);
}
