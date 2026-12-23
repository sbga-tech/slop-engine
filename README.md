# Left 4 Slop 2

This ports Left 4 Dead 2’s game code to the 2019 CS:GO engine for Windows x64, with a DirectX 12 renderer, optional baked lighting and a native SourceMod integration. At runtime you need an owned retail copy of L4D2 installed through Steam. The mod’s `gameinfo.txt` mounts that install through `|appid_550|`; nothing from the retail install is copied into the repo.

## Prerequisites

- Visual Studio 2026 with **Desktop development with C++** and **Game development with C++**, MSVC v145 x64 tools and a Windows 10 or 11 SDK. The SourceMod script expects Community edition at its default location.
- Python 3.12 on `PATH` as `python`.
- Steam with Left 4 Dead 2 and Source SDK Base 2013 Multiplayer installed. The latter supplies the physics DLLs.
- The Windows x64 Steamworks SDK 1.65 redistributable (`redistributable_bin\win64\steam_api64.dll`).
- A DX12 GPU for the client. Baking lighting also needs a Vulkan 1.2 driver and GPU.

Use a VS 2026 Developer PowerShell from the repo root for each block below. The build assumes a populated checkout with the prebuilt tools and libraries under `src/devtools`, `src/lib` and `src/thirdparty`, plus the generated shader headers under `src/materialsystem/stdshaders_dx12/generated`. Some of these inputs are ignored by Git; the runtime setup scripts don’t fetch them.

## Setup

```powershell
.\.tools\setup_game.ps1
.\.tools\fetch_runtime.ps1
```

1. `setup_game.ps1` takes no arguments. It writes `game/steam_appid.txt` (550), then calls `setup_physics.ps1` to check the SDK DLL hashes and install them under `game/bin/x64/sdk2013`. If it stops because the SDK is in another Steam library, the app ID is already written. Finish that step directly, pointing at `bin`, not `bin\x64`:

   ```powershell
   .\.tools\setup_physics.ps1 -SdkBin 'D:\SteamLibrary\steamapps\common\Source SDK Base 2013 Multiplayer\bin'
   ```

   The optional `-Destination` and `-Manifest` override the output directory and `.tools/sdk2013_physics.sha256` respectively.
2. `fetch_runtime.ps1` downloads Steam Audio and checks `phonon.dll`. Use `-Archive` for a local `steamaudio_api_2.0-beta.9.zip` and `-Destination` to override `game/bin/x64`.
3. Put the Steamworks `steam_api64.dll` in `game/bin/x64`. Neither script supplies it.

## Build

```powershell
Push-Location src
.\devtools\bin\vpc.exe /l4d2 /win64 +l4d2 /mksln l4d2.sln
MSBuild.exe l4d2.sln -p:Configuration=Release -p:Platform=win64 -m:4 /nr:false
Pop-Location
.\src\devtools\bin\buildshaders_dx12.bat -game "$PWD\game\left4slop2"
```

VPC generates `src/l4d2.sln`. The solution calls its x64 platform `win64`. Build it before publishing the DX12 shaders so `ShaderCompiler3.exe` is available. The launchers go in `game/`, shared binaries and tools in `game/bin/x64`, and mod files and shaders under `game/left4slop2`.

Optional CPU limit: `.tools/affinity.ps1 -Cmd "<command line>"` pins a command and its children to the last 12 logical CPUs.

## Run

Start Steam. Pick one command below. `-game left4slop2` selects the mod directory under `game/`, not the retail game directory.

Client hosting a listen server:

```powershell
Set-Location game
.\left4slop2_win64.exe -game left4slop2 -nomessagebox +map c1m1_hotel
```

The loading bar follows map and connection stages, not bytes read. The label above it shows the current operation.

In game, `cl_showperf 1` shows FPS including generated frames, with Engine FPS underneath when frame generation
is active. `cl_showperf 2` adds graphs and timings per rendered frame. `cl_showperf 3` adds GPU timings grouped
by render pass. Parent times include their nested passes.

On multiplayer map changes, the client starts reading and checking the next installed map while the server loads it. The server still decides which map to use. Missing or mismatched maps follow the normal download and verification path. Set `cl_preload_next_map 0` to disable this read-ahead.

