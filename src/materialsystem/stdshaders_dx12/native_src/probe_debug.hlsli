// Matches DebugProbe in highres_lightmaps_dx12.cpp. Only covered pixels need the packed SH payload.
struct DebugProbe
{
    float3 center;
    uint dc;
    uint2 bands[3];
};
StructuredBuffer<DebugProbe> probes : register(t0);
