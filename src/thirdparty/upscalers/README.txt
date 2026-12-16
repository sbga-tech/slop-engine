Upscaler, frame generation and low-latency runtimes for shaderapidx12 (DLSS/DLAA, FSR, XeSS, DLSS-NR, DLSS-G, FSR FG,
XeSS-FG, Reflex, Anti-Lag 2, XeLL)
=====================================================================================================================

The repository contains only the headers and licenses; shaderapidx12 builds against them without any runtime present.
The runtime DLLs are not included. The renderer loads each one with LoadLibrary when an upscaler is first enabled; a
missing DLL only makes that provider report unavailable (r_upscaler / r_dlss_nr status -1), and everything else works.

Installing
----------
Put each DLL in its redist folder below (git-ignored). The shaderapidx12 post-build step copies whatever is present
into game/bin/x64. Copying the DLLs straight into game/bin/x64 works as well.

  Provider                Files                                         Folder
  ----------------------  --------------------------------------------  ------------------------
  XeSS                    libxess.dll                                   xess/redist/
  FSR                     amd_fidelityfx_loader_dx12.dll                fidelityfx2/redist/
                          amd_fidelityfx_upscaler_dx12.dll              (both are required)
  DLSS (DLAA at native)   nvngx_dlss.dll                                ngx/redist/
  DLSS Ray Reconstruction nvngx_dlssd.dll                               ngx/redist/ (beside nvngx_dlss.dll)
  DLSS-NR                 nvngx_dlssnr.dll                              dlssnr/redist/

Where to get them
-----------------
XeSS
  Intel XeSS SDK 3.0.2: https://github.com/intel/xess/releases/tag/v3.0.2
  Release asset XeSS_SDK_3.0.2.zip, file bin/libxess.dll.

FSR
  AMD FidelityFX SDK v2.3.0:
  https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/tree/v2.3.0/Kits/FidelityFX/signedbin
  The loader finds the upscaler DLL by name in its own folder, so keep the two files together. FSR 4 is chosen only
  on AMD GPUs and has not been tested; other GPUs get FSR 3.1.

DLSS / DLAA
  NVIDIA DLSS SDK: https://github.com/NVIDIA/DLSS/tree/main/lib/Windows_x86_64/rel, file nvngx_dlss.dll.
  Also needs an NVIDIA RTX GPU and driver; the driver provides the NGX core (_nvngx.dll).
  For experimental r_upscaler 7, also install the DLSS SDK 310.9.1 release nvngx_dlssd.dll
  (Windows_x86_64/rel). RR uses the same driver NGX core; it is not a DLSS-NR snippet or a second
  pass after SR. With no RR runtime/support the requested mode uses regular DLSS/DLAA and engine denoisers.

DLSS-NR
  Not publicly distributed. The build that runs on RTX 40 series is a modified third-party build that must not be
  committed; see dlssnr/NOTICE.txt. Calls go through nvngx.dll_dlssnr_dx12.dll, which the shaderapidx12 build produces.
  NR runs once on a de-jittered copy of the HDR scene before temporal AA. NR resolution
  (r_dlss_nr_resolution, default 50%) is relative to the render viewport, with a 320x180 model
  minimum. The depth-aware blur radius is 4 render pixels at 50%, 2 at 75%, and zero at 100%.
  Layers multiply the correction before AA. Use r_dlss_nr_compare 1 for side by side or 2 for a wipe.

Verified builds
---------------
These are the files this renderer was tested with (SHA-256). Other versions with the same API should also load,
but have not been tested.

  libxess.dll                       2.0.2.68    251659dd84a3e84de67c886a4186e01f3eca49b00641906fe38bb6b807e5d5b7
  amd_fidelityfx_loader_dx12.dll    2.3.0.2740  e2d85aa05a9bd9ed8b38935fdf5199372cca6f74c12015143bb6f945ee1608aa
  amd_fidelityfx_upscaler_dx12.dll  4.1.1.2740  d0dcccc74a43c44ba435b7a369b456e0970d8a4464e4bd683119b374f2c9fb46
  nvngx_dlss.dll                    310.8.0.0   c85f971ce023c9f3492fc7455f0b01a24ba18ea39636407a846902c4360b0b7e
  nvngx_dlssnr.dll                  310.8.0.0   e67dee209320cdafe0e93e45675d7aa34323a53acc57a72b2e40a181581c989a

The DLSS repository's main branch currently ships a newer nvngx_dlss.dll than the 310.8.0.0 tested here.