UI font hinting is off by default. Enter `vgui_font_hinting 1` in the console to snap letters to the pixel grid at small sizes, or `vgui_font_hinting 0` to restore the original outlines. The setting takes effect immediately and is saved.

Dedicated LAN server (srcds, no VAC):

```powershell
Set-Location game
.\srcds_x64.exe -console -game left4slop2 -nomessagebox -insecure +sv_lan 1 +map c1m1_hotel
```

## Enhanced lighting

A `<map>.light` file holds high-resolution HDR lightmaps, ambient probes and a runtime light manifest. The game looks in `game/left4slop2/maps/` for a file matching the map name. Maps without one use their own lighting.

```powershell
.\.tools\vrad_restir.bat -restir_preview c1m1_hotel
.\.tools\vrad_restir.bat -final c1m1_hotel
```

Use `-restir_preview` to iterate, `-fast` for a quick bake or `-final` for the finished version. Each run targets the same `c1m1_hotel.light`. Put options before the map name or BSP path. The wrapper adds `-restir_shadowmaps` so the BSP stays untouched. `-restir_lightdir <directory>` changes the output location. Set `L4D2_ROOT` to the retail install directory if Steam discovery fails.

### In-game light editor

On a locally hosted map, run `sv_cheats 1` and `light_editor` in the console. Gameplay pauses, the player flashlight is hidden and the camera detaches. The editor shows light icons in the scene, **Main controls** on the left and **Properties** on the right. Lights behind walls remain available in the list.

**Create point**, **Create spot** and **Create directional** place a light at your aim and select it for editing. You can also run `light_editor_create point`, `light_editor_create spot` or `light_editor_create directional`. Spots use Hammer's oriented spotlight model, directionals use its sun icon and points use the bulb.

Ordinary maps preview all lights at runtime instead of using their lightmaps. Enhanced maps keep their lightmaps and ambient probes. Changes to baked lighting, including removing a baked light’s contribution, require a rebake.

- Hold the right mouse button over the scene to look around. Fly with WASD, use Q/E to descend/ascend, and hold Shift for speed. Release the mouse button to use the cursor again.
- Click an icon or select a list row. Use **X** to select, **V** to translate along an arrow or plane, and **C** to rotate a spot or directional light with its rings. Shift snaps to 8 units or 15 degrees. Escape deselects without leaving the editor.
- Uncheck **Enabled** and apply, or press Delete with the scene focused, to disable a map light. The list keeps disabled lights marked **(off)**. Re-enable one to restore it.
- Spotlight beams (`beam_spotlight` and `point_spotlight`) use Hammer's particle emitter model. Toggle **Enabled** or press Delete to hide just the beam effect, not the light illuminating the scene. Re-enable it to let the map control it again. Save and rebake to include beam visibility in the lighting preview.
- Change position, angles, RGB, HDR brightness, radius, spot cone half-angles, shadowing or volumetrics, then **Apply**. For a spot cookie, enter a texture name such as `effects/flashlight001` without `materials/` or `.vtf`. Clear it for a plain spot. **Map** keeps the authored setting.
- **Hide / Aim** returns mouse control to the game. Run `light_editor` again to bring back the panel. `light_editor_pick` and `light_editor_move` can be bound to keys.
- For a clean lighting-only view, start with `light_editor preview`. Use `light_editor_select <id>`, `light_editor_set color 255 130 40`, and `light_editor_save` to edit without the inspector.
- **Save** writes `game/left4slop2/maps/<map>_light_overrides.txt`. **Reload** and the next editor session read that file. **Exit** or `light_editor_close` restores the player camera, map lighting and previous pause state. The editor never modifies the BSP.
- On a solo map, click **Bake preview**, then **Save and bake**, or use `light_editor_bake`. `vrad_restir` uses the current Steam and addon mounts, two GI bounces and denoising. Only lighting refreshes when the bake finishes. The map stays paused with the same entities, camera and selection. A failed refresh leaves the previous lighting active.

