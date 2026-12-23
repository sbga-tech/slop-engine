"""Real headless Hammer end-to-end coverage for groups, visibility, checks and compilation.

python test_organize.py --exe <game>/bin/x64/hammer_mcp.exe
Compiler artifacts and logs are retained under the printed temporary directory.
"""
import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from hammer_mcp_client import HammerMcp


def box(lo, hi, material="tools/toolsnodraw"):
    x0, y0, z0 = lo
    x1, y1, z1 = hi
    planes = [
        ((x0, y1, z1), (x1, y1, z1), (x1, y0, z1), "1 0 0", "0 -1 0"),
        ((x0, y0, z0), (x1, y0, z0), (x1, y1, z0), "1 0 0", "0 -1 0"),
        ((x0, y1, z1), (x0, y0, z1), (x0, y0, z0), "0 1 0", "0 0 -1"),
        ((x1, y1, z0), (x1, y0, z0), (x1, y0, z1), "0 1 0", "0 0 -1"),
        ((x1, y1, z1), (x0, y1, z1), (x0, y1, z0), "1 0 0", "0 0 -1"),
        ((x1, y0, z0), (x0, y0, z0), (x0, y0, z1), "1 0 0", "0 0 -1"),
    ]
    sides = []
    for a, b, c, u, v in planes:
        p = " ".join("(%s)" % " ".join(map(str, xyz)) for xyz in (a, b, c))
        sides.append('side\n{\n"plane" "%s"\n"material" "%s"\n'
                     '"uaxis" "[%s 0] 0.25"\n"vaxis" "[%s 0] 0.25"\n'
                     '"lightmapscale" "16"\n}\n' % (p, material, u, v))
    return "solid\n{\n" + "".join(sides) + "}\n"


def entity(classname, origin="0 0 32", **keys):
    return 'entity\n{\n"classname" "%s"\n"origin" "%s"\n%s\n}\n' % (
        classname, origin, "\n".join('"%s" "%s"' % kv for kv in keys.items()))


def room(leaky=False):
    bounds = [((-144, -144, -16), (144, 144, 0)),
              ((-144, -144, 256), (144, 144, 272)),
              ((-144, -128, 0), (-128, 128, 256)),
              ((128, -128, 0), (144, 128, 256)),
              ((-144, 128, 0), (144, 144, 256)),
              ((-144, -144, 0), (144, -128, 256))]
    if leaky:
        bounds.pop()
    # Interior pillar creates nontrivial visibility portals for portalfile_load.
    bounds.append(((-16, -16, 0), (16, 16, 192)))
    return "".join(box(a, b, "dev/dev_measuregeneric01b") for a, b in bounds) + entity("info_player_start", "-64 0 32") + entity(
        "light", "64 0 128", _light="255 255 255 300")


def compiler_fixture(source_bin, source_game, fgds):
    """Private runtime/configuration; never rename or rewrite the user's game directories."""
    sdk = source_bin.parent.parent if source_bin.name.lower() == "x64" else source_bin.parent
    root = Path(tempfile.mkdtemp(prefix="hmcp_compile_"))
    binary = root / "bin" / "x64"
    binary.mkdir(parents=True)
    for source in source_bin.iterdir():
        if source.is_file() and source.suffix.lower() in (".dll", ".exe"):
            shutil.copyfile(source, binary / source.name)
    for name in ("filters", "resource", "sdk2013", "vrad_restir_shaders"):
        if (source_bin / name).is_dir():
            shutil.copytree(source_bin / name, binary / name)
    game = root / "game"
    game.mkdir()
    (root / "hl2").mkdir()
    if (sdk / "steam_appid.txt").is_file():
        shutil.copyfile(sdk / "steam_appid.txt", root / "steam_appid.txt")
    # The same mounts as the real game, below this one; without its GameData key.
    gameinfo = re.sub(r"(?mi)^\s*GameData\s.*$", "", (source_game / "gameinfo.txt").read_text(errors="replace"))
    own = re.search(r"(?mi)^\s*Game\s+\|gameinfo_path\|\.\s*$", gameinfo)
    (game / "gameinfo.txt").write_text(gameinfo[:own.end()] + '\nGame "%s"\n' % source_game.as_posix() + gameinfo[own.end():])

    # The DX12 shader package is only read from the mod's own directory.
    subprocess.run(["cmd", "/c", "mklink", "/J", str(game / "shaders"), str(source_game / "shaders")],
                   check=True, stdout=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW)

    def configuration(bsp_dir):
        keys = {
            **{"GameData%d" % i: str(path) for i, path in enumerate(fgds)},
            "TextureFormat": "5", "MapFormat": "4", "DefaultTextureScale": "0.25",
            "DefaultLightmapScale": "16", "DefaultSolidEntity": "func_detail",
            "DefaultPointEntity": "info_player_start", "GameExe": str(sdk / "left4slop2_win64.exe"),
            "GameExeDir": str(sdk), "MapDir": str(game), "BSPDir": str(bsp_dir),
            "BSP": str(binary / "vbsp.exe"), "Vis": str(binary / "vvis.exe"),
            "Light": str(binary / "vrad_restir.exe"), "CordonTexture": "tools/toolsskybox",
        }
        (binary / "GameConfig.txt").write_text(
            '"Configs" { "Games" { "MCP Compile Test" { "GameDir" "%s" "Hammer" {\n%s\n} } } "SDKVersion" "5" }\n'
            % (game, "\n".join('"%s" "%s"' % kv for kv in keys.items())))

    return root, binary, game, configuration


