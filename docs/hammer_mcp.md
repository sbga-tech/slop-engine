# Hammer MCP server

Hammer contains an [MCP](https://modelcontextprotocol.io) server that lets an AI client edit maps with Hammer's
own code: CSG, displacements, textures, FGD, undo history, VMF serializer and renderer. The server is part of
`hammer_dll.dll` (`src/hammer/mcp`). `hammer_mcp.exe`, next to `hammer.exe` in `game/bin/x64`, connects a client's
**stdio** to it and starts Hammer when needed.

Every running Hammer listens, so a client can also join the Hammer you are working in (`--attach`). Only programs
running on the same computer as the same user can connect. Start Hammer with `-nomcp` to turn the server off.

## Run

```
hammer_mcp.exe [--headless] [--game <config name | game dir>] [--hammer-bin <dir>] [--map <file.vmf>] [--attach | --attach-or-launch | --new-instance] [--log <file>] [hammer args...]
```

| Option | Meaning |
|---|---|
| `--headless` | Hammer runs on a desktop that is never shown. Rendering and captures still work. Without it Hammer's normal UI is shown and stays usable alongside the client. |
| `--game` | Game configuration from `GameConfig.txt`, by name or game directory. |
| `--hammer-bin` | Directory containing `hammer.exe` (also the `HAMMER_MCP_BIN` environment variable). Default: the directory of `hammer_mcp.exe`. |
| `--map` | Open a map at startup, or attach to the Hammer that already has it open. |
| `--attach` | Join the newest running Hammer from the same directory that matches the optional `--game`; start one if there is none. A Hammer that has the `--map` file open takes precedence. |
| `--attach-or-launch` | Same as `--attach`. |
| `--new-instance` | Always start a separate Hammer. It still cannot open a map that another Hammer has open. |
| `--log` | Log file of the server inside Hammer. |

When several game configurations exist and none is chosen, Hammer shows its *Select a game configuration* dialog;
pick one by hand or with `game_config_list` / `game_config_select`. Headless runs use the first configuration
unless `--game` is given.

Clients of one Hammer see the same maps, edits and undo history. `hammer_status.instance` reports
`{pid, shared_sessions, attached}`; `attached` is false only for the client that started this Hammer. A Hammer
started by `hammer_mcp.exe` closes when its last client disconnects; one you started yourself keeps running.

Running Hammers publish `%LOCALAPPDATA%\hammer_mcp\instances\<pid>.json` with their pipe, game and open maps.
Opening or saving a map that another Hammer has open fails with that Hammer's process id.

### MCP client configuration

```json
{
  "mcpServers": {
    "hammer": {
      "command": "<repo>/game/bin/x64/hammer_mcp.exe",
      "args": ["--attach"]
    }
  }
}
```

## Tools (117)

| Area | Tools |
|---|---|
| Session & files | `hammer_status`, `game_config_list`, `game_config_select`, `map_new`, `map_open`, `map_save`, `map_close`, `map_info`, `grid_set`, `undo`, `redo`, `command_list`, `command_run`, `messages_get`, `batch` |
| Objects & selection | `objects_list`, `object_get`, `objects_delete`, `objects_transform`, `objects_duplicate`, `selection_get`, `selection_set`, `selection_clear`, `select_where`, `vmf_export`, `vmf_insert` |
| Views & camera | `views_list`, `camera_get`, `camera_set`, `camera_look_at`, `view2d_get`, `view2d_set`, `view_set_render_mode`, `view_capture`, `view_capture_all`, `views_center_on_selection` |
| Brushes & CSG | `brush_create_box`, `brush_create_primitive` (block, wedge, cylinder, spike, sphere, arch, torus), `brush_create_from_planes`, `brush_create_from_points`, `brush_create_roof` (gable, hip, shed, flat), `brush_create_wall_path`, `brush_create_stairs`, `brush_hollow`, `brush_cut_box` (doors/windows), `brush_carve`, `brush_clip`, `brush_merge`, `brush_info`, `brush_vertices_move`, `brush_snap_to_grid`, `brush_mirror`, `brush_scale` |
| Displacements | `disp_create`, `disp_destroy`, `disp_get`, `disp_set`, `disp_paint`, `disp_heightmap`, `disp_noise`, `disp_subdivide`, `disp_sew`, `disp_set_power`, `disp_set_flags`, `disp_list` |
| Textures & UVs | `texture_search`, `texture_keywords`, `texture_info`, `texture_preview`, `texture_used`, `texture_apply`, `texture_replace`, `texture_set_current`, `texture_lock`, `face_uv_get`, `face_uv_set`, `face_uv_justify`, `face_uv_align` |
| Entities & models | `entity_classes`, `entity_class_info`, `entity_create`, `entity_set` (incl. worldspawn), `entity_find`, `entity_io_list`, `entity_io_add`, `entity_io_remove`, `brush_to_entity`, `entity_to_world`, `entity_report`, `model_search`, `model_info`, `model_preview`, `model_place` |
| Groups & visgroups | `group_create`, `group_ungroup`, `group_list`, `group_ignore`, `visgroup_list`, `visgroup_create`, `visgroup_add`, `visgroup_remove`, `visgroup_set_visible`, `visgroup_delete`, `visgroup_rename`, `visgroup_members`, `quickhide`, `quickhide_unhide` |
| Checking & building | `map_check`, `map_check_fix`, `solid_check`, `cordon_get`, `cordon_set`, `map_compile` (vbsp/vvis/vrad_restir), `pointfile_load`, `pointfile_unload`, `portalfile_load`, `portalfile_unload` |

Every tool's arguments are documented in its JSON schema (`tools/list`) and validated against it before the
tool runs (unknown or mistyped arguments are rejected with the offending path). Conventions:

* Hammer units, Z up. 2D views: `top` (X/Y), `front` (Y/Z), `side` (X/Z).
* Objects are addressed by their stable integer ids; faces by face id or `{solid, face}`. Tools that take `ids`
  plus faces accept `face_filter`: `top`, `bottom`, `sides`, `±x/±y/±z` or `{normal, min_dot}`.
* Output is compact (minified JSON, ≤3 decimals, ids + summaries). Bulky data — faces, vertices, keyvalues,
  per-face echoes, help text — is opt-in with `detail:"full"`. Search tools return
  `{total, offset, results, truncated}`; lists default to 50 entries.
* `batch` runs several tool calls in one request (each still validated and undoable step by step).
* Edits are undo steps in Hammer's history. Native exceptions: visgroup membership/tree changes,
  cordon, quick hide and point/portal files are editor state that Hammer itself does not undo.
* Hammer dialogs never block a call: modal dialogs are cancelled, message boxes get their default button,
  and message boxes / dialogs / Hammer messages raised during a call are appended to the
  result under "Hammer messages" (deduplicated, at most 10 lines).
* Captures (`view_capture`, `texture_preview`, `model_preview`) return PNG or JPEG (default 800×500).
  3D render modes: `wireframe`, `flat`, `textured`, `textured_shaded`, `lightmap_grid`, `smoothing_groups`,
  `lighting_preview` (the lit 3D view; black where the map has no lights).
  `preset:"overview"` frames the whole map; `hide_tools` hides tool-textured faces (e.g. the skybox shell);
  props are drawn as models regardless of Hammer's model render distance.
* `model_place` picks `prop_static` only for models the compiler accepts as static (`model_info` reports
  `static_prop_capable`), otherwise a physics/dynamic prop; `drop_to_floor` rests a model on the brush below.
* `map_check` returns every problem unless told otherwise. On large maps start with `summary:true` (counts per type),
  then use `types`, `limit` and `offset`; problem indices always refer to the full list.
* `map_compile` runs `vbsp`, `vvis` and both `vrad_restir` passes like Run Map (see [vrad_restir.md](vrad_restir.md)), and returns a structured `problems` list (missing models/materials, deleted props, leaks) and
  creates the game's maps folder when copying the BSP.

## Known limitations

* `model_preview` renders the bind pose, bodygroup 0.
* `brush_vertices_move` refuses solids that carry displacements; arch/torus primitives are groups of convex segments.
* `disp_paint`'s smooth mode is a brush-weighted average, not Hammer's sculpt implementation.
* `batch` keeps one undo step per inner call (Hammer's history cannot merge arbitrary tools into one step).
* `drop_to_floor` casts one ray at the origin against world brushes (no footprint sweep, displacements ignored).

## Tests

End-to-end tests, one suite per area, each starting a real headless Hammer. `GameConfig.txt` needs two
configurations; `test_core.py` takes the name of the second one.

```
for %t in (views brushes displacements textures entities organize sharing) do python src\hammer\mcp\tests\test_%t.py --exe game\bin\x64\hammer_mcp.exe
python src\hammer\mcp\tests\test_core.py --exe game\bin\x64\hammer_mcp.exe --config "<second configuration>"
```

`src/hammer/mcp/tests/hammer_mcp_client.py` is also a small CLI for manual sessions:

```
python src\hammer\mcp\tests\hammer_mcp_client.py --headless --images out call map_new call brush_create_box "{\"mins\":[0,0,0],\"maxs\":[128,128,128]}" call view_capture "{\"view\":\"3d\"}"
```

## Adding a tool

Register it in a `src/hammer/mcp/tools/*_tools.cpp` file (see `mcp/tools.h`) and list new files in `hammer_dll.vpc`.
Handlers run on Hammer's UI thread and call Hammer's classes through `mcp/core.h` and the area headers. Files start
with `#include "mcp/prelude.h"`.