The quick bake writes `maps/<map>.preview.light` beside the normal lighting file. It stays active until you leave the level, even after closing the editor. Run the normal `vrad_restir` command above to publish the edits to `<map>.light`. Moving or deleting the override file before the next bake restores the original light definitions. An override is tied to its BSP entity data; if that data changes, move the old file aside before editing the new version.

## Addons and Workshop

The engine mounts enabled addons after startup, before loading the first map. Retail addons are mounted read-only. Put local addons in `game/left4slop2/addons/`. Workshop downloads go to `game/left4slop2/addons/workshop/`.

Workshop addons (retail's and ours) are not mounted by default. The first main menu asks once whether to load them; change it later under Options > Multiplayer > Workshop add-ons, or with `addon_mount_workshop 1`. A change made in a game takes effect on return to the main menu. The engine no longer registers `.dem`, `.sav` or `.bsp` file associations.

Add-on materials can use `/* ... */` comments and unquoted numeric vectors such as `$phongtint [1 .65 .55]`. The engine also accepts a missing or extra final shader brace and ignores a stray bare word before the closing brace.

## SourceMod

The fork lives in a separate local Git repo, `../sourcemod-left4slop2` (GPLv3 with the SourceMod linking exception). It runs without Metamod or signature scanning. Plugins that patch code or require Metamod won’t work.

Build the game first and keep the matching PDBs beside the DLLs. Every staging run generates gamedata from those PDBs, so stage again after rebuilding. Pass the directory containing `left4slop2` as `--game <root>`. Without `--game` the script stages a temporary package instead.

Pick one:

```powershell
# Default plugins and Left 4 DHooks
python .tools\sourcemod.py --game .\game

# Default set plus common plugins
python .tools\sourcemod.py --game .\game --plugins common

# Competitive match mode
python .tools\sourcemod.py --game .\game --zonemod
```

For multislots in the common set, add `-maxplayers 31 +sv_setmax 31` before `+map` on the server launch line.

## Server settings

These controls are built in; no l4dtoolz install is needed.

| Setting | Effect |
| --- | --- |
| `sv_maxplayers` | Set the human player limit. `-1` uses the game mode’s limit. |
| `sv_removehumanlimit` | Lift the mode’s human player cap. |
| `sv_setmax` | Set total server slots, including bots. Set it before loading the map. |
| `sv_force_unreserved` | Clear the current reservation and refuse new ones while enabled. |
| `sv_cookie` | Read or set the decimal lobby reservation cookie. `0` releases it for direct connections. |
| `-tickrate <Hz>` | Set the server tick rate at launch (default 30 Hz, range 21–128). |

## Map and entity limits

Maps have 8,192 networked entity slots including the world and players. Entity coordinates must stay strictly between -32,768 and +32,768 on each axis. Keep world brushes between -32,752 and +32,751 so padded BSP node and leaf bounds fit in signed 16-bit values. Existing BSPs do not need recompiling.

`vbsp` accepts up to 32,768 brushes, 32,768 entities, 4,096 overlays, 2,048 brush models, 24,576 texinfos and 262,144
vertices, and a map holds up to 64 MB of lighting per mode. A map that outgrows the retail 16-bit vertex, primitive or
leaf ambient indices is saved with 32-bit versions of those lumps; it needs this engine and won't load in retail
Left 4 Dead 2. Every other map keeps the retail layout, and retail maps load as before.

The server queues up to 1,024 unreliable temporary effects per tick. `sv_multiplayer_maxtempentities` limits how many each client receives per update (default 1,024, zero disables them). An update carries at most 64 KiB of compressed effects. Clients can keep 2,000 legacy effects active at once.

Network protocol 2002 requires matching clients and servers. Demos from protocols 2000 and 2001 cannot be played. Rebuild SourceMod and its native extensions with this SDK (`ServerBridge003`); check third-party plugins for fixed 2,048-entry entity arrays.

## Known limits

- Workshop downloads are unverified online.
- Debug builds aren’t supported.
- DLSS, FSR and XeSS runtimes aren’t shipped.

## Further reading

[VRAD ReSTIR](docs/vrad_restir.md) covers baker options, GPU backends, the `.light` format and the difference between sidecar and BSP output.
