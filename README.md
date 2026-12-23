# Slop Engine

A heavily modified 64-bit fork of the Source Engine built around a native DirectX 12 renderer, a GPU light baker, and raised BSP/entity limits.

## What's under the hood

Rather than wrapping DX9, the renderer runs natively on DirectX 12 (`shaderapidx12`) with Shader Model 6.0 DXIL shaders compiled through our own `ShaderCompiler3` tool. The whole frame stays in linear FP16 HDR until presentation, outputting either scRGB HDR or 10-bit SDR.

- **Rewritten `materialsystem`**: Keeps Source's public interfaces intact, but replaces Valve's internals with a typed producer-to-owner command queue using frame-scoped spans and deferred resource retirement (avoiding synchronous queue drains under caller locks). Unlike Valve's DX9-era design, it exposes first-class compute dispatches, structured/raw GPU buffers, UAV/full-mip render targets, and GPU-argument indirect draws. It also replaces static `mat_picmip` loads with async mip-level texture streaming that loads coarse first and manages finer mips against the DXGI VRAM budget without stalling the queue.
- **Rewritten `studiorender`**: Replaces Valve's legacy mutable draw state with immutable prepared model generations and self-contained draw packets submitted through the material queue. Static props and shadow casters take a direct batched DX12 submission path (`IStudioDrawDX12`) with cached material-variable slots instead of Valve's per-prop state churn, and static props gain optional runtime `meshoptimizer` auto-LOD index ranges that preserve existing vertex buffers and baked prop lighting.
- **Deferred PBR & hybrid lighting**: Opaque geometry writes to a G-buffer and gets lit in a single deferred pass for the sun, local lights, and projected flashlights. Translucents and water stay forward-shaded, with water using dielectric Fresnel, GGX direct glints, and Beer-Lambert fog.
- **Vulkan GPU light baking (`vrad_restir`)**: Replaces legacy VRAD with a Vulkan 1.2 compute baker (hardware ray queries with a compute-BVH fallback). It writes sidecar `.light` files holding high-res HDR lightmaps, adaptive SH probe grids, and runtime light manifests so existing BSPs stay untouched. There's also an in-game light editor with live preview rebakes.
- **Shadows & atmospherics**: Cascaded sun maps, atlased local spot/point shadows with PCF/PCSS, Bend screen-space contact shadows, denoised GTAO, SSR, temporally reprojected sun/spot volumetrics, and GPU-scattered detail grass that bends around players and physics props.
- **Post-processing & upscaling**: Compute bloom/glare/flare, AgX tone mapping, RCAS, tile-based motion blur, depth of field, and support for SMAA T2x, DLSS (SR/RR/FG), FSR, and XeSS (SR/FG) alongside Reflex and XeLL.

## Performance & optimizations

A lot of the work went into keeping Source's old CPU/GPU bottlenecks out of the way on big maps:

- **Tiled + Z-binned light culling**: Local lights are culled into 16×16 screen tiles and depth bins per view without per-frame heap allocations.
- **Software occlusion culling**: Intel Masked Occlusion Culling rasterizes world brushes on the CPU to cull hidden props and studio models in both the main view and shadow passes. The 3D skybox is drawn late behind a far-depth stencil mask so occluded sky pixels aren't shaded.
- **Layered shadow caching**: Shadow charts split static world geometry, certified rigid props, and moving casters. Unchanged charts carry across frames, dynamic overlays restore only their dirty projected footprints instead of full charts, and local atlas pages grow on demand with copy-on-write isolation.
- **Adaptive GPU work & pass fusion**: SSR scales ray budgets by roughness and visible contribution, detail grass is culled and drawn indirectly via compute, and SMAA T2x and post/grading/RCAS passes are fused to save bandwidth.
- **PSO warmup**: Observed graphics pipeline states are captured as portable recipes and warmed on multiple threads during map load (backed by a SQLite DXIL shader cache) to avoid draw-time stutters.

## Docs

- [VRAD ReSTIR](docs/vrad_restir.md)
- [Hammer MCP](docs/hammer_mcp.md)