Frame generation (r_framegen)
-----------------------------
Same rules: headers in the repository, DLLs git-ignored, loaded on first use, a missing provider is skipped by
r_framegen 1 (auto) and reported as status -1 when forced. Frame generation needs a windowed or borderless mode.

  Provider                Files                                         Folder
  ----------------------  --------------------------------------------  ------------------------
  DLSS-G                  sl.interposer.dll, sl.common.dll,             streamline/redist/
                          sl.dlss_g.dll, sl.reflex.dll, sl.pcl.dll,
                          nvngx_dlssg.dll
  FSR frame generation    amd_fidelityfx_loader_dx12.dll                fidelityfx2/redist/
                          amd_fidelityfx_framegeneration_dx12.dll
  XeSS-FG                 libxess_fg.dll, libxell.dll                   xess/redist/

DLSS-G
  NVIDIA Streamline SDK: https://github.com/NVIDIAGameWorks/Streamline/tree/main/bin/x64 (sl.*.dll) and
  nvngx_dlssg.dll from the same folder. Production sl.interposer.dll only: the renderer verifies its NVIDIA signature
  before loading. Requires an RTX 40 series or newer and hardware-accelerated GPU scheduling.

FSR frame generation
  AMD FidelityFX SDK v2.3.0 signedbin (same link as above), file amd_fidelityfx_framegeneration_dx12.dll next to the
  loader. Runs on any DX12 GPU; always one generated frame.
  For a display capture, use sv_cheats 1 and r_framegen_debug 1 to mark interpolated frames and resets.
  Mode 2 adds the FidelityFX debug view. Return to 0 (the default) for normal output.

XeSS-FG
  Intel XeSS SDK 3.0.2 (same link as above), files bin/libxess_fg.dll and bin/libxell.dll. One generated frame on
  non-Intel GPUs.

  sl.interposer.dll                        2.13.0.0    27b2190057994c0b287c2c5716953bf1586f6499ac12fbbb2092b9aaf8396570
  sl.common.dll                            2.13.0.0    a4b2b5acbe49fbc6d44dd432cac19cd53218f698b2539dc7ed0fb268c72cfc8d
  sl.dlss_g.dll                            2.13.0.0    b8b5effd7debdb750abd216de43385fb653261712bc315d85eba68811fb3ee02
  sl.reflex.dll                            2.13.0.0    ecf12973cdcec2ffced2ea77b1c7e45f4d387e7c864ddb5531b66a6f947effb3
  sl.pcl.dll                               2.13.0.0    12aa4e76c28a27c735e4ecb3072f44d09428acb107b70ac38e4bd48ddb05f88d
  nvngx_dlssg.dll                          310.8.0.0   5d5cbf14d2727d47f93fd10bf77bd91708ae122482a6f86fd564971641ebd47b
  amd_fidelityfx_framegeneration_dx12.dll  4.0.1.2740  02297beedd285e822d3a64f314cf00faf378dcec0edc47ff0c4dd71b3a8c2f18
  libxess_fg.dll                           1.3.1.78    ec5e0c65e075570c6ede72618bb666d0be0c2e10b2ea9762c0fe8cb8e375ab27
  libxell.dll                              1.3.2.10    d2030dcd694fda8f2ec7e044b13e6db8f0b56d4ba9113a5efad334e3f3ded8c7

Low latency (r_reflex)
----------------------
One setting, dispatched by the adapter vendor: NVIDIA Reflex, AMD Anti-Lag 2 or Intel XeLL. Any frame generator
forces at least low latency; XeSS-FG always uses XeLL. A missing runtime or unsupported driver reports r_reflex
unavailable (status -1) with the reason; -dx12latency reflex|antilag2|xell picks a provider regardless of the vendor.

  Provider                Files                                         Folder
  ----------------------  --------------------------------------------  ------------------------
  NVIDIA Reflex           the DLSS-G files above (sl.reflex.dll,        streamline/redist/
                          sl.pcl.dll through sl.interposer.dll)
  AMD Anti-Lag 2          none: the AMD driver provides it              -
  Intel XeLL              libxell.dll (the XeSS-FG one)                 xess/redist/

AMD Anti-Lag 2
  Header only, fidelityfx2/include/antilag2/ffx_antilag2_dx12.h with its LICENSE.txt (MIT), copied unchanged from
  AMD FidelityFX SDK v2.3.0, Kits/OpenSource/amd/antilag2 (identical to the standalone GPUOpen Anti-Lag 2 SDK,
  https://github.com/GPUOpen-LibrariesAndSDKs/AntiLag2-SDK, ffx_antilag2_dx12.h
  sha256 0554c804cfb02442974b90cf1887031bfd18d41fba2054a2cd23c8ee65e6265f). Needs an RDNA GPU and AMD Software
  Adrenalin 24.7.1 or newer. Under FSR frame generation the frame-interpolation swap chain marks real and
  interpolated presents for Anti-Lag 2 itself.

Licenses
--------
Each provider folder carries its license: xess/LICENSE.txt, fidelityfx2/LICENSE.md,
fidelityfx2/include/antilag2/LICENSE.txt, ngx/LICENSE.txt, dlssnr/LICENSE.txt, streamline/LICENSE.txt.
