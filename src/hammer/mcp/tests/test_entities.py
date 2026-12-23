"""Exercise every entity/FGD/I/O/model tool against real headless Hammer.
Placement checks compare results, object/keyvalue readback and exact native VMF origins.

python test_entities.py --exe <game>/bin/x64/hammer_mcp.exe
Use --game to select a game configuration and --images to keep previews.
"""
import argparse
from decimal import Decimal
import os
import re
import struct
import tempfile
import zlib

from hammer_mcp_client import HammerMcp
from test_textures import png_pixels


def box_vmf():
    planes = [
        "(-32 32 32) (32 32 32) (32 -32 32)",
        "(-32 -32 -32) (32 -32 -32) (32 32 -32)",
        "(-32 32 32) (-32 -32 32) (-32 -32 -32)",
        "(32 32 -32) (32 -32 -32) (32 -32 32)",
        "(32 32 32) (-32 32 32) (-32 32 -32)",
        "(32 -32 -32) (-32 -32 -32) (-32 -32 32)",
    ]
    return 'solid {\n' + '\n'.join(
        'side { "plane" "%s" "material" "tools/toolsnodraw" '
        '"uaxis" "[1 0 0 0] 0.25" "vaxis" "[0 -1 0 0] 0.25" '
        '"lightmapscale" "16" }' % p for p in planes) + '\n}'


def assert_png(png, size):
    assert png[:8] == b"\x89PNG\r\n\x1a\n", "preview is not a PNG"
    assert struct.unpack(">II", png[16:24]) == (size, size), "incorrect preview dimensions"
    pos, compressed = 8, bytearray()
    while pos + 12 <= len(png):
        n = struct.unpack(">I", png[pos:pos + 4])[0]
        if png[pos + 4:pos + 8] == b"IDAT":
            compressed.extend(png[pos + 8:pos + 8 + n])
        pos += n + 12
    raw = zlib.decompress(compressed)
    assert len(set(raw)) > 16, "preview is blank or nearly uniform"


def assert_error(h, name, arguments, message):
    texts, _, error = h.call(name, arguments, check=False)
    assert error and message.lower() in "\n".join(texts).lower(), (name, texts)


def assert_paging(h, name, arguments):
    first = h.call_json(name, {**arguments, "limit": 1})
    second = h.call_json(name, {**arguments, "limit": 1, "offset": 1})
    both = h.call_json(name, {**arguments, "limit": 2})
    assert set(first) == {"total", "offset", "results", "truncated"}, first
    assert first["total"] >= 2 and first["offset"] == 0 and first["truncated"], first
    assert second["offset"] == 1 and first["total"] == second["total"], second
    assert both["results"] == first["results"] + second["results"], (first, second, both)
    empty = h.call_json(name, {**arguments, "offset": first["total"]})
    assert empty["results"] == [] and not empty["truncated"], empty
    assert_error(h, name, {**arguments, "offset": -1}, "offset")


def assert_placement(h, placed, expected):
    assert placed["origin"] == expected, (placed, expected)
    stored = h.call_json("object_get", {"ids": [placed["id"]], "detail": "full"})["objects"][0]
    assert stored["origin"] == expected, (stored, expected)
    exact = [Decimal(str(value)) for value in expected]
    if "origin" in stored["keys"]:
        assert [Decimal(value) for value in stored["keys"]["origin"].split()] == exact, stored
    vmf = h.call_json("vmf_export", {"ids": [placed["id"]]})["vmf"]
    origins = re.findall(r'"origin"\s+"([^"]+)"', vmf)
    assert origins and all([Decimal(value) for value in origin.split()] == exact for origin in origins), vmf
    if expected[2] == 0:
        assert all(not Decimal(origin.split()[2]).is_signed() for origin in origins), vmf