def compile_regressions(exe, out, source_bin, source_game, fgds, check):
    root, binary, game, configuration = compiler_fixture(source_bin, source_game, fgds)
    maps = game / "new" / "maps"
    configuration(maps)
    try:
        with HammerMcp(exe=exe, headless=True, extra_args=["--hammer-bin", str(binary),
                       "--game", "MCP Compile Test"], timeout=600) as h:
            def call(tool, **kwargs):
                return h.call_json(tool, kwargs)

            call("map_new")
            call("vmf_insert", vmf=room() + entity("prop_static", "48 48 0",
                 model="models/props_c17/oildrum001.mdl") + entity("prop_static", "-48 -48 0",
                 model="models/mcp/definitely_missing.mdl") +
                 box((48, -64, 0), (64, -48, 32), "mcp/definitely_missing_material"))
            call("map_save", path=str(out / "compile_error_warning.vmf"))
            plan = call("map_compile", preset="fast", copy_to_game=True, dry_run=True, verbose=True)
            check(plan["status"] == "planned" and not maps.exists(), "dry-run accepts but does not create an in-game BSPDir")
            check(plan["lights_file"] is None and plan["notes"], "absent lights.rad produces an informational note")
            compiled = call("map_compile", preset="fast", copy_to_game=True)
            check(compiled["success"] and compiled["copy_status"] == "succeeded",
                  "compile creates missing nested in-game BSPDir and copies BSP")
            check(Path(compiled["game_bsp"]).read_bytes() == Path(compiled["bsp"]).read_bytes(),
                  "copied game BSP matches the fresh compiler output")
            check(all("tail" not in stage and "args" not in stage and "exe" not in stage
                      for stage in compiled["stages"]), "default compile response omits logs and command plans")
            problems = compiled["problems"]
            check(all(p["stage"] in ("vbsp", "vvis", "vrad_restir", "vrad_restir_sidecar", "copy") and
                      p["severity"] in ("error", "warning") and p["text"] for p in problems),
                  "compile problems have stage/severity/text records")
            check(any(p["stage"] == "vbsp" and "oildrum001.mdl" in p["text"] and
                      "dynamic entity" in p["text"] for p in problems),
                  "non-static prop diagnostic is returned without reading the log")
            check(any("definitely_missing.mdl" in p["text"] for p in problems),
                  "missing model diagnostic is structured")
            check(not any(p["text"].lower().startswith(("loading ", "writing ", "reading ", "msg_filewrite"))
                          for p in problems), "error/warning in map paths does not turn progress into problems")
            check(any("definitely_missing_material" in p["text"] for p in problems),
                  "missing material diagnostic is structured")
            check(compiled["notes"] and not any("lights.rad" in p["text"].lower() for p in problems),
                  "missing default lights.rad stays informational, not a map problem")
            gamedata = "could not locate 'gamedata' key in "
            check(any(gamedata in note.lower() and "gameinfo.txt" in note.lower()
                      for note in compiled["notes"]),
                  "missing gameinfo GameData key is an environment note")
            check(not any(gamedata in p["text"].lower() for p in problems),
                  "game configuration diagnostics are not map problems")
            check(any("lights.rad" in note.lower() for note in compiled["notes"]),
                  "missing default texlights diagnostics are retained in notes")

            candidates = [game / "lights.rad", root / "hl2" / "lights.rad",
                          root / "bin" / "lights.rad", binary / "lights.rad"]
            for path in candidates:
                path.write_text('"dev/dev_measuregeneric01b" 255 128 64 40\n' * 3)
            for index, path in enumerate(candidates):
                lights_plan = call("map_compile", preset="fast", dry_run=True, verbose=True)
                vrad = next(s for s in lights_plan["stages"] if s["name"] == "vrad_restir")
                check(Path(lights_plan["lights_file"]) == path and
                      vrad["args"][vrad["args"].index("-lights") + 1] == str(path),
                      "lights.rad discovery priority %d: %s" % (index + 1, path.relative_to(root)))
                if index in (0, 2):
                    lit = call("map_compile", preset="fast")
                    text = Path(lit["log"]).read_text(errors="replace")
                    check(lit["success"] and str(path).lower() in text.lower() and
                          not any(note.startswith("No lights.rad found") for note in lit["notes"]),
                          "real vrad_restir run receives the discovered lights.rad")
                    check(not any("couldn't open texlight file" in p["text"].lower()
                                  for p in lit["problems"]), "found texlights do not produce structured missing-file warnings")
                    check(any(p.get("count", 1) >= 2 and "duplication" in p["text"].lower() and p["stage"] == "vrad_restir"
                              for p in lit["problems"]), "repeated texlight diagnostics are deduplicated with a count")
                path.unlink()
            explicit = out / "custom_lights.rad"
            explicit.write_text('"dev/dev_measuregeneric01b" 255 255 255 20\n')
            override = call("map_compile", dry_run=True, verbose=True, vrad_args=["-lights", str(explicit)])
            vrad = next(s for s in override["stages"] if s["name"] == "vrad_restir")
            check(Path(override["lights_file"]) == explicit and vrad["args"].count("-lights") == 1,
                  "explicit -lights overrides discovery without duplicate arguments")
            no_rad = call("map_compile", dry_run=True, run_rad=False)
            check(no_rad["lights_file"] is None and not no_rad["notes"],
                  "disabled lighting does not emit a missing-lights note")
            call("map_close", discard_changes=True)

        outside = root / "game-outside" / "maps"
        configuration(outside)
        with HammerMcp(exe=exe, headless=True, extra_args=["--hammer-bin", str(binary),
                       "--game", "MCP Compile Test"], timeout=600) as h:
            h.call_json("map_new")
            h.call_json("map_save", {"path": str(out / "outside.vmf")})
            texts, _, error = h.call("map_compile", {"dry_run": True, "copy_to_game": True}, check=False)
            check(error and "BSPDir" in "\n".join(texts) and not outside.exists(),
                  "missing sibling with GameDir string prefix is rejected, not created")
            outside.mkdir(parents=True)
            plan = h.call_json("map_compile", {"dry_run": True, "copy_to_game": True})
            check(plan["copy_status"] == "planned", "existing configured BSPDir outside GameDir remains supported")
            h.call_json("map_close", {"discard_changes": True})

        escaped = game / "linked"
        subprocess.run(["cmd", "/c", "mklink", "/J", str(escaped), str(outside.parent)],
                       check=True, stdout=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW)
        junction_maps = escaped / "not-created"
        configuration(junction_maps)
        with HammerMcp(exe=exe, headless=True, extra_args=["--hammer-bin", str(binary),
                       "--game", "MCP Compile Test"], timeout=600) as h:
            h.call_json("map_new")
            h.call_json("map_save", {"path": str(out / "junction.vmf")})
            texts, _, error = h.call("map_compile", {"dry_run": True, "copy_to_game": True}, check=False)
            check(error and "BSPDir" in "\n".join(texts) and not junction_maps.exists(),
                  "BSPDir creation cannot escape GameDir through a junction")
            h.call_json("map_close", {"discard_changes": True})
    finally:
        (game / "shaders").rmdir()  # the link, not the shaders
        shutil.rmtree(root)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe")
    args = parser.parse_args()
    out = Path(tempfile.mkdtemp(prefix="hammer_mcp_organize_"))
    print("compiler artifacts:", out, flush=True)
    checks = 0

    def check(cond, message):
        nonlocal checks
        assert cond, message
        checks += 1
        print("ok:", message, flush=True)

    with HammerMcp(exe=args.exe, headless=True, timeout=600) as h:
        def call(tool, **kwargs):
            return h.call_json(tool, kwargs)

        call("map_new")
        status = call("hammer_status")
        check(status["ready"], "Hammer ready headless")
        no_start = call("map_check")
        check(any(p["type_id"] == 0 for p in no_start["problems"]), "Hammer requirements check finds no player start")
        brushes = call("vmf_insert", vmf=box((0, 0, 0), (32, 32, 32)) + box((64, 0, 0), (96, 32, 32)))["ids"]
        check(len(brushes) == 2, "inserted two independent brushes")
        grouped = call("group_create", ids=brushes)
        gid = grouped["id"]
        groups = call("group_list")["groups"]
        check(any(g["id"] == gid and set(g["ids"]) == set(brushes) for g in groups), "group child readback")
        for o in call("object_get", ids=brushes, detail="full")["objects"]:
            check(o["parent"] == gid, "group assigned as brush parent")
        call("group_ignore", enabled=True)
        check(call("group_ignore")["enabled"], "ignore groups enabled")
        released = call("group_ungroup", ids=[gid])["ids"]
        check(set(released) == set(brushes), "ungroup releases exact objects even in ignore-groups mode")
        check(not call("group_list")["groups"], "group removed after ungroup")
        call("group_ignore", enabled=False)
        vg = call("visgroup_create", name="MCP Parent")["id"]
        child = call("visgroup_create", name="MCP Child", parent=vg, ids=[brushes[0]])["id"]
        roots = call("visgroup_list")["tree"]
        check(any(g["id"] == vg and any(c["id"] == child for c in g["children"]) for g in roots), "visgroup tree parent readback")
        call("visgroup_add", visgroup=child, ids=[brushes[1]])
        check(set(call("visgroup_members", visgroup="MCP Child")["ids"]) == set(brushes), "visgroup create/add membership")
        call("visgroup_set_visible", visgroup=child, visible=False)
        check(all(not o["visible"] for o in call("object_get", ids=brushes, detail="full")["objects"]), "hidden visgroup makes objects invisible")
        call("visgroup_set_visible", visgroup=child, visible=True)
        check(all(o["visible"] for o in call("object_get", ids=brushes, detail="full")["objects"]), "show visgroup restores object visibility")
        call("visgroup_remove", visgroup=child, ids=[brushes[1]])
        check(call("visgroup_members", visgroup=child)["ids"] == [brushes[0]], "visgroup remove membership")
        call("visgroup_rename", visgroup=child, name="MCP Renamed")
        check(call("visgroup_members", visgroup="MCP Renamed")["id"] == child, "visgroup renamed lookup")
        call("visgroup_delete", visgroup=child)
        call("visgroup_delete", visgroup=vg)
        check(not any(g["id"] in (vg, child) for g in call("visgroup_list")["visgroups"]), "visgroup deletion preserves objects")
        call("quickhide", ids=[brushes[0]])
        check(not call("object_get", ids=[brushes[0]], detail="full")["objects"][0]["visible"], "quickhide explicit object")
        call("quickhide_unhide")
        check(call("object_get", ids=[brushes[0]], detail="full")["objects"][0]["visible"], "quickhide unhide restores object")
        call("quickhide", ids=[brushes[0]], unselected=True)
        check(not call("object_get", ids=[brushes[1]], detail="full")["objects"][0]["visible"], "quickhide unselected")
        call("quickhide_unhide")
        call("selection_set", ids=[brushes[0]])
        call("quickhide", selection=True)
        check(not call("object_get", ids=[brushes[0]], detail="full")["objects"][0]["visible"], "quickhide current selection")
        call("quickhide_unhide")
        cordon = call("cordon_set", mins=[-512, -256, -128], maxs=[512, 256, 512], enabled=True)
        check(cordon == call("cordon_get") and cordon["enabled"], "cordon set/get exact readback")
        call("cordon_set", enabled=False)
        solid_result = call("solid_check", ids=brushes)
        check(solid_result["valid"], "Hammer solid integrity checks valid brushes")
        bad_id = call("vmf_insert", vmf=entity("mcp_unknown_entity", target="mcp_absent_target"))["ids"][0]
        bad = call("map_check")
        missing = [p for p in bad["problems"] if p["type_id"] == 3 and bad_id in p["ids"]]
        check(bool(missing), "map check finds missing target with object id")
        check(sum(bad["types"].values()) == bad["count"] == len(bad["problems"]) and "matched" not in bad,
              "map_check returns everything by default, with counts per type")
        brief = call("map_check", summary=True)
        check("problems" not in brief and brief["types"] == bad["types"], "map_check summary has counts only")
        only = call("map_check", types=["missing_target"])
        check(only["count"] == bad["count"] and only["matched"] == bad["types"]["missing_target"]
              and only["problems"] == [p for p in bad["problems"] if p["type"] == "missing_target"],
              "map_check type filter keeps the indices of the full list")
        pages = [call("map_check", limit=1, offset=i) for i in range(bad["count"] + 1)]
        check([p for page in pages for p in page["problems"]] == bad["problems"]
              and [page["truncated"] for page in pages] == [True] * (bad["count"] - 1) + [False, False],
              "map_check pages cover every problem once")
        for wrong in ({"types": ["nonsense"]}, {"limit": -1}, {"offset": -1}):
            check(h.call("map_check", wrong, check=False)[2], "map_check rejects %s" % wrong)
        fixed = call("map_check_fix", indices=[missing[0]["index"]])
        check(not any(p["type_id"] == 3 and bad_id in p["ids"] for p in fixed["problems"]), "map check fix removes missing target")
        check("target" not in call("object_get", ids=[bad_id], detail="full")["objects"][0]["keys"], "missing target key removed")
        call("undo")
        check(any(p["type_id"] == 3 and bad_id in p["ids"] for p in call("map_check")["problems"]), "map-check repair undo restores target")
        call("redo")
        check(not any(p["type_id"] == 3 and bad_id in p["ids"] for p in call("map_check")["problems"]), "map-check repair redo removes target")
        invalid = call("vmf_insert", vmf=box((128, 0, 0), (160, 32, 32), "mcp/definitely_missing_material"))["ids"][0]
        call("quickhide", ids=[invalid])
        check(not any(p["type_id"] == 4 and invalid in p["ids"] for p in call("map_check", visible_only=True)["problems"]), "visible-only map check skips hidden invalid brush")
        call("quickhide_unhide")
        texture_problems = call("map_check")["problems"]
        invalid_problem = next((p for p in texture_problems if p["type_id"] == 4 and invalid in p["ids"]), None)
        check(invalid_problem is not None, "Hammer detects invalid material with object id")
        repaired = call("map_check_fix", indices=[invalid_problem["index"]])
        check(not any(p["type_id"] == 4 and invalid in p["ids"] for p in repaired["problems"]), "Hammer's native texture fix repairs missing materials")
        check(call("entity_report")["counts"].get("mcp_unknown_entity") == 1, "entity report classname counts")
        call("map_close", discard_changes=True)
        call("map_new")
        call("vmf_insert", vmf=room())
        sealed = out / "sealed.vmf"
        call("map_save", path=str(sealed))
        dry = call("map_compile", preset="fast", dry_run=True, verbose=True)
        check(dry.get("dry_run", False), "compile dry-run returns plan")
        source_bin = Path(dry["stages"][0]["exe"]).parent
        source_game = Path(dry["game_dir"])
        configs = call("game_config_list")
        fgds = next(c["fgds"] for c in configs["configs"] if c["game_dir"].lower() == str(source_game).lower())
        compiled = call("map_compile", preset="fast", copy_to_game=False)
        check(compiled["success"] and compiled["bsp_exists"] and not compiled["leaked"], "sealed box vbsp/vvis/vrad_restir compile succeeds")
        check(sealed.with_suffix(".bsp").read_bytes()[:4] == b"VBSP", "real BSP header produced")
        check(sealed.with_suffix(".light").stat().st_size > 0, "second vrad_restir pass writes the .light file")
        check(Path(compiled["log"]).is_file(), "compile log retained")
        portals = call("portalfile_load")
        check(portals["count"] > 0, "portalfile load returns polygons")
        call("portalfile_unload")
        call("map_close", discard_changes=True)
        call("map_new")
        call("vmf_insert", vmf=room(leaky=True))
        leaky = out / "leaky.vmf"
        call("map_save", path=str(leaky))
        leaked = call("map_compile", preset="fast", copy_to_game=False)
        check(leaked["leaked"] and Path(leaked["pointfile"]).is_file(), "leaky map reports leak and pointfile")
        check(any(p["stage"] == "vbsp" and p["severity"] == "error" and "leak" in p["text"].lower()
                  for p in leaked["problems"]), "leak is returned as a structured compile problem")
        points = call("pointfile_load")
        check(points["count"] > 1 and all(len(p) == 3 for p in points["points"]), "Hammer pointfile load returns leak points")
        call("pointfile_unload")
        explicit = call("pointfile_load", path=leaked["pointfile"])
        check(explicit["count"] == points["count"], "explicit pointfile path readback")
        call("pointfile_unload")
        call("map_close", discard_changes=True)
        call("map_new")
        call("vmf_insert", vmf=room())
        call("map_save", path=str(out / "compiler_stops.vmf"))
        failed = call("map_compile", preset="fast", copy_to_game=False, vbsp_args=["-nosuchoption"])
        check(not failed["success"] and any("Its last output:\n" in p["text"] for p in failed["problems"]),
              "a compiler that stops without a recognizable message reports its last output")
        call("map_close", discard_changes=True)
    compile_regressions(args.exe, out, source_bin, source_game, fgds, check)
    print("all %d checks passed; compiler artifacts: %s" % (checks, out), flush=True)


if __name__ == "__main__":
    main()
