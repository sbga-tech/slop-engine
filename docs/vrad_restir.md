# VRAD ReSTIR

VRAD ReSTIR is the Win64 Vulkan-compute light baker for Source BSP files. It is a separate tool from the legacy `vrad` implementation and is invoked through `vrad_restir.exe`. The launcher loads the adjacent `vrad_restir_dll.dll`. It bakes HDR lighting only, in one pass; `-ldr`, `-hdr` and `-both` were removed and are rejected. LDR lumps of the input are left as they are.

There are two outputs:

- **Ordinary** (no `-restir_shadowmaps`): HDR face lightmaps, worldlights, leaf ambient, static/detail prop lighting and the sky scale are written into the BSP (see "BSP output"). This is the path for the stock-engine mods.
- **`-restir_shadowmaps`**: only the high-resolution lightmaps (`.hlight`), the adaptive ambient probes (`.hprobe`) and the runtime-light manifest (`rshd`) are baked, and they go to `<map>.light`. The BSP is not written, whatever its version, so a retail Left 4 Dead 2 map stays byte-identical (see "The .light sidecar" and "Baked and runtime lights").

## Prerequisites

- Visual Studio 2022 and the repository VPC toolchain.
- A Vulkan 1.2-capable loader and GPU. The in-tree SDK subset is under `thirdparty/vulkan_sdk` and supplies the C headers, `vulkan-1.lib`, `glslc.exe`, and `spirv-val.exe`. The Vulkan runtime DLL is supplied by the graphics driver and is not vendored.
- Optional: Intel Open Image Denoise 2.5.1 runtime beside `vrad_restir.exe` or on `PATH`. From `oidn-2.5.1.x64.windows.zip` (`bin\`) copy `OpenImageDenoise.dll`, `OpenImageDenoise_core.dll`, `tbb12.dll`, `tbbbind_2_5.dll` and the device modules you want: `OpenImageDenoise_device_cpu.dll` (always usable) and `OpenImageDenoise_device_cuda.dll` for NVIDIA (`_hip.dll` for AMD, `_sycl.dll` + `sycl9.dll`/`ur_*.dll` for Intel Arc). The C API is declared locally in `restir_denoiser.cpp` and every entry point is resolved at run time, so no OIDN headers or import library are needed to build. Without the DLL the baker reports `denoiser=bilateral-fallback` and uses its built-in edge-aware filter; with it, the summary line shows `denoiser=oidn device=<name>` (RTX 4070 SUPER via CUDA: ~0.8 s for 920k luxels; CPU: ~5 s). OIDN is Apache-2.0 licensed and is not included in this repository (its license text ships beside the DLLs as `OpenImageDenoise_LICENSE.txt`).
- The tool loads its runtime from `game\bin\x64` beside the executable: `filesystem_stdio.dll`, `tier0.dll` and `vstdlib.dll` are the ones this tree builds for the game.

The baker has no CPU path-tracing fallback. If hardware ray queries are unavailable, it selects the GPU compute-BVH backend. CPU execution is permitted only for the optional OIDN denoiser.

## Building

Generate the Win64 projects from `src`:

```bat
devtools\bin\vpc.exe /l4d2 /win64 +vrad_restir +vrad_restir_launcher /mksln vrad_restir.sln
```

The generated projects are `VRAD ReSTIR (DLL)` and `VRAD ReSTIR (Launcher)`. Outputs are placed in `game\bin\x64` as `vrad_restir_dll.dll` and `vrad_restir.exe`; generated SPIR-V is copied to `game\bin\x64\vrad_restir_shaders`.

Regenerate and validate shader variants after changing a `.comp` file or a shared GLSL include:

```bat
utils\vrad_restir\shaders\buildshaders.bat
for %f in (game\bin\x64\vrad_restir_shaders\*.spv) do thirdparty\vulkan_sdk\Bin\spirv-val.exe --target-env vulkan1.2 "%f"
```

`buildshaders.bat` invokes the vendored compiler with `--target-env=vulkan1.2 -O` for both `-DRESTIR_HW_RAYQUERY=1` and `-DRESTIR_HW_RAYQUERY=0` variants.

## Runtime selection

The default backend is `hardware-rt` when the selected Vulkan adapter exposes the required ray-query and acceleration-structure extensions. Otherwise, or when `-restir_force_compute_bvh` is supplied, the backend is `compute-bvh`. Both backends execute the lighting workloads as Vulkan compute passes.

All passes on both backends use one 128-byte push-constant layout (the Vulkan guaranteed minimum), including when transport is paged. Deploy the baker DLL and shader modules together because they share this layout.

The default options are:

| Option | Default | Meaning |
|---|---:|---|
| `-restir_shadowmaps` | off | Bake the runtime-light manifest, `.hlight` and `.hprobe` into `<map>.light`; the BSP is not modified. Implies `-TextureShadows`; `-StaticPropLighting` is ignored. The input needs HDR faces and HDR lighting (every retail L4D2 map has them), or, on a map compiled without HDR, LDR lighting, whose lumps then stand in for the HDR ones. See "The .light sidecar". |
| `-restir_preview` | off | `-restir_shadowmaps` only: a bake without bounce light, for iterating on light classes and shadow charts in minutes. Forces `-restir_maxbounces 0`, 8 iterations, 4 candidates, no denoiser and `-restir_hlight_density 1`, and doubles the probe spacing. A flat ambient term stands in for bounce light (the area-weighted mean irradiance on the lit faces times their mean reflectivity, added to every style-0 plane; logged as `Preview: flat ambient (...)`). The output is an ordinary `.light` whose manifest carries the preview bit. |
| `-restir_runtime_all` | off | `-restir_shadowmaps` only: every point and spot light is a runtime light, whatever its `_shadowmap` key. The reference arm for image comparisons. |
| `-restir_runtime_cutoff F` | `0.03125` | `-restir_shadowmaps` only: a runtime light's window radius is the distance where its peak radiance falls to `F` (manifest units: `_light` / 255 times the falloff), `0.0001..1000`. A smaller value gives larger runtime ranges and less baked remainder. See "Baked and runtime lights". |
| `-restir_lightdir DIR` | input's folder | `-restir_shadowmaps` only: directory that receives `<map>.light`. the L4D2 wrapper passes `game\left4slop2\maps` unless you give the option. |
| `-restir_cubemap_materials NAME[,NAME…]` | all eligible | `-restir_shadowmaps` only: limit automatic cubemap binding to these exact material names. |
| `-restir_cubemap_exclude NAME[,NAME…]` | none | `-restir_shadowmaps` only: leave these exact material names unbound, even if included by `-restir_cubemap_materials`. |
| `-fast`, `-final` | neither | Quality presets, mutually exclusive. `-fast`: 32 iterations, 4 candidates, 256 probe samples, fast denoiser. `-final`: 512 iterations, 16 candidates, 4096 probe samples, high denoiser. Neither limits the bounce depth. Any explicit `-restir_iterations`, `-restir_candidates`, `-restir_ambientgrid_samples` or `-restir_denoiser_quality` overrides the preset regardless of argument order. |
| `-restir_iterations N` | `128` | Transport iterations; `1..65535`. Without `-restir_maxbounces`, bounce light is fed back from the irradiance resolved by earlier iterations, so this also bounds the effective bounce depth; the final estimate is the mean of the iterations after a short burn-in (a quarter of them, at most 8). |
| `-restir_candidates N` | `8` | Hemisphere rays per lightmap sample per iteration, `1..4096`. Area-light direct uses a separate whole-bake budget proportional to candidates times iterations (capped at 8192 plus per-emitter rounding), not a fresh estimate per bounce generation. The sun adds one sample per iteration; point/spot direct is evaluated exactly. |
| `-restir_spatial_radius N` | ignored | Accepted for existing compile configurations. Lighting samples are not reused between luxels. |
| `-restir_maxbounces N` | unlimited | Bounce depth limit, `-1..128`. `0` disables indirect light. `N > 0` splits the iterations into `N + 1` generations (at least one iteration each): generation 0 gathers no bounce, and each later generation starts a fresh mean that bounces off the converged mean of the previous one, published once at its end, so the lightmaps carry exactly `N` bounces. Probes, leaf ambient cubes and prop lighting gather from the finished lightmaps as in VRAD, so they carry `N + 1`. Every generation gets `1/(N + 1)` of the iterations, so the final mean is noisier than an unlimited bake with the same count. `-1` or unset: every iteration bounces off the running mean of the earlier ones and the depth grows with the iterations (wrappers such as `vrad_restir_l4d2.bat` default to `3`; pass `-1` to override). Keep `-restir_bouncescale` at `1` or below when unlimited: above that, reflectivity can exceed 1 and the bounce series does not converge. |
| `-restir_seed N` | `1` | Deterministic sequence seed; `0..2147483647`. Same inputs and seed give byte-identical lighting. |
| `-restir_gpu N` | first discrete GPU | Vulkan adapter index; `0..255`. |
| `-restir_push_constant_limit N` | device limit | Diagnostic cap in bytes (`1..2147483647`): validate the dispatch layout against the lesser of `N` and the device limit. Use `128` with `-restir_vram_budget` to test the paged path at Vulkan's minimum; the cap does not change dispatches or lighting. |
| `-restir_vram_budget MB` | queried budget | Optional per-process heap cap: the baker's own device-local allocations stay at or below it. The safety headroom comes out of the queried budget (128 MiB when the scene runs resident, otherwise the larger of 512 MiB and a tenth of the budget), not out of this cap. The baker keeps geometry/BVH, the compact nearest-sample, exact-direct and previous-irradiance state resident. A scene whose transport state fits runs every iteration on resident GPU buffers with no host round trip. Otherwise it streams contiguous face-aligned sample/luxel/origin/accumulation/output/valid buffers through the 64 MiB staging ring: each iteration processes every page and refreshes previous irradiance from paged accumulation, and reconstruction releases transport pages before the final-lightmap/service phase. Pages never split a face, and a sample reads only its own records plus the resident tables, so paging cannot change the result. `-v` logs resident bytes, page capacity/count and heap peaks. |
| `-restir_denoiser oidn\|none` | `oidn` | Select OIDN (bilateral fallback when the DLL is absent) or disable denoising. |
| `-restir_denoiser_quality fast\|balanced\|high` | `balanced` | OIDN quality setting. |
| `-restir_denoiser_device default\|cpu\|gpu` | `default` | OIDN device preference. |
| `-restir_probe x y z nx ny nz` | off | Diagnostic: after the bake, print the GPU light table and the direct/indirect light arriving at the given world point and normal per style. |
| `-restir_lightmapscale F` | `1.0` | Multiplier on brush-face luxel size, `0.0625..1.0`; `0.5` doubles density per axis. See "Lightmap density" below. |
| `-restir_emissivescale F` | `1.0` | Material-emission multiplier, `0..1000`; `0` disables material emitters without affecting `.rad` texlights. |
| `-restir_skyambientscale F` | `1.0` | Sky ambient multiplier, `0..100`: scales the `light_environment` sky ambient (`_ambientHDR`/`_ambient`, or half the sun when neither is set, times `_AmbientScaleHDR`) before anything is baked, so face lightmaps, `.hlight`, dense probes, static/detail prop lighting, leaf ambient cubes and the runtime light manifest (`rshd`) all receive the same boosted (or dimmed) sky fill. `0` removes sky ambient. The direct sun and the 2D skybox brightness match (`_skyscale_hdr`) are unchanged. Also scales the `-restir_skyibl` environment. |
| `-restir_sunscale F` | `1.0` | Sun multiplier, `0..100`: scales the `light_environment` sun before anything is baked, so face lightmaps, `.hlight`, dense probes, static/detail prop lighting, bounce light and, when it is the runtime sun, its record in the light manifest (`rshd`) all receive the same stronger (or weaker) sun. The runtime sun selection compares the scaled sun. A `light_directional` is not scaled. The sky ambient (including the default of half the authored sun) and the 2D skybox are unchanged, so this brightens sunlit surfaces relative to the sky. The sun's BSP worldlight is still matched by its authored intensity and handed to the runtime as usual. |
| `-restir_skyibl` | off | Image-based sky ambient: the map's HDR skybox (the faces the HDR sky shader draws, `$hdrcompressedtexture` else `$hdrbasetexture`) is composited into a 128x64 equirect and every ray that escapes to the sky takes its radiance from it instead of the uniform `light_environment` colour. See "Sky ambient IBL". A sky without HDR faces warns and keeps the uniform ambient. |
| `-restir_bouncescale F` | `1.0` | Bounce reflectivity multiplier, `0..10`: every lightmapped bounce surface reflects `F` times its reflectivity (the face's `dtexdata` reflectivity, or the per-texel albedo of `-restir_texturealbedo`), so bounce order `n` gains up to `F^n` and indirect light falls off more slowly with depth. Not energy conserving; an artistic fill control like Lightmass `DiffuseBoost`. Face reflectivity is capped at 0.99 by its largest channel (hue kept) and texel albedo at 0.99 per channel, so each bounce still loses energy and the bake converges. Applies to lightmaps, `.hlight`, dense probes, prop lighting and leaf ambient cubes; the OIDN albedo guide sees the boosted reflectivity. |
| `-restir_ambientgrid N` | `28` | Base spacing (`8..512`), doubled in preview. Exact spacing in uniform mode. |
| `-restir_ambientgrid_adaptive 0/1` | `1` | Use adaptive bricks; `0` requests a uniform grid. |
| `-restir_ambientgrid_min N` | `14` | Finest spacing (`8..512`), by default half the base rounded down, at least 8. |
| `-restir_ambientgrid_max N` | `112` | Coarsest spacing: 1, 2, 4 or 8 times the minimum, default largest such value up to 512. |
| `-restir_ambientgrid_error F` | `0.08` | Refinement threshold (`0..1`); lower values request more detail. |
| `-restir_ambientgrid_samples N` | `1024` | Gather directions per probe (`16..65536`; `-fast` 256, `-final` 4096). Probe noise falls with the square root of the count. |
| `-restir_ambientgrid_reach N` | `512` | `-restir_shadowmaps` only: a probe brick exists within this distance of lit world/static-prop geometry, `0..65536`; `0` allocates every brick. |
| `-restir_ambientgrid_budget MB` | `128` | Packed `.hprobe` ceiling in MiB (`1..2047`), not a GPU memory cap. |
| `-restir_notexturealbedo` | albedo on | Disable per-texel bounce albedo. By default bounce light picks up each material's `$basetexture` per texel instead of VRAD's single reflectivity per material: the texture is linearized (2.2) and scaled so its average equals the material's reflectivity, so total bounced energy matches VRAD and only its spatial distribution changes (a dark stripe on a wall bounces less than its light neighbour). Applies to lightmap bounces, leaf ambient cubes and static/detail prop gathers; materials whose base texture cannot be loaded use their reflectivity. `-restir_texturealbedo` is accepted as the explicit default. |
| `-StaticPropLighting` | off | Bake static-prop vertex and texel lighting. |
| `-TextureShadows` | off | Evaluate alpha coverage for shadows. Every static-prop mesh whose material has `$alphatest`/`$translucent` casts its alpha cutout (chain-link fences, foliage); stock VRAD restricts this to models flagged `$casttextureshadows` or listed by `forcetextureshadow`, which this baker accepts and ignores. |
| `-smooth N` | `45` degrees | Phong smoothing threshold. |
| `-lights FILE` | none | Additional `.rad` light file. |

Legacy VRAD switches used by existing compile configurations are accepted and reported as ignored when they do not affect this baker (`-fast` and `-final` are honoured as presets instead). Unknown switches are errors. `-StaticPropPolys` is accepted as a no-op because ReSTIR always uses polygon-precision static-prop geometry.

### Lighting estimator

Every (sample, style) record is estimated on its own; nothing is resampled or shared between luxels or iterations, so the noise that remains is uncorrelated from luxel to luxel.

- Point and spot lights are delta sources. `restir_direct.comp` evaluates every one of them for every sample with one shadow ray, once per bake, as VRAD does. They contribute no noise.
- A directional light that is not the runtime sun (a `light_directional`, L4D2's second directional light with no sky ambient and its own `SunSpreadAngle`, or a `light_environment` sun that lost the runtime sun selection) is baked as VRAD's `ParseLightDirectional` does: `restir_direct.comp` adds its irradiance from the central direction, scaled by the fraction of 30 cone rays (one without a spread) that reach the sky, and it seeds bounce like the other exact lights. `restir_probe_sh.comp` adds the same term to the dense probes as a delta light, which is how models receive it.
- `restir_transport.comp` runs once per iteration. Each hemisphere ray is cosine-distributed and resolves both hemisphere terms, which have disjoint support: sky ambient if it leaves through the sky, otherwise bounce light from the lightmapped face it hits. The ray directions of a sample follow one base-2 (0,2)-sequence across all its iterations under a per-sample digital shift, so they stratify the hemisphere instead of clumping. Open sky on an unoccluded surface is therefore exact.
- The sun (the runtime sun, else the first `light_environment`'s) takes one sample of its cone per iteration (exact when `SunSpreadAngle` is 0). Surface direct seeds bounce feedback and is replayed for the final style/bump planes. A receiver's sample budget is split among its front-hemisphere emitters by estimated power over squared closest bounding-sphere distance. Each eligible emitter gets at least one visit; the power estimate does not cull. Per-emitter triangle-CDF and barycentric sequences and the near-field mixture of area and hemisphere PDFs then estimate the integral independently of the number of bounce generations.
- Brush/disp bounce reads the irradiance already resolved at the hit sample: exact direct plus the running mean of the sampled terms. Static prop triangles have no lightmap: their front sides return cached style-0 direct light at the triangle centroid times material reflectivity. This is one reflected bounce, not a separate multi-bounce prop lightmap. The cache also supplies leaf cubes, point queries and SH probes. Its point, spot and directional lights take one shadow ray each and the sky ambient `-restir_candidates` rays; its material emitters share `-restir_candidates` samples drawn from one distribution over all of them, weighted like a receiver's budget, so a map with millions of prop triangles and hundreds of emitters pays a fixed cost per triangle.

Measured on `c1m1_hotel` (RTX 4070 SUPER, `-both -StaticPropLighting -TextureShadows -final -restir_iterations 128 -restir_shadowmaps -restir_hlight_density 2`, 4.49M luxels, two transport solutions): 356 s without a denoiser, of which 57 s per mode is GPU transport. The earlier reservoir-reuse estimator took 1,799 s for the same command, 780 s per mode in transport. Noise, as the difference between two seeds: median 0.15% per lit luxel, 1.1% at the 90th percentile; a sunlit roof with open sky is exact where the earlier estimator left 29% in blobs about 8 luxels wide. Per-face HDR means against the retail VRAD lighting of the same map (`-hdr -fast`): median ratio 1.07, 63% of faces within 25% (earlier estimator 0.92 and 49%).

Known limit: a luxel in the near field of an emissive mesh with thousands of triangles still shows fireflies, because triangles are chosen by power without regard to distance. On `c1m1_hotel` 99% of the remaining squared noise sits in 0.1% of the luxels, 95% of it on eight faces around (8000, 12900, -970), far outside the playable area and directly under a 22,012-triangle emissive prop.

The remaining noise leaves the denoiser little to do. On the bake above OIDN roughly doubled the error of the largest surfaces (0.23% to 0.49% of RMS brightness) and raised the mismatch at luxels shared by coplanar faces from 2% to 43% at the 99th percentile, because every face is denoised as its own small block. `-restir_denoiser none` is the better choice at these settings.

Measured on `ep2_outland_09` with the earlier reservoir-reuse estimator and not repeated since (RTX 4070 SUPER, 920k luxels, one mode, no prop lighting): `-fast` 9 s, default 14 s, `-final` 34 s. Per-face HDR ratio against VRAD's bake: median 0.99 / 1.01 / 1.01 and 10th percentile 0.71 / 0.83 / 0.88 respectively.

Run it with `.tools\vrad_restir.bat`. The tool reads `game\left4slop2\gameinfo.txt` directly, including its `|appid_550|` mounts, so `vrad_restir.exe -game game\left4slop2 <map>` works too; the wrapper adds the shipping options, resolves bare map names and keeps its own copy of the search paths under `.tmp\vrad_restir\gameinfo`. It mounts the retail L4D2 layers the same way the game does, and runs `game\bin\x64\vrad_restir.exe` in place. A bare map name resolves under `game\left4slop2\maps`, then the retail `update`, `left4dead2_dlc3`..`left4dead2` map folders, then an extracted copy under `.tmp\vrad_restir\maps`; the `.light` is written to `game\left4slop2\maps` unless `-restir_lightdir` says otherwise. `L4D2_ROOT` defaults to the install found by `.tools\vrad_restir_steamapp.ps1` from the registry `SteamPath` and `steamapps\libraryfolders.vdf`; set it to an extracted copy to bake that instead.

Shipped L4D2 BSP v21 maps are accepted directly. The loader decodes v21 lump headers, LZMA payloads (including independently compressed game-lump payloads), 100-byte worldlights, and v8/v9 static-prop records into the ordinary SDK v20 tool representation. Output is written as a standard BSP v20 map: rewritten lighting/worldlights/ambient and ReSTIR data use SDK layouts, and converted static props are emitted as SDK v6 (v8 input) or SDK v10 (v9 input) records. Because those SDK records have no diffuse-modulation field, a v21 bake with static props also writes the `ptnt` game lump (version 1), one RGBA tint entry per prop in `sprp` order. The L4D2 engine adapter consumes `ptnt` on v20 maps and uses the same existing draw hooks as v21; v21 sources keep their original tint path. A v20 source without `ptnt` receives no tint lump.
GPU work is submitted in adaptive, per-stage chunks. Each completed fence wait steers the next chunk toward a roughly 250 ms interval, clamped to the dispatch limit and the resident page's item count, so the compute-BVH backend remains below the Windows TDR threshold on slow GPUs without changing deterministic lighting results. This includes selected-light world-visibility pages; each chunk addresses its page-local service output before readback. Pacifier phases report exact canonicalization, upload, scene/BVH, bake-iteration, denoise, gather, and write work; verbose `-v` additionally prints resident/page heap peaks, page dimensions, and per-submit GPU/queue milliseconds. Bake stage submit/chunk summaries are emitted once after the bake instead of interleaving with the pacifier.

Paging is rebudgeted after source-style resolution compacts the output ranges, so a scene that fits after pruning uses one transport page and runs resident. Cross-page bounce reads use resident sample positions, the resident exact-direct table and a previous-iteration snapshot of the sampled sums refreshed only after every page finishes; a resident page publishes the same snapshot with a GPU copy. Reconstruction preserves the resident BVH for subsequent ambient/static-prop gathers.

Verification of the current estimator on RTX 4070 SUPER, c1m1 density 1 with `-both -StaticPropLighting -TextureShadows -fast -restir_shadowmaps -restir_denoiser none`: a forced-paged `-restir_vram_budget 1180` bake (13 transport pages after style resolution) and the resident bake wrote byte-identical lighting lumps, `.hlight`, `.hprobe` and static-prop VHV members. Two resident bakes with the same seed are byte-identical. The compute-BVH backend matches hardware-rt per face (median ratio 1.000, 1st percentile 0.998).

The following verification predates the current estimator.

Verification on GTX 1050 (2 GB), c1m1 density 1 with `-both -restir_shadowmaps -restir_iterations 2 -restir_candidates 1 -restir_maxbounces 1 -restir_denoiser none`: the unpaged reference completed in 4,523.39 s with one transport page after style resolution; heap-0 peaks were 1,445,454,816 B (LDR) and 1,466,754,016 B (HDR). A forced-paged `-restir_vram_budget 1400` counterpart completed in 3,797.59 s with three pages after style resolution and heap-0 peaks of 1,004,970,944 B (LDR) and 940,166,592 B (HDR). BSP LDR/HDR lighting lumps and the 286,255,488-byte embedded `.hlight` asset were byte-identical (decoded RGBExp32 and hlight pixel max/mean absolute differences 0/0). The complete density-2 `-fast` bake (default fast quality: 32 iterations, 4 candidates, 2 bounces, OIDN fast) also completed on the GTX 1050: wall 13,090.58 s; LDR 6,283.047 s and HDR 6,806.585 s; seven transport pages after style resolution; maximum heap-0 peaks 1,369,162,864 B (LDR) and 1,263,715,808 B (HDR). The validated density-2 assets are `.hlight` 283,490,920 B (LDR) / 566,981,784 B paired, `.hprobe` 105,111,040 B / 210,222,016 B paired, and `rshd` 8,520 B / 16,640 B paired; both modes were written successfully.

```bat
.tools\vrad_restir.bat -fast c1m1_hotel
```

A bare map name resolves under `game\left4slop2\maps` first, then under the retail `update`, `left4dead2_dlc3`..`left4dead2` map folders; the `.light` is written to `game\left4slop2\maps` (or the `-restir_lightdir` you give), never beside a retail BSP.

The wrapper always passes `-restir_shadowmaps` and adds its defaults for every option not given: `-final -restir_iterations 1024 -restir_candidates 32 -restir_skyibl -restir_maxbounces 8 -restir_hlight_density 2 -restir_ambientgrid 28` (`-fast` replaces `-final` and the iteration and candidate counts); it prints the final list as `Options: ...`. It passes no light scale: the sun, the sky ambient and the bounce reflectivity are the map's own unless `-restir_sunscale`, `-restir_skyambientscale` or `-restir_bouncescale` is given. With `-restir_preview` it leaves out the quality defaults (`-final`, iterations, candidates, bounces, density), which the tool fixes itself: `.tools\vrad_restir.bat -restir_preview c5m4_quarter`. `.tools\vrad_restir_addons.bat [options] [addon.vpk ...]` bakes every map of add-on VPKs (default: all of `game\left4slop2\addons`) through the wrapper, with the VPK's maps, materials and models extracted under `.tmp\vrad_restir\addons`, and retries a probe grid over budget with wider spacing.

If OIDN DLLs are present beside `game\bin\x64\vrad_restir.exe` the bake summary reports `denoiser=oidn device=...`; otherwise it reports the bilateral fallback.


Running the executable directly from `game\bin\x64`:

```bat
vrad_restir.exe -StaticPropLighting -TextureShadows -game <path to gameinfo dir> <path>\ep2_outland_09.bsp
```

`|appid_NNN|` search paths in `gameinfo.txt` resolve to the Steam install of that app. `tier0.dll`, `vstdlib.dll` and `filesystem_stdio.dll` must be beside the executable or on `PATH`.

### Lighting a new map

`-restir_shadowmaps` binds to the lighting in the BSP, so a map fresh from `vbsp` and `vvis` takes two runs. Stock `vrad` is not needed. Hammer's Run Map does the same:

```bat
vrad_restir.exe -fast -game <mod> <map>
vrad_restir.exe -restir_shadowmaps -final -restir_skyibl -restir_maxbounces 8 -restir_hlight_density 2 -restir_lightdir <mod>\maps -game <mod> <map>
```

`game/bin/left4slop2.fgd` gives the lights their `_shadowmap` and `_volumetric` keys in Hammer (see "Baked and runtime lights"). Add it to the game configuration after `left4dead2.fgd`; it includes `pbr_cubemaps.fgd`.

## The .light sidecar

`-restir_shadowmaps` writes `<map>.light` and nothing else. By default this BSP v20 container has three non-empty lumps: `LUMP_MAP_FLAGS` (`LVLFLAGS_RUNTIME_SHADOWMAP_DIRECT_HDR`), `LUMP_GAME_LUMP` holding only the `rshd` v7 manifest, and `LUMP_PAKFILE` holding `maps/<map>.hlight` and `maps/<map>.hprobe` (Zstandard, ZIP method 93). The file is written to `<map>.light.restir.tmp` and renamed over the previous one, so a failed bake leaves the old file. The bake log ends with `Hlight: wrote <path> (...)`.
The baker compresses lightmaps and probes losslessly by default. Use an updated engine and DX12 renderer for new
bakes. Stored and Source-LZMA lighting members remain readable without rebaking. Compression reduces disk space,
not GPU residency. `buildcubemaps` preserves both compressed frames without decoding or recompressing them.
For the Python contract tests, use Python 3.14+ or install `zstandard` on earlier versions.

The `.light` pak may also contain an optional stored (uncompressed) `maps/<map>.hspot` member (HSPT version 1, `public/hspot_bsp.h`): the bake-time pairing of fake spotlight beams with volumetric `light_spot`s, described under "Fake spotlight beams" below. It is independent of the `rshd` manifest; a `.light` without it keeps every stock beam. `buildcubemaps` copies every non-cubemap member byte for byte, so the member survives cubemap repacks.

The in-game `light_editor` saves changed properties to `maps/<map>_light_overrides.txt`. **Create point**, **Create spot** and **Create directional** add complete light records after the original BSP entity numbers. These are lighting-only additions, not gameplay entities. `vrad_restir` reads the file automatically before collecting lights. It checks the original entity lump checksum, IDs and classes. Numbered gameplay entity overrides do not renumber these lights.

An enhanced bake stores a snapshot as `maps/<map>.ledit` in the `.light` pak. Normal play uses this snapshot, not the editable text file. Edited cookie spots use projected textures for runtime direct lighting; their indirect bounce uses the untextured cone. As with other maps, one directional light owns the sun shadows. Removing the text file and rebaking restores the BSP lights.

Lights disabled in the editor are excluded from both the bake and the runtime light list, including cookie projectors. Their original map entities are left intact. Save and rebake after re-enabling a light to restore its contribution.

The editor's **Bake preview** uses the active game's mounted directories and VPKs directly, including addon maps. It neither extracts the map nor generates a tool `gameinfo.txt`. It uses `-fast` (32 iterations, four candidates and fast denoising) with two GI bounces, density 1, 64-unit probe spacing and 32 probe samples. This is not `-restir_preview`, which substitutes flat ambient light for GI. The output is `maps/<map>.preview.light`. A successful bake refreshes the lightmaps, probes and runtime lights in the running solo map without restarting gameplay. Leaving the editor keeps that lighting until the map ends. The normal `<map>.light` is not replaced.

In `-restir_editor` mode the baker interleaves flushed progress records with normal stdout diagnostics. Each starts with ASCII RS (`0x1e`), then `VRAD1 NN stage` and a newline (LF or CRLF). For example, `\x1eVRAD1 55 reconstruct\n` starts lightmap reconstruction. `NN` is a two-digit, monotonically increasing estimate weighted by stage, not elapsed time. Stages are `load`, `props`, `geometry`, `lights`, `samples`, `sky`, `textures`, `bvh`, `gi`, `reconstruct`, `denoise`, `probes`, `filter`, `encode`, `write` and `ready`. `99 ready` means the file is written. The editor still checks the process exit code and validates the preview before showing 100%.

All of it is HDR: one mode, `(LUMP_FACES_HDR, LUMP_LIGHTING_HDR)`, in the manifest, `.hlight` (v7) and `.hprobe` (v6).
The identities bind to the map's twelve geometry lumps, HDR faces, HDR lighting and HDR worldlights (including the
100-byte records of BSP 21). The bake leaves the BSP, leaf ambient, VHVs, detail lighting and entities alone.
The runtime needs a v7 manifest and `.hlight`; probe versions 4, 5 and 6 are supported.

A map compiled without HDR lighting (no HDR faces, no HDR lighting, but LDR lighting) still takes a `.light`: its LDR faces, lighting, worldlights and leaf ambient stand in for the HDR lumps (`kShadowMapLdrStandIns`, `public/shadowmap_bsp.h`). The bake binds the `.light` to them, the engine's map loader (`CMapLoadHelper::Init`, `engine/modelloader.cpp`) loads them in the HDR lumps' place for such a map that has a `.light` (the file, its CRC and the public reads keep the original bytes), and `ShadowMap_ReadBspDirectory` reports them there for the client and server checks, so the engine runs the map as an HDR map lit by those same bytes.

The `.hlight` stores the flat plane and three directional irradiance planes per style for every lit face. The baker computes those planes in the usual texture-axis bump basis around the sampled brush or displacement normal, regardless of the material's `$bumpmap`. Base/sun texels and faces the BSP already lit with bump planes use RGBA16F; the directional planes of the other faces use separate R11G11B10F pages (half the bytes per texel, with no unused alpha). The alpha of the style-0 flat plane is the baked sun visibility. The file ends with its last page: it carries nothing per light.

On the SDK64 game, `buildcubemaps` keeps the normal capture and VTEX steps, but on a map with a valid loose `.light` it saves the generated sample VTFs (`cX_Y_Z.hdr.vtf` in HDR) and the skybox-derived `cubemapdefault.vtf` to that sidecar. Packing replaces the `.light` atomically and leaves its lighting lumps and compressed `.hlight`/`.hprobe` members intact. On map load, those cubemap VTFs override the corresponding BSP pak entries; missing VTFs still resolve normally. BSP 19/20 maps without a valid sidecar use the stock packer. Retail BSP 21 maps without a valid sidecar refuse the command instead of writing the BSP. A new ReSTIR bake replaces the sidecar; run `buildcubemaps` after the bake if you want to regenerate its cubemaps.

Models take baked light from the probes and runtime lights from their records, so the engine must not light them a second time from the map's worldlights. The manifest therefore lists, after the runtime-light records, the indices of the map's HDR worldlights the runtime drops: every point and spot light, baked ones included, and the runtime sun, whichever directional light was chosen (matched by style, origin, normal and intensity, so the baked directional light or a sky fill such as c1m2_streets' is never mistaken for it and stays with the engine; the log prints `Hlight: N of M BSP worldlights dropped from the engine's lump at load`). While a map with a valid `.light` loads, the DX12 renderer's lump hook removes those records from the loaded worldlights and clears `LVLFLAGS_BAKED_STATIC_PROP_LIGHTING_*` in the loaded map flags. The file on disk is never changed.

### Automatic world cubemap binding

Sidecar bakes bind every eligible world face without an authored cubemap by default. Only opaque world faces using
`LightmappedGeneric` or `WorldVertexTransition` are candidates; props, sky and translucent/special-purpose surfaces are unchanged.
Any authored `$envmap` in the VMT/patch chain, even an empty or disabled value, is left alone. Each face chooses the closest
authored sample in front of its winding center, or the closest sample anywhere if none is in front. Ties keep the lower
sample index. A map with no authored samples or no eligible faces gets an ordinary `.light`. In-BSP bakes do not bind cubemaps.

Both material lists take exact BSP names relative to `materials/`, without `.vmt`, as one comma-separated argument.
Exclusions take precedence. Each bound (texinfo, sample) pair appends one texinfo, so the loaded texinfo table may grow
past the BSP's 24576 up to the engine's in-memory limit of 32768 (`MAX_MAP_TEXINFO_RUNTIME`); texdata and the texture
string tables keep the BSP limits. If the automatic bindings exceed these limits, the bake fails without
replacing the previous sidecar; narrow the set with one of these lists.

The sidecar appends texture table entries and emits replacement face lumps changing only `texinfo` indices, plus stored `materials/maps/<map>/restir_cube_<texdata>_<sample>.vmt` patches that include the original VMTs. The `cubo` v1 game lump binds the replacement lumps to the original BSP lump sizes and CRCs. `rshd`, `.hlight`, and `.hprobe` still identify the original geometry and lighting. Different LDR and HDR face arrays are matched independently; an LDR-only map uses its loaded LDR stand-in for the HDR replacement.

For an integration check, set `BSP` to a lit L4D2 map with authored `env_cubemap` samples. From the repo root:

```bat
certutil -hashfile "%BSP%" SHA256
.tools\vrad_restir.bat -fast "%BSP%"
certutil -hashfile "%BSP%" SHA256
```

Expect unchanged BSP hashes and a nonzero `Hlight: cubemaps bound ...` count. Existing cubemap images are used as-is;
run `buildcubemaps` in the SDK64 game and reload the map to refresh them. That command changes only the sidecar's
terminal pak, preserving the bindings and lighting. The bake itself produces no new samples or images.

### Fake spotlight beams

Retail maps fake light shafts with `point_spotlight` and `beam_spotlight` sprite beams beside a real `light_spot`. With `-restir_shadowmaps` the bake decides which beams the DX12 runtime replaces by that light's volumetrics (stage `pairing fake spotlight beams`, after the high-resolution capture):

- The editor lists `point_spotlight` and `beam_spotlight` separately from real lights. Disabling a beam excludes it from automatic pairing and hides the beam in the baked snapshot. It does not turn off an independently enabled volumetric light or alter the map's on/off logic.
- Candidate lights are the runtime `light_spot`s without an explicit `_volumetric 0` (an explicit `_volumetric 1` is volumetric at runtime regardless of beams).
- Each beam's extent is its `SpotlightLength`, cut where a trace along its axis enters solid geometry (the first 8 units are skipped to leave the lamp housing). Lights within 64 units plus the beam width whose cone, widened by the beam's half-spread plus 10 degrees, faces the beam's axis are scored.
- Before tracing their overlap, a candidate's emitter must be within 8 Source units of the beam start, and its axis within 20 degrees of the beam axis. The volume keeps the real light's position and cone, so an overlapping but visibly offset light should not replace a stock beam.
- A `beam_spotlight` that rotates (a nonzero `maxspeed` with spawnflag 4, or a `Start` input sent to its name by an entity output) never holds its authored axis and is skipped. Toggled or parented beams and switchable lights need no rule: the runtime pairs a beam only while it is live at its authored pose and suppresses it only while the light's volume actually draws, so a beam switched off loses its volume and a light switched off keeps its beam. Beam and light colours must agree (RGB cosine of `rendercolor` and `_light` at least 0.9).
- The score is the fraction of 40 samples spread through the beam volume (8 along the axis, 5 across at 0.35 of the width) that lie inside the light's outer cone and reach (fade/cap distance, radius, or attenuation above 2% of its 32-unit value) and have an unoccluded shadow ray from the light. The best-scoring light at or above 0.5 wins; several beams can share one light.

The log prints `Hspot: N beams, M paired; rejected: ...` per reason, and the emitter offset and axis angle for each best or offset-rejected candidate. Each paired beam is stored with its class, light (index into the manifest's light list) and authored origin and axis. At runtime a beam is replaced only while it is live and at that pose (start within 1 unit, axis within 2 degrees) and its light's volume is actually drawn; otherwise the stock beam draws.

### Light fixtures

No-shadow static props (`disableshadows`, `STATIC_PROP_NO_SHADOW`) are not in the ray scene, but a lamp housing still hides the wall behind it from its own emitter. A point or spot light whose origin lies inside such a prop's world bounds, grown by 8 units, is housed by it (`CReSTIRStaticPropMgr::ResolveLightFixtures`); props over 64 units on any axis never count. Receivers inside the housing box get no baked light from that light: GPU direct light is zero at the shaded point and at a probe (`RESTIR_LIGHT_FIXTURE`, box packed in `ReSTIRGpuLight::fixture`). Every other light and every receiver outside the box is unchanged. The log prints `N point/spot lights housed by no-shadow static props`. c8m1's rooftop door lamp (`cs_office/Light_security.mdl`) baked a 1.5-intensity column into the brick face behind its housing; the DX12 runtime applies the same housing rule to its shadow casters (`ShadowCasterHousesLight`).

## BSP output

Without `-restir_shadowmaps` the result remains an ordinary Source BSP. The HDR face lightmaps, face style/offset arrays, worldlights, per-leaf ambient index/lighting lumps, static-prop pak entries (`sp_hdr_N.vhv`), and HDR detail-prop game lump are written using the existing Source contracts; LDR lumps of the input are unchanged. Output is staged as `<map>.bsp.restir.tmp` and validated before the original BSP is replaced. An input that carries an `rshd` game lump or selected-direct level flags from an older vrad_restir is rejected: bake from the original BSP.

Invalid luxels follow VRAD's defaults: a face with no samples at all is written as `(255,0,0)`; a brush luxel that no sample cell reaches is reconstructed from the surrounding samples with VRAD's bounce-radial kernel and excluded from the face average; a luxel nothing reaches is black (`bRed2Black`). Displacement luxels without coverage are black.

A face gets at most `MAXLIGHTMAPS` = 4 styles, including style 0 (VRAD's switchable-light rule). The scene build tests PVS, radius, hard fade, spot cone and cosine; faces with more candidate styles than slots are resolved after upload with GPU shadow rays. An ordinary bake that still overflows warns and retains the first four styles, as VRAD does. A `-restir_shadowmaps` bake keeps the face's authored BSP styles as its first slots (the BSP is not rewritten, so they stay the renderer's domain) and gives the remaining slots to the styles of the lights that reach it; a style without a slot is dropped there and counted: `Shadowmaps: light styles without a face slot: F faces, P dropped (face, style) pairs (R runtime remainders, B with baked lights)`.

### Baked and runtime lights (`.hlight` v7 / `.hprobe` v5 / `rshd` v7)

Every light is either baked or runtime, decided at bake time by the entity's `_shadowmap` key and its light style (`L4D2_LIGHTING_REDESIGN.md` 4.1):

| Class | Lights | Lightmap and probes hold |
|---|---|---|
| Sun | the one directional light chosen as the runtime sun (below): the first `light_environment`'s sun or a `light_directional`, unless `_shadowmap 0` | nothing of its direct term; its bounce; the baked sun visibility (alpha of the style-0 flat plane) |
| Runtime, shadowed | `light_spot` unless `_shadowmap 0`; `light` with `_shadowmap 1` | its bounce; its direct term beyond the runtime window |
| Runtime, unshadowed | `light` or `light_spot` with `_shadowmap 2`; a `light` or `light_spot` with a non-zero light style that the rows above do not select | the same; the manifest record has no `SHADOWMAP_LIGHT_CASTS_SHADOWS` flag |
| Baked | every other light (the directional lights not chosen as the sun included), and any light with a negative attenuation term | all of its direct term and bounce |

The probes hold style 0 only, so a styled light can reach models only at runtime: that is why a flickering or switched light is never baked by its key (`_shadowmap 0` on it selects the unshadowed kind, `_shadowmap 1` the shadowed one). Only its bounce, and its direct term beyond the window, stay in its style plane of the lightmap.

**Runtime sun.** The runtime sun is the directional light that lights the map most visibly. The candidates are the first `light_environment`'s sun and every `light_directional`, each unless `_shadowmap 0` (`_shadowmap 2` is invalid on them). A candidate's score is its unshadowed direct irradiance on the lit world faces (brush and displacement faces of the world that take a lightmap, sky excluded), as a mean over their area: the Rec.709 luminance of its intensity (VRAD units, `-restir_sunscale` included for the `light_environment`) times the area-weighted mean of `max(n . l, 0)`, `l` pointing towards the light. Brightness alone does not decide: a bright light at a grazing pitch lights little. The highest score wins; a tie goes to the `light_environment`, then to the lower entity index. Every other candidate is baked (see "Lighting estimator") and keeps its BSP worldlight in the engine; the winner is left out of the lightmap's direct term, its worldlight is dropped at load, and its own authored `SunSpreadAngle` sizes the runtime penumbra and the baked sun visibility. A map without candidates has no runtime sun. The log prints one `Shadowmaps: sun candidate <class> (entity E): visible direct S (intensity I, lit cosine C)` line per candidate and `Shadowmaps: runtime sun is the <class> (entity E)`.

Examples: on `c2m1_highway` the `light_directional` (`_light 106 160 193 30`, pitch -70) scores 6.91 (intensity 9.79, lit cosine 0.71) against the `light_environment`'s 0.22 (`220 170 114 2`, pitch -15: 0.92, 0.24), so its blue moonlight is the runtime sun and the warm grazing sun is baked. On `c5m1_waterfront` the `light_environment` (`209 154 109 1000`, pitch -12) scores 81.09 (384.2, 0.21) against the `light_directional`'s 21.09 (`202 214 227 75`, pitch -45: 50.2, 0.42) and stays the runtime sun.

`-restir_runtime_all` makes every point and spot light runtime (`_shadowmap 2` still selects the unshadowed kind). A selected light that is at or below `-restir_runtime_cutoff` everywhere has no runtime range, so it is baked whole whatever its key or `-restir_runtime_all` says; lower the cutoff to make it runtime. The log prints `Shadowmaps: runtime lights=N (sun S, shadowed A, unshadowed B), baked point/spot lights=C (D of them selected but below the cutoff), runtime cutoff F`.

**Window.** A runtime point or spot light is computed at runtime only inside its `cullRadius`: the smallest distance at which its peak radiance (along a spot's axis, in the manifest's units) is at or below `-restir_runtime_cutoff`, bisected over the light's real falloff (`ReSTIR_BakedLocalRadiance`, the function the runtime evaluates) and never above its `radius`, its fade end or the world's diagonal. The runtime multiplies the light by `ShadowMap_RuntimeWindow( d, cullRadius ) = saturate( 1 - ( d / cullRadius )^4 )^2` (`public/shadowmap_bsp.h`; HLSL `PBR_LightWindow`), which is exactly zero at the radius. The bake adds the rest, `radiance * ( 1 - window )`, as ordinary static direct light with its shadow ray, in the lightmap basis and the light's style plane (`BakedDirectShare` in `shaders/restir_lights.glsl`, used by `restir_direct.comp`), so the diffuse sum of runtime and baked light is the whole light everywhere. Bounce light always reads the full transport, whatever the class.

**Probes.** Besides the lightmap gather, material emitters and surface worldlights, every probe adds the direct term of the style-0 point and spot lights as delta lights, one shadow ray each (`restir_probe_sh.comp`): a baked light whole, a runtime light by the share its window leaves out. Probes hold style 0 only, so a baked light with a light style reaches models through neither the probes nor the engine; make such a light runtime if models must see it.

**Nothing per light is stored.** The `.hlight` has no visibility set (`visibilitySetCount` and `visibilitySetsOffset` are zero), no face carries `kFaceHasBakedLocalDirect`, and static props have no baked data in the `.light`: they take baked light from the probes and runtime lights like any model. The manifest lists the runtime lights only (the sun first), as 128-byte `ShadowMapLightDiskV7` records with `cullRadius` and `flags`; a light that is not listed is baked. `ManifestDisk::reserved` is `hlight::kManifestPreview` for a `-restir_preview` bake.

Baked sun visibility traces 32 rays over the sun cone: the runtime sun's authored `SunSpreadAngle`, but never less than the runtime's minimum PCSS radius (0.27 degrees, the `r_shadowmap_sun_angle` default), because the baked value caps that runtime sun. A brush receiver origin is the luxel grid point when it lies strictly inside its face, otherwise the nearest in-face sample cell balance point, pushed one unit along the face normal. The manifest keeps the authored radius.

Rebuild **all** HW/SW SPIR-V modules after a change to the shared bindings or to `ReSTIRGpuLight` (144 bytes).

### Adaptive ambient probes (`.hprobe`)

`-restir_shadowmaps` also writes `maps/<name>.hprobe` beside the `.hlight` in the `.light` pak: a sparse
axis-aligned grid of SH L2 diffuse irradiance probes (`public/hprobe_bsp.h`, v6, one HDR grid) for the DX12 PBR model
shaders. The native leaf ambient lumps and every old shader are unchanged. A probe holds the same quantity
as a leaf ambient cube, `E/pi` in the engine's linear cube units (a uniform environment gives its cube side), with a
directional basis. It folds in the full-source lightmap gather over `-restir_ambientgrid_samples` uniform sphere directions
(`restir_probe_sh.comp`, the miss policy of `restir_gather_ambient.comp`), material emitters (the 16-sample scheme of
`PointDirectLight`), the map's `DWL_FLAGS_INAMBIENTCUBE` surface worldlights and the direct light of the style-0 point
and spot lights (baked lights whole, runtime lights beyond their window; see "Baked and runtime lights").

The baker covers lit geometry at the coarsest spacing, excluding bricks outside the open BSP leaf bounds.
It tests the center of each cell against the light predicted from visible corners. A large light difference across
a blocked grid edge also requests finer sampling, so thin walls and roofs count even if no test point hits them.
Directional RGB error, missing coverage and changes in validity also prioritize subdivision. Shared samples are
traced once per level. The budget reserves
space for each referenced sample (even before invalid probes are dropped); a root grid that cannot fit fails before
GPU work. Otherwise refinement stops at the requested error, finest spacing or budget. The log reports leaf counts
by spacing and the packed byte count. Increase `-restir_ambientgrid` or the budget if the root grid cannot fit.

After refinement, the baker merges empty-air bricks back into coarser probes for airborne models. It protects
non-sky world geometry and static props with a 16-unit margin and 96 units above their bounds, so streets,
roofs and balconies keep detail for standing characters. These savings are not spent on more subdivisions.

The v6 file stores a 504-byte leaf per brick and a dictionary of 40-byte SH-L2 samples. Each sample records the
nearest blocker in 24 sectors (eight octants × three dominant axes). The baker clips shadow triangles to each
sector and rounds clearance down to fifteenths of a cell. Alpha cutouts conservatively block their whole triangle.
Fine border probes borrow only from coarse neighbors with a clear line of sight; otherwise they retain their own
lighting. Existing v4 and v5 grids load with axial visibility. Rebake to prevent diagonal leaks through thin props.
The GPU atlas includes duplicated borders, validity and padding. Streaming prioritizes visible boxes in the camera PVS.

Probes inside solid, inside an opaque leaf brush, on a
solid BSP boundary, or whose axis rays of one spacing start inside geometry or reach a displacement back face are
invalid. On an exact split the BSP point walk can choose the open leaf even though the gather ray's minimum distance
steps past the boundary into the solid. Test both sides with small axial offsets before projecting SH, so such a point
can only receive light by the visibility-gated dilation below. Existing sidecars with this leak must be rebaked.
Dilation runs for two neighbour-mean passes,
but only across a source's certified full-spacing free segment. The same restriction applies to the second pass.
An embedded probe with no admissible neighbour remains invalid. A probe whose
irradiance undershoots zero by more than 2% of its peak is windowed (`l = 1` over `1 + 4λ`, `l = 2` over `1 + 36λ`) with the
smallest `λ` that brings it back within that bound. The bake
prints `Hlight: ambient probe grid: N bricks (...)` and fails with `ambient probe encoding/addressing self-check failed` if
decoded strided probes disagree with the float coefficients.

The `.hprobe` header carries the CRC32 of the exact `.hlight` it was baked with and the mode's face/lighting
identity, so a stale or foreign grid is rejected. Runtime v3 and older files are rejected; rebake with `-restir_shadowmaps`.

`tests/hprobe_contract_test.py <file.light>` checks v4, v5 and v6 grids against their paired lightmap CRC and mode
identity, requires at least one brick and spot-checks stored texels.
`tests/hlight_contract_test.py <bsp> --light <file> [--before <copy of the input>] ...` checks the v7 manifest (runtime-light
records, window radii, the removed-worldlight list) and the `.hlight` (no visibility set, no trailing bytes) against the map BSP;
`--require-preview`, `--require-sun` and `--require-unshadowed` assert the bake's flavour, and `--diagnostics` compares the pages
with the dense receiver radiance of `-restir_shadowmap_diagnostics`.

## Emissive materials

Every `UnlitGeneric` material emits light. Other shaders emit when `$selfillum` is enabled, using base-texture alpha or `$selfillummask` as the emission mask; without a separate mask, the VTF must advertise an alpha channel. Emission uses the `$basetexture` colour per texel, linearized with gamma 2.2, rather than a material-average colour. Tool materials and render-target base textures are excluded.

`UnlitGeneric` emission honours `$color`, `$color2`, `$hdrcolorscale` in HDR, `$alphatest` coverage and non-additive `$translucent` alpha. Self-illumination uses linear `$selfillumtint` and the mask's stored RGB values without gamma conversion; it ignores `$translucent`, `$alphatest` and `$hdrcolorscale`, matching the shader's self-illumination path. `$nocull` makes either type emit from both sides.

A displayed linear colour D emits D*255/pi radiance per unit area in VRAD light units, multiplied by `-restir_emissivescale`. Material emitters cover world faces, displacements and static props, including no-shadow props, with the prop's skin applied. Brush entities only contribute inferred material emission if opted into static bake geometry with `vrad_brush_cast_shadows` and not initially disabled: a switchable or game-mode-only effect should not leave a permanent pool of light. Authored `.rad` sources are unchanged. Material emitters are not exported to `LUMP_WORLDLIGHTS`; their light is baked into face lightmaps, prop lighting and ambient gathers.
Malformed or unreadable VMTs are warned about and treated as non-emissive materials while retaining the BSP's default reflectivity and coverage behavior; one bad add-on material does not abort a scene build. Static-prop VTX strips that are not triangle lists are skipped like stock VRAD rather than failing the whole bake. Missing or invalid MDL/VTX/VVD files are reported by model name (the first few names are listed when the aggregate static-prop warning is emitted), and instances using those models are skipped.


## Lightmap density

VBSP fixes lightmap density per brush side (`lightmapscale`, default 16 units per luxel) and splits faces so no brush lightmap exceeds 32 luxels; the engine and VRAD rely on that invariant. `-restir_lightmapscale F` (F < 1) raises the density of an already compiled BSP: every texinfo used by a lit brush face has its luxel vectors scaled by 1/F, face extents are recomputed, and faces that now exceed 32 luxels are split exactly like VBSP's `SubdivideFace` (`utils/vbsp/faces.cpp:1167`). New vertices and edges are welded with VBSP's tolerances, shared split edges are emitted as reversed surfedges, and every face-indexed lump is remapped (models, nodes, leaf faces, face ids, macro texture info, displacement parent faces, overlays, vertex normals). Split faces drop their T-junction primitives; the split edge is exact on both sides. Displacements keep their original density (their sample grid is baked into separate lumps).

Limits: `LUMP_LIGHTING` is capped at 64 MB per mode (`MAX_MAP_LIGHTING`); the stage estimates the light data size from the new extents and refuses scales that would exceed it, printing the shortfall. Overlays cannot reference more than 64 faces and are truncated with a warning when a split pushes them over. The applied scale is recorded as `_restir_lightmapscale` on worldspawn so a later pass (including the launcher's second `-both` pass) does not densify twice; coarsening an already densified BSP is refused — recompile with VBSP instead.

## Sky ambient match

An ordinary (in-BSP) bake also stores the factor that gives the map's 2D skybox the brightness of its `light_environment` ambient, as the worldspawn key `_skyscale_hdr` (e.g. `"_skyscale_hdr" "0.911622"`). The DX12 client's `r_sky_ambientmatch` applies it (see `materialsystem/stdshaders_dx12/README.md`); no other tool reads the key. `restir_sky_ambient.cpp` writes it just before the BSP is staged (`UnparseEntities`), replaces an earlier value and removes a stale key when the sky cannot be matched. A `-restir_shadowmaps` bake does not touch the entity lump, so a map lit by a `.light` has no sky scale and `r_sky_ambientmatch` leaves its sky alone. Earlier bakes also wrote `_skyscale_ldr`; the numbers below were measured then.

**Definition.** The ambient is the scene's `emit_skyambient` intensity (the stock rules the scene builder already applies: `_ambientHDR` in HDR when valid, else `_ambient`, else half the sun; HDR multiplies `_AmbientScaleHDR`; first `light_environment` only; `-lightscale` included) divided by 255, i.e. the engine's linear units — the same value `restir_lightmap.glsl` returns for a ray that escapes to the sky — reduced to Rec.709 luminance. VRAD weights its sky ambient by cosine (`GatherSampleAmbientSkySSE`), so an unoccluded up-facing surface receives exactly that value. The sky it stands for is the uniform dome of the same cosine-weighted integral, so the sky luminance is the cosine-weighted mean over the upper hemisphere, `1/pi * integral(z > 0) Y(sky(w)) * w.z dw` with `Y` the luminance of the colour the sky shader writes, and the stored factor is `ambient / sky`. A single scalar, so the hue is untouched; no clamp is applied.

`-restir_skyambientscale` is divided back out of the ambient here: the boost lifts the baked fill light, and the visible skybox keeps the brightness of the map's own `light_environment` ambient.

**Sampling.** The sky is evaluated the way the engine draws it, on a 1024x1024 grid per face (the down face never reaches `z > 0`): `engine/gl_warp.cpp` face layout (`st_to_vec`, `skytexorder`, the 1/512 texcoord clamp and the `t` flip), the face VMT's `$basetexturetransform` (a stock side face is `scale 1 2`, which maps the upper half of the face onto the texture and clamps the rest), the texture's clamp/wrap flags and the sky shader's decoding of `skybox/<skyname>{rt,lf,bk,ft,up,dn}` for the mode: `Sky` shader LDR = `$basetexture` (sRGB) * `$color`; HDR = `$hdrcompressedtexture` (RGBS: rgb * a, linear) * 8 * `$color`, else `$hdrbasetexture` (sRGB) * `$color`. In game, the model reproduced the centre of LDR screenshots of the real sky within 2% for the `ft` view and two `up` views and within 7% for `rt` (face orientation, `t` flip, transform and clamp); the `bk` and `lf` views were partly covered by world geometry and were not used.

**Not matched (a Warning, no key, the bake continues).** `UnlitGeneric` skies (the stock non-`_hdr` skybox VMTs): that shader applies `$color` through `GammaToLinear`, a 256-entry table that returns 1 from 0.95 up, so it cannot carry an exact scale. Also patch VMTs, `$hdrcompressedtexture0` skies (the DX12 shader draws them as a constant), 16-bit/float sky textures, a map without `light_environment`/`skyname`, and a zero ambient or sky luminance (`Msg`, no key). Warnings read `Sky ambient match (hdr): materials/skybox/<name>rt.vmt: <reason>; no _skyscale_hdr written`.

Each baked mode logs `VRAD ReSTIR: sky ambient match (ldr): ambient luminance A, sky luminance S, _skyscale_ldr F`. `d1_trainstation_02` (`skyname sky_day01_01_hdr`, `_ambient 190 201 220 100`): ambient luminance 0.23026 in both modes; sky luminance 0.24910 (LDR) / 0.25259 (HDR); factors 0.924396 / 0.911622. For comparison, a plain texel mean over the six face textures would give 0.640 / 0.631, the solid-angle mean of the upper hemisphere 0.757 / 0.747: the cosine weighting is what ties the factor to the lightmap's ambient. A `-both -fast` bake of a copy with `_ambient 190 201 220 255` gives 2.35721 / 2.32464, and LDR screenshots (`mat_hdr_level` is enforced to >= 2 by the DX12 renderer, so LDR runs on LDR-only maps; HDR lumps zeroed in the copy) measure on/off 2.358 in sRGB-decoded linear luminance.

`UnloadSelectedBSP` frees the parsed entities with the BSP; `ParseEntities` pushes onto each entity's existing epair list, so a reload without that would write every key twice.

### Sky ambient IBL

`-restir_skyibl` (`restir_sky_ambient.cpp` `ReSTIR_BuildSkyEnvironment`) loads the six HDR faces with the same decoding as the sky match above and composites them into `ReSTIRScene::skyEnvironment`, a 128x64 equirect (row 0 at the zenith, ~2.8-degree texels): 512x512 samples per face, each weighted by its solid angle, are averaged into the texel holding their direction. A missing HDR down face is allowed; the lower hemisphere then repeats the horizon row of each column. Texels brighter than 8x the sphere's mean luminance are clamped (an HDR sun disc would otherwise add a second sun on top of the `light_environment` sun and make hemisphere rays noisy), and the whole map is scaled so its cosine-weighted mean luminance over the upper hemisphere equals the `emit_skyambient` luminance: an open up-facing surface keeps the authored ambient brightness (times `-restir_skyambientscale`), while the colour and the direction-dependent brightness come from the sky. The map is bound at storage binding 9 (`RESTIR_BIND_SKY_ENVIRONMENT`, push flag `RESTIR_PC_SKY_ENVIRONMENT`), and `SkyAmbientRadiance(direction)` in `restir_lightmap.glsl` (bilinear, u wraps) replaces the uniform intensity in every sky path: lightmap hemisphere gathers, sky ambient sampled as a light, static-prop points, leaf ambient cubes, bounce gathers and dense probes. The `LUMP_WORLDLIGHTS` sky ambient and the runtime manifest keep the uniform colour.