def placement_regressions(h, model):
    h.call("brush_create_box", {"mins": [448, -64, -16], "maxs": [576, 64, 0], "material": "tools/toolsnodraw"})
    # PlayerClass has no size(...); its studio helper is not the player's feet.
    # The teleport destination also exercises PlayerClass ancestry without an info_player_* name.
    for classname in ("info_player_start", "info_teleport_destination"):
        definition = h.call_json("entity_class_info", {"classname": classname, "detail": "full"})
        if classname == "info_teleport_destination":
            assert "PlayerClass" in definition["bases"], definition
        angles = [25, 45, 15] if "bounds" not in definition else [0, 45, 0]
        for placement in ({"origin": [512, 0, 0], "align": "bottom"},
                          {"origin": [512, 0, 256], "drop_to_floor": True},
                          {"origin": [512, 0, 256], "align": "bottom", "drop_to_floor": True}):
            created = h.call_json("entity_create", {"classname": classname, "angles": angles, **placement})
            assert_placement(h, created, [512, 0, 0])
            placed = h.call_json("model_place", {"classname": classname, "model": model, "angles": angles, **placement})
            assert_placement(h, placed, [512, 0, 0])
    overridden = h.call_json("entity_create", {"classname": "info_player_start", "origin": [4096, 4096, 256],
                              "keyvalues": {"origin": "512 0 256", "angles": "0 90 0"}, "drop_to_floor": True})
    assert_placement(h, overridden, [512, 0, 0])

    # An explicitly sized class wins over both its fixed studio helper and an explicit model.
    sized = h.call_json("entity_class_info", {"classname": "env_beverage", "detail": "full"})
    assert sized["bounds"] == {"mins": [-4, -4, -4], "maxs": [4, 4, 4]}, sized
    for placement in ({"origin": [512, 0, 0], "align": "bottom"},
                      {"origin": [512, 0, 256], "drop_to_floor": True}):
        created = h.call_json("entity_create", {"classname": "env_beverage", **placement})
        assert_placement(h, created, [512, 0, 4])
        created = h.call_json("entity_create", {"classname": "env_beverage", "keyvalues": {"model": model}, **placement})
        assert_placement(h, created, [512, 0, 4])
        placed = h.call_json("model_place", {"classname": "env_beverage", "model": model, **placement})
        assert_placement(h, placed, [512, 0, 4])
    rotated = h.call_json("model_place", {"classname": "env_beverage", "model": model,
                          "origin": [512, 0, 0], "angles": [0, 0, 45], "align": "bottom"})
    assert_placement(h, rotated, [512, 0, 5.657])

    # Snapping changes the actual origin, not merely the three-decimal result rendering.
    for supplied, expected in ((8.0096, 8), (8.0106, 8.011), (8.12345, 8.123),
                               (-8.0096, -8), (-8.0106, -8.011), (-8.12345, -8.123), (-0.0096, 0)):
        created = h.call_json("entity_create", {"classname": "info_player_start",
                              "origin": [512, 0, supplied], "align": "bottom"})
        assert_placement(h, created, [512, 0, expected])
        placed = h.call_json("model_place", {"classname": "info_player_start", "model": model,
                             "origin": [512, 0, supplied], "align": "bottom"})
        assert_placement(h, placed, [512, 0, expected])
    print("ok: real player feet, FGD-size precedence, rotated size and exact snapped result/stored/VMF origins")


def compile_props(h, directory, static_model, physics_model):
    h.call("map_close", {"discard_changes": True})
    h.call("map_new")
    # Sealed, tiny room: avoids leaks hiding VBSP's model validation.
    for mins, maxs in [
        ([-528, -528, -16], [528, 528, 0]),
        ([-528, -528, 512], [528, 528, 528]),
        ([-528, -528, 0], [-512, 528, 512]),
        ([512, -528, 0], [528, 528, 512]),
        ([-512, -528, 0], [512, -512, 512]),
        ([-512, 512, 0], [512, 528, 512]),
    ]:
        h.call("brush_create_box", {"mins": mins, "maxs": maxs, "material": "tools/toolsnodraw"})
    h.call("entity_create", {"classname": "info_player_start", "origin": [0, 0, 32]})
    for model, x in [(static_model, -200), (physics_model, 200)]:
        h.call("model_place", {"model": model, "origin": [x, 0, 256], "drop_to_floor": True})
    compiled = h.call_json("map_compile", {
        "map": os.path.join(directory, "entity_props.vmf"), "preset": "fast",
        "run_vis": False, "run_rad": False, "copy_to_game": False,
    })
    assert compiled["success"], compiled
    with open(compiled["log"], encoding="utf-8", errors="replace") as f:
        log = f.read().lower()
    assert "must be used on a dynamic entity" not in log, log
    assert "error loading studio model" not in log and "no prop_static" not in log, log
    print("ok: fast tiny-map VBSP compile, no dynamic-entity/static-prop deletion errors:", compiled["log"])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe")
    ap.add_argument("--game", help="Game configuration name or directory; default: the first one.")
    ap.add_argument("--images", default=os.path.join(tempfile.gettempdir(), "hammer_mcp_entities"))
    ap.add_argument("--log")
    args = ap.parse_args()
    with HammerMcp(exe=args.exe, headless=True, extra_args=["--game", args.game] if args.game else [], log_file=args.log) as h:
        h.call("map_new")
        classes = h.call_json("entity_classes", {"query": "info_player_start", "type": "point", "limit": 10})
        assert any(c["classname"] == "info_player_start" for c in classes["results"]), classes
        solid_classes = h.call_json("entity_classes", {"query": "func_detail", "type": "solid", "limit": 1})
        assert solid_classes["results"][0]["classname"] == "func_detail", solid_classes
        assert_paging(h, "entity_classes", {"type": "point"})
        assert classes["offset"] == 0 and not classes["truncated"], classes
        assert len(h.call_json("entity_classes")["results"]) == 50
        player_def = h.call_json("entity_class_info", {"classname": "info_player_start", "detail": "full"})
        assert player_def["type"] == "point" and player_def["helpers"], player_def
        summary_def = h.call_json("entity_class_info", {"classname": "light"})
        assert "helpers" not in summary_def and "description" not in summary_def, summary_def
        assert all(set(k) == {"key", "type"} for k in summary_def["keys"]), summary_def
        light_def = h.call_json("entity_class_info", {"classname": "light", "detail": "full"})
        assert any(k["key"] == "_light" for k in light_def["keys"]), light_def
        assert any(k["key"] == "spawnflags" and k.get("items") for k in light_def["keys"]), light_def
        print("ok: real FGD classes, inherited keys, spawnflags and helpers")

        player = h.call_json("entity_create", {"classname": "info_player_start", "origin": [16, 32, 64], "angles": [0, 90, 0], "keyvalues": {"targetname": "mcp_spawn"}, "detail": "full"})
        pid = player["id"]
        assert player["origin"] == [16, 32, 64] and player["helpers"], player
        assert player["keyvalues"]["angles"] == "0 90 0", player
        summary = h.call_json("entity_find", {"targetname": "mcp_spawn"})["results"][0]
        assert summary["id"] == pid and summary["targetname"] == "mcp_spawn" and summary["origin"] == [16, 32, 64], summary
        assert "keyvalues" not in summary and "helpers" not in summary and "model" in summary, summary
        assert h.call_json("entity_find", {"targetname": ""})["total"] == 0
        assert h.call_json("entity_find", {"classname": ""})["total"] == 0
        h.call("undo")
        assert h.call_json("entity_find", {"targetname": "mcp_spawn"})["total"] == 0
        h.call("redo")
        player = h.call_json("entity_find", {"targetname": "mcp_spawn", "detail": "full"})["results"][0]
        pid = player["id"]
        assert player["origin"] == [16, 32, 64] and player["helpers"], player
        print("ok: player creation/helper/origin/angles readback and undo/redo")

        light = h.call_json("entity_create", {"classname": "light", "origin": [64, 64, 128], "keyvalues": {"targetname": "mcp_light", "_light": "255 200 100 300"}, "spawnflags": 1, "detail": "full"})
        lid = light["id"]
        assert light["helpers"] and light["keyvalues"]["_light"] == "255 200 100 300", light
        assert light["spawnflags"] == 1, light
        flag = next(k for k in light_def["keys"] if k["key"] == "spawnflags")["items"][0]
        updated = h.call_json("entity_set", {"id": lid, "keyvalues": {"_light": "100 150 255 500", "mcp_temp": True}, "spawnflags": [flag["caption"]], "detail": "full"})
        assert updated["keyvalues"]["mcp_temp"] == "1" and updated["spawnflags"] == int(flag["value"]), updated
        updated = h.call_json("entity_set", {"id": lid, "remove_keys": ["mcp_temp"], "detail": "full"})
        assert "mcp_temp" not in updated["keyvalues"], updated
        origin_before = h.call_json("entity_find", {"classname": "light", "key": "_light", "value": "100 150 255 500"})["results"][0]["origin"]
        texts, _, err = h.call("entity_set", {"id": lid, "keyvalues": {"origin": "999 999 999"}}, check=False)
        assert err and "objects_transform" in texts[0], texts
        texts, _, err = h.call("entity_set", {"id": lid, "remove_keys": ["origin"]}, check=False)
        assert err, texts
        assert h.call_json("entity_find", {"classname": "light", "key": "_light", "value": "100 150 255 500"})["results"][0]["origin"] == origin_before
        h.call("undo")
        assert h.call_json("entity_find", {"key": "mcp_temp", "value": "1"})["total"] == 1
        h.call("redo")
        assert h.call_json("entity_find", {"classname": "light", "key": "mcp_temp"})["total"] == 0
        world = h.call_json("entity_set", {"id": "worldspawn", "keyvalues": {"skyname": "sky_day01_01", "message": "mcp_world_edited"}, "detail": "full"})
        assert world["classname"] == "worldspawn" and world["keyvalues"]["skyname"] == "sky_day01_01", world
        h.call("undo")
        assert "mcp_world_edited" not in h.call_json("vmf_export", {"all": True})["vmf"]
        h.call("redo")
        assert "mcp_world_edited" in h.call_json("vmf_export", {"all": True})["vmf"]
        print("ok: light keyvalues, flag captions, removal/undo and worldspawn")

        relay = h.call_json("entity_create", {"classname": "logic_relay", "origin": [0, 0, 0], "keyvalues": {"targetname": "mcp_relay"}})
        rid = relay["id"]
        io = h.call_json("entity_io_add", {"id": rid, "output": "OnTrigger", "target": "mcp_light", "input": "TurnOn", "parameter": "", "delay": 0.25, "times_to_fire": 1})
        assert io["index"] == 0 and io["outputs_count"] == 1 and "outputs" not in io, io
        listed = h.call_json("entity_io_list", {"id": rid})
        assert listed["outputs"][0]["target"] == "mcp_light", listed
        assert listed["outputs"][0]["delay"] == 0.25, listed
        assert_paging(h, "entity_find", {})
        incoming = h.call_json("entity_io_list", {"id": lid})
        assert incoming["incoming"][0]["source_id"] == rid, incoming
        h.call("undo")
        assert h.call_json("entity_io_list", {"id": rid})["outputs"] == []
        h.call("redo")
        assert len(h.call_json("entity_io_list", {"id": rid})["outputs"]) == 1
        removed = h.call_json("entity_io_remove", {"id": rid, "filters": {"output": "OnTrigger", "target": "mcp_light", "input": "TurnOn", "delay": 0.25, "times_to_fire": 1}})
        assert removed["removed"] == 1 and removed["outputs_count"] == 0 and "outputs" not in removed, removed
        h.call("undo")
        assert len(h.call_json("entity_io_list", {"id": rid})["outputs"]) == 1
        h.call("redo")
        assert h.call_json("entity_io_list", {"id": rid})["outputs"] == []
        h.call_json("entity_io_add", {"id": rid, "output": "OnTrigger", "target": "mcp_light", "input": "TurnOff"})
        assert h.call_json("entity_io_remove", {"id": rid, "filters": {}})["removed"] == 1
        h.call_json("entity_io_add", {"id": rid, "output": "OnTrigger", "target": "mcp_light", "input": "TurnOn", "delay": 50.1})
        assert h.call_json("entity_io_remove", {"id": rid, "filters": {"delay": 50.1}})["removed"] == 1
        print("ok: output add/list/incoming/filter removal/all removal and undo/redo")

        sid = h.call_json("vmf_insert", {"vmf": box_vmf()})["ids"][0]
        tied = h.call_json("brush_to_entity", {"ids": [sid], "classname": "func_detail", "keyvalues": {"targetname": "mcp_detail"}})
        eid = tied["id"]
        assert tied["classname"] == "func_detail" and sid in tied["children"], tied
        solid = h.call_json("object_get", {"ids": [sid], "detail": "full"})["objects"][0]
        assert solid["parent"] == eid and len(solid["faces"]) == 6, solid
        # Native auto-visgroup purge visits consumed ttCreate/ttCopy history entries.
        # Their intentionally nulled pointers must be ignored by history cleanup.
        h.call("undo")
        assert h.call_json("entity_find", {"targetname": "mcp_detail"})["total"] == 0
        assert h.call_json("object_get", {"ids": [sid]})["objects"][0]["parent"] == world["id"]
        h.call("redo")
        assert h.call_json("entity_find", {"targetname": "mcp_detail"})["results"][0]["id"] == eid
        untied = h.call_json("entity_to_world", {"ids": [eid]})
        assert sid in untied["ids"], untied
        assert h.call_json("entity_find", {"classname": "func_detail", "targetname": "mcp_detail"})["total"] == 0
        solid = h.call_json("object_get", {"ids": [sid], "detail": "full"})["objects"][0]
        assert solid["parent"] == world["id"], solid
        h.call("undo")
        assert h.call_json("entity_find", {"targetname": "mcp_detail"})["total"] == 1
        h.call("redo")
        assert h.call_json("entity_find", {"targetname": "mcp_detail"})["total"] == 0
        print("ok: func_detail tie/untie, face/parent readback and undo/redo")

        models = h.call_json("model_search", {"query": "car005a", "folder": "models/props_vehicles", "limit": 10, "details": True})
        assert models["results"], models
        assert_paging(h, "model_search", {"folder": "props_c17"})
        compact_models = h.call_json("model_search", {"folder": "props_c17"})
        assert len(compact_models["results"]) == 50 and all(set(m) == {"model"} for m in compact_models["results"]), compact_models
        model = "models/props_vehicles/car005a.mdl"
        info = h.call_json("model_info", {"model": model, "detail": "full"})
        assert model in [m["model"] for m in models["results"]], models
        assert info["model"] == model and info["bones"] > 0 and info["skins"] >= 1 and info["materials"], info
        assert info["static_prop_capable"] and info["recommended_classname"] == "prop_static", info
        assert models["results"][0]["static_prop_capable"] and "has_physics" in models["results"][0], models
        assert all(lo < hi for lo, hi in zip(info["bounds"]["mins"], info["bounds"]["maxs"])), info
        assert "materials" not in h.call_json("model_info", {"model": model})
        prop = h.call_json("model_place", {"model": model, "origin": [128, 0, 32], "angles": [0, 45, 0], "skin": 0, "keyvalues": {"targetname": "mcp_prop"}})
        assert prop["classname"] == "prop_static", prop
        prop_read = h.call_json("entity_find", {"classname": "prop_static", "targetname": "mcp_prop", "detail": "full"})["results"][0]
        assert prop_read["keyvalues"]["model"].lower() == model and prop_read["helpers"], prop_read
        assert prop_read["origin"] == [128, 0, 32], prop_read
        assert prop_read["keyvalues"]["angles"] == "0 45 0" and prop_read["keyvalues"]["skin"] == "0", prop_read
        h.call("undo")
        assert h.call_json("entity_find", {"targetname": "mcp_prop"})["total"] == 0
        h.call("redo")
        assert h.call_json("entity_find", {"targetname": "mcp_prop"})["total"] == 1
        capture = {"view": "3d", "fit": [prop["id"]], "width": 256, "height": 256, "mode": "textured", "show_selection": False}
        _, before_helpers, _ = h.call("view_capture", capture)
        assert_png(before_helpers[0][1], 256)
        prop_read = h.call_json("entity_find", {"targetname": "mcp_prop", "detail": "full"})["results"][0]
        old_helper_ids = {helper["id"] for helper in prop_read["helpers"]}
        changed_prop = h.call_json("entity_set", {"id": prop["id"], "keyvalues": {"classname": "prop_dynamic"}, "detail": "full"})
        studio_helpers = [helper for helper in changed_prop["helpers"] if helper["class"] == "CMapStudioModel"]
        assert changed_prop["classname"] == "prop_dynamic" and changed_prop["model"] == model and studio_helpers, changed_prop
        assert any(helper["id"] not in old_helper_ids for helper in studio_helpers), changed_prop
        helper_geometry = h.call_json("object_get", {"ids": [studio_helpers[0]["id"]], "detail": "full"})["objects"][0]
        assert helper_geometry["bounds"]["maxs"][0] - helper_geometry["bounds"]["mins"][0] > 50, helper_geometry
        _, after_helpers, _ = h.call("view_capture", capture)
        assert_png(after_helpers[0][1], 256)
        before_pixels = png_pixels(before_helpers[0][1])[3]
        after_pixels = png_pixels(after_helpers[0][1])[3]
        before_colors = {before_pixels[i:i + 3] for i in range(0, len(before_pixels), 3)}
        after_colors = {after_pixels[i:i + 3] for i in range(0, len(after_pixels), 3)}
        assert len(after_colors) > 64 and len(after_colors) >= len(before_colors) * 0.8, "recreated helper rendered a box instead of the textured model"

        incapable = "models/props_vehicles/tire001c_car.mdl"
        for filename in [incapable, "models/props_c17/oildrum001.mdl"]:
            metadata = h.call_json("model_info", {"model": filename})
            assert not metadata["static_prop_capable"] and metadata["has_physics"], metadata
            assert metadata["recommended_classname"] == "prop_physics_multiplayer", metadata
            if filename == incapable:
                assert metadata["studio_static_prop"], metadata  # prop_data disallows static use despite the studio flag
        assert_error(h, "model_place", {"model": incapable, "origin": [0, 0, 0], "classname": "prop_static"}, "$staticprop")
        physics = h.call_json("model_place", {"model": incapable, "origin": [0, 0, 128]})
        assert physics["classname"] == "prop_physics_multiplayer", physics
        nonphysics_model = "models/extras/info_speech.mdl"
        nonphysics_info = h.call_json("model_info", {"model": nonphysics_model})
        assert not nonphysics_info["static_prop_capable"] and not nonphysics_info["has_physics"], nonphysics_info
        assert nonphysics_info["recommended_classname"] == "prop_dynamic", nonphysics_info
        nonphysics_prop = h.call_json("model_place", {"model": nonphysics_model, "origin": [256, 256, 128]})
        assert nonphysics_prop["classname"] == "prop_dynamic", nonphysics_prop
        floor_top = 32  # box_vmf's world solid, restored by the tie/untie regression above
        for classname in ("prop_static", "prop_dynamic", "prop_physics_multiplayer"):
            assert "bounds" not in h.call_json("entity_class_info", {"classname": classname, "detail": "full"}), classname
        tire_info = h.call_json("model_info", {"model": incapable})
        bottom_z = tire_info["bounds"]["mins"][2]
        aligned = h.call_json("model_place", {"model": incapable, "origin": [0, 0, floor_top], "align": "bottom"})
        assert abs(aligned["origin"][2] + bottom_z - floor_top) < 0.011, aligned
        assert_placement(h, aligned, aligned["origin"])
        dropped = h.call_json("model_place", {"model": incapable, "origin": [0, 0, 256], "drop_to_floor": True})
        assert abs(dropped["origin"][2] + bottom_z - floor_top) < 0.011, dropped
        assert_placement(h, dropped, dropped["origin"])
        rotated = h.call_json("model_place", {"model": incapable, "origin": [0, 0, 256], "angles": [0, 0, 90], "drop_to_floor": True})
        assert abs(rotated["origin"][2] + tire_info["bounds"]["mins"][1] - floor_top) < 0.011, rotated
        assert_placement(h, rotated, rotated["origin"])
        for placement in [{"align": "bottom", "origin": [0, 0, floor_top]}, {"drop_to_floor": True, "origin": [0, 0, 256]}]:
            entity_prop = h.call_json("entity_create", {"classname": "prop_physics_multiplayer", "keyvalues": {"model": incapable}, **placement})
            assert abs(entity_prop["origin"][2] + bottom_z - floor_top) < 0.011, entity_prop
            assert_placement(h, entity_prop, entity_prop["origin"])
            assert "keyvalues" not in entity_prop and "helpers" not in entity_prop, entity_prop
        placement_regressions(h, incapable)
        assert_error(h, "model_place", {"model": model, "origin": [4096, 4096, 128], "drop_to_floor": True}, "no world-brush surface")
        assert_error(h, "entity_create", {"classname": "prop_dynamic", "origin": [4096, 4096, 128], "keyvalues": {"model": incapable}, "drop_to_floor": True}, "no world-brush surface")
        print("ok: static/physics capabilities, auto class, forced-static rejection, helper recreation, bottom alignment and floor trace")
        _, images, _ = h.call("model_preview", {"model": model, "skin": 0, "angles": [0, 25, 0], "size": 256})
        assert len(images) == 1 and images[0][0] == "image/png", images
        assert_png(images[0][1], 256)
        os.makedirs(args.images, exist_ok=True)
        image_path = os.path.join(args.images, "model_preview.png")
        with open(image_path, "wb") as f:
            f.write(images[0][1])
        print("ok: model search/info/place/helpers/undo and nonblank preview:", image_path)
        with tempfile.TemporaryDirectory(prefix="hammer_mcp_entity_compile_") as directory:
            compile_props(h, directory, model, incapable)
        h.call("map_close", {"discard_changes": True})
    print("All entity/model integration assertions passed")


if __name__ == "__main__":
    main()
