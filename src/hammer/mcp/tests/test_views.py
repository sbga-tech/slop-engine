"""Real Hammer camera/view/capture regression test.

python test_views.py --exe <game>/bin/x64/hammer_mcp.exe
python test_views.py --exe <game>/bin/x64/hammer_mcp.exe --normal

Default is headless; --normal performs one short visible-window capture check.
Images are saved to %TEMP%/hammer_mcp_views for visual inspection.
"""
import argparse
import ctypes
from ctypes import wintypes
import json
import math
import os
import shutil
import tempfile

from hammer_mcp_client import HammerMcp, McpError, on_hammer_desktop
from test_textures import box_vmf, png_pixels, png_size, vec_approx

OUT_DIR = os.path.join(tempfile.gettempdir(), "hammer_mcp_views")


def check_image(h, name, args, expected, filename, min_colors=4):
    texts, images, _ = h.call(name, args)
    assert len(images) == 1 and images[0][0] == "image/png", (name, images)
    png = images[0][1]
    assert png_size(png) == expected, (png_size(png), expected)
    w, height, channels, pixels = png_pixels(png)
    colors = {pixels[i:i + 3] for i in range(0, len(pixels), channels * 17)}
    with open(os.path.join(OUT_DIR, filename), "wb") as f:
        f.write(png)
    assert len(colors) >= min_colors, f"{filename}: empty/flat render ({len(colors)} colors)"
    metadata = json.loads(texts[0])
    if metadata.get("composite"):
        for panel in metadata["panels"]:
            x, y, pw, ph = panel["rect"]
            panel_colors = {
                pixels[((y + row) * w + x + col) * channels:((y + row) * w + x + col) * channels + 3]
                for row in range(ph) for col in range(0, pw, 7)
            }
            assert len(panel_colors) > 3, f"{filename}: {panel.get('type', panel.get('view'))} panel is empty/flat ({len(panel_colors)} colors)"
    print(f"ok: {filename} {w}x{height}, {len(colors)} sampled colors")
    return metadata, pixels


def expect_error(h, name, args, fragment):
    try:
        h.call(name, args)
    except McpError as e:
        assert fragment in str(e), str(e)
    else:
        raise AssertionError(f"{name} accepted invalid arguments {args}")


def assert_bounds_in_frame(meta, width, height):
    camera = meta["camera"]
    forward = camera["forward"]
    # Hammer's zero-roll camera basis: world Z determines vertical, even at oblique angles.
    right = [-forward[1], forward[0], 0]
    norm = math.hypot(*right[:2])
    right = [x / norm for x in right]
    up = [right[1] * forward[2], -right[0] * forward[2],
          right[0] * forward[1] - right[1] * forward[0]]
    tan_h = math.tan(math.radians(camera["fov"]) / 2)
    bounds = meta["fit_bounds"]
    projected = []
    for x in (bounds["mins"][0], bounds["maxs"][0]):
        for y in (bounds["mins"][1], bounds["maxs"][1]):
            for z in (bounds["mins"][2], bounds["maxs"][2]):
                delta = [a - b for a, b in zip((x, y, z), camera["position"])]
                depth = sum(a * b for a, b in zip(delta, forward))
                assert depth > 0, (meta, delta)
                assert abs(sum(a * b for a, b in zip(delta, right))) <= depth * tan_h + 1, meta
                assert abs(sum(a * b for a, b in zip(delta, up))) <= depth * tan_h * height / width + 1, meta
                projected.append((sum(a * b for a, b in zip(delta, right)) / (depth * tan_h),
                                  sum(a * b for a, b in zip(delta, up)) / (depth * tan_h * height / width)))
    return tuple((max(p[axis] for p in projected) - min(p[axis] for p in projected)) / 2 for axis in (0, 1))


def overview_fill(meta, pixels, width, height):
    """Overview frames objects individually (tall props must not shrink the map), so the union box may
    legitimately exceed the frame. Check the reported per-object fill and the rendered content extent."""
    fill = meta["fit_fill"]
    assert all(0 < f <= 1.001 for f in fill) and max(fill) >= 0.8, meta
    channels = len(pixels) // (width * height)
    xs, ys = [], []
    for y in range(0, height, 2):
        row = y * width * channels
        for x in range(0, width, 2):
            p = pixels[row + x * channels:row + x * channels + 3]
            if max(p) > 12:
                xs.append(x)
                ys.append(y)
    assert xs, "overview rendered nothing"
    content = ((max(xs) - min(xs)) / width, (max(ys) - min(ys)) / height)
    assert max(content) >= 0.6, (content, meta)
    return fill


def check_capture_visibility(h):
    """3D helper/entity filters are scoped, independent options on both capture endpoints."""
    h.call("map_new")
    tools = {tool["name"]: tool for tool in h.tools()}
    for endpoint in ("view_capture", "view_capture_all"):
        schema = tools[endpoint]["inputSchema"]
        for option in ("hide_helpers", "hide_entities"):
            assert schema["properties"][option]["type"] == "boolean", (endpoint, schema)
            assert option not in schema.get("required", []), (endpoint, schema)
            expect_error(h, endpoint, {option: "yes"}, option)

    h.call("vmf_insert", {"vmf": box_vmf(-1024, -1024, -16, 1024, 3072, 0,
                                          material="dev/dev_measuregeneric01b"), "select": False})
    fixtures = []
    for classname, origin, helper_class in (
            ("info_player_start", [-512, 0, 32], "CMapStudioModel"),
            ("light", [0, 0, 32], "CMapSprite"),
            ("info_null", [512, 0, 32], "CMapAlignedBox")):
        entity = h.call_json("entity_create", {"classname": classname, "origin": origin, "detail": "full"})
        assert any(helper["class"] == helper_class for helper in entity["helpers"]), entity
        assert not entity["keyvalues"].get("model"), entity
        fixtures.append(entity)
    prop = h.call_json("model_place", {"model": "models/props_c17/oildrum001.mdl",
                                       "classname": "auto", "origin": [0, 2048, 0]})
    prop_id = prop["id"]
    hidden = h.call_json("entity_create", {"classname": "info_target", "origin": [0, -512, 32], "detail": "full"})
    h.call("quickhide", {"ids": [hidden["id"]]})
    ids = [entity["id"] for entity in fixtures] + [prop_id]
    h.call("selection_set", {"ids": ids})
    selected = h.call_json("selection_get")
    before_map = h.call_json("vmf_export", {"all": True})
    before_views = h.call_json("views_list", {"detail": "full"})
    visibility_ids = ids + [hidden["id"]] + [
        helper["id"] for entity in fixtures + [hidden] for helper in entity["helpers"]]
    before_objects = h.call_json("object_get", {"ids": visibility_ids, "detail": "full"})
    shot = {"width": 320, "height": 240, "show_selection": False}
    for entity in fixtures:
        name = entity["classname"]
        args = {**shot, "fit": [entity["id"]]}
        _, visible = check_image(h, "view_capture", args, (320, 240), name + "_helper.png")
        _, clean = check_image(h, "view_capture", {**args, "hide_helpers": True},
                               (320, 240), name + "_helper_hidden.png", min_colors=1)
        assert sum(a != b for a, b in zip(visible, clean)) > 100, name + " helper remained visible"
        _, restored = check_image(h, "view_capture", args, (320, 240), name + "_helper_restored.png")
        assert restored == visible, name + " helper visibility was not restored"

    # Nothing else is in front of this camera: removing only editor helpers must leave
    # the actual studio prop pixel-for-pixel intact; hide_entities must remove it.
    args = {**shot, "fit": [prop_id]}
    _, modeled = check_image(h, "view_capture", args, (320, 240), "prop_with_helpers.png")
    _, retained = check_image(h, "view_capture", {**args, "hide_helpers": True},
                              (320, 240), "prop_without_helpers.png")
    _, removed = check_image(h, "view_capture", {**args, "hide_entities": True},
                             (320, 240), "prop_without_entities.png", min_colors=1)
    _, removed_both = check_image(h, "view_capture", {**args, "hide_helpers": True, "hide_entities": True},
                                  (320, 240), "prop_without_both.png", min_colors=1)
    assert retained == modeled, "hide_helpers removed a studio prop"
    assert sum(a != b for a, b in zip(retained, removed)) > 100, "hide_entities retained a studio prop"
    assert removed_both == removed, "hide_helpers overrode hide_entities"

    # Non-composite captures expose each panel independently: these flags affect only 3D.
    all_args = {**shot, "fit": ids, "composite": False, "detail": "full"}
    panels = {}
    for option in (None, "hide_helpers", "hide_entities"):
        texts, images, _ = h.call("view_capture_all", {**all_args, **({option: True} if option else {})})
        meta = json.loads(texts[0])
        assert len(images) == len(meta["panels"]) == 4, meta
        assert meta["panels"][0]["render_mode"] == "textured_shaded", meta
        assert all(mime == "image/png" and png_size(data) == (320, 240) for mime, data in images), images
        panels[option] = [png_pixels(data)[3] for _, data in images]
    assert panels[None][0] != panels["hide_helpers"][0], "view_capture_all did not hide helpers"
    assert panels["hide_helpers"][0] != panels["hide_entities"][0], "view_capture_all removed props with helpers"
    assert panels[None][1:] == panels["hide_helpers"][1:] == panels["hide_entities"][1:], "3D filters changed 2D panels"
    _, restored_images, _ = h.call("view_capture_all", all_args)
    assert [png_pixels(data)[3] for _, data in restored_images] == panels[None], "view_capture_all visibility persisted"

    # Overview still opts into only its original tools/selection defaults, not these filters.
    for endpoint in ("view_capture", "view_capture_all"):
        overview = {"preset": "overview", "fit": ids, "width": 640, "height": 480}
        _, default_images, _ = h.call(endpoint, overview)
        _, explicit_images, _ = h.call(endpoint, {**overview, "hide_helpers": False, "hide_entities": False})
        _, clean_images, _ = h.call(endpoint, {**overview, "hide_helpers": True})
        assert default_images == explicit_images, endpoint + " overview enabled a visibility filter"
        assert default_images != clean_images, endpoint + " overview ignored hide_helpers"
        expect_error(h, endpoint, {"width": 32768, "hide_helpers": True, "hide_entities": True}, "out of range")

    assert h.call_json("object_get", {"ids": visibility_ids, "detail": "full"}) == before_objects, "capture changed object visibility"
    assert h.call_json("views_list", {"detail": "full"}) == before_views, "capture changed view state"
    assert h.call_json("selection_get") == selected, "capture changed selection"
    assert h.call_json("vmf_export", {"all": True}) == before_map, "capture changed the map"
    h.call("map_close", {"discard_changes": True})
    print("ok: helper models/icons/boxes hidden, props retained, both capture endpoints restore visibility")

def toggle_maximized_pane(h):
    """Route the non-menu CChildFrame command without changing the public command tool."""
    user32 = ctypes.WinDLL("user32", use_last_error=True)
    callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.GetParent.argtypes = [wintypes.HWND]
    user32.GetParent.restype = wintypes.HWND
    user32.GetDlgCtrlID.argtypes = [wintypes.HWND]
    user32.SendMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    user32.EnumChildWindows.argtypes = [wintypes.HWND, callback, wintypes.LPARAM]
    frames = []

    @callback
    def child(hwnd, _):
        parent = user32.GetParent(hwnd)
        if user32.GetDlgCtrlID(hwnd) == 0xE900 and parent and user32.GetDlgCtrlID(parent) == 0xE900:
            frames.append(user32.GetParent(parent))
        return True

    def toggle(windows):
        for window in windows:
            user32.EnumChildWindows(window, child, 0)
        if frames:
            user32.SendMessageW(frames[0], 0x0111, 32889, 0)

    on_hammer_desktop(h.hammer_pid(), toggle)
    assert frames, "could not locate Hammer's CChildFrame splitter"



def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe")
    ap.add_argument("--normal", action="store_true")
    ap.add_argument("--overview-map", help="Also test overview on a temporary copy of this VMF.")
    args = ap.parse_args()
    os.makedirs(OUT_DIR, exist_ok=True)
    with HammerMcp(exe=args.exe, headless=not args.normal, timeout=120) as h:
        h.call("map_new")
        ids = []
        for coords, material in [((-96, -64, 0, 96, 64, 96), "dev/dev_measuregeneric01b"),
                                 ((100, -32, 0, 164, 48, 160), "dev/dev_measurewall01a")]:
            ids += h.call_json("vmf_insert", {"vmf": box_vmf(*coords, material=material), "select": False})["ids"]
            if not args.normal and len(ids) == 1:
                # First readback, immediately after map_new + one vmf_insert; no priming 2D render.
                check_image(h, "view_capture_all", {"width": 800, "height": 600, "fit": ids,
                                                    "mode": "textured", "show_selection": False},
                            (800, 600), "first_composite.png")
        views = h.call_json("views_list")
        kinds = {v["type"] for v in views["views"]}
        assert {"3d", "top", "front", "side"} <= kinds, views
        assert all(n >= 480 for n in views["max_capture_size"]), views
        assert all("camera" not in v and "axes" not in v for v in views["views"]), views
        full_views = h.call_json("views_list", {"detail": "full"})
        assert any("camera" in v for v in full_views["views"])
        check_image(h, "view_capture", {"fit": ids}, (800, 500), "default_size.png")
        # Maximise the active pane using Hammer's splitter command (not an MDI maximize).
        toggle_maximized_pane(h)
        maximized = h.call_json("views_list", {"detail": "full"})
        assert any(min(v["size"]) < 16 for v in maximized["views"]), maximized
        for name in ("3d", "top", "front", "side"):
            check_image(h, "view_capture", {"view": name, "fit": ids, "width": 1024, "height": 640,
                                           "show_selection": False},
                        (1024, 640), "maximized_" + name + ".png")
            assert h.call_json("views_list", {"detail": "full"}) == maximized, name
        toggle_maximized_pane(h)
        print("ok: maximized splitter captures every view at 1024x640 and restores layout")
        if args.normal:
            try:
                check_image(h, "view_capture_all", {"width": 800, "height": 600, "fit": ids,
                                                    "mode": "textured", "show_selection": False},
                            (800, 600), "normal_composite.png")
            finally:
                h.call("map_close", {"discard_changes": True})
            print("normal-mode capture passed")
            return

        # Exact Source-angle, position and FOV round trips.
        camera = h.call_json("camera_set", {"position": [-350, -300, 260], "angles": [25, 40, 5], "fov": 75})
        assert vec_approx(camera["position"], [-350, -300, 260])
        assert vec_approx(camera["angles"], [25, 40, 5]) and abs(camera["fov"] - 75) < 0.001
        assert camera == h.call_json("camera_get")
        target = [25, 0, 64]
        camera = h.call_json("camera_set", {"look_at": target})
        delta = [b - a for a, b in zip(camera["position"], target)]
        norm = math.sqrt(sum(x*x for x in delta))
        assert vec_approx(camera["forward"], [x/norm for x in delta])
        h.call("camera_look_at", {"point": [0, 0, 48], "distance": 400, "direction": [1, 0, -0.5]})
        point_cam = h.call_json("camera_get")
        assert abs(math.dist(point_cam["position"], [0, 0, 48]) - 400) < 0.01
        h.call("camera_look_at", {"ids": ids})
        saved_camera = h.call_json("camera_get")
        print("ok: camera_set/get and camera_look_at point/ids")

        # Render modes persist through set, capture overrides do not.
        h.call("view_set_render_mode", {"mode": "textured"})
        renders = {}
        for mode in ("textured", "flat", "wireframe", "textured_shaded", "lightmap_grid", "smoothing_groups"):
            meta, pixels = check_image(h, "view_capture", {"view": "3d", "mode": mode, "width": 640, "height": 480,
                                                           "fit": ids, "show_selection": False, "detail": "full"},
                                       (640, 480), "3d_" + mode + ".png")
            assert meta["render_mode"] == mode
            renders[mode] = pixels
            assert h.call_json("camera_get") == saved_camera
            view3d = next(v for v in h.call_json("views_list")["views"] if v["type"] == "3d")
            assert view3d["render_mode"] == "textured"
        assert len({renders[mode] for mode in ("textured", "flat", "wireframe")}) == 3, "3D render modes produced identical images"
        default_meta, _ = check_image(h, "view_capture", {"view": "3d", "width": 640, "height": 480, "fit": ids,
                                                          "show_selection": False, "detail": "full"},
                                      (640, 480), "3d_default_mode.png")
        assert default_meta["render_mode"] == "textured_shaded", default_meta
        assert next(v for v in h.call_json("views_list")["views"] if v["type"] == "3d")["render_mode"] == "textured"

        # Explicit camera overrides change pixels and restore all camera fields.
        _, alternate = check_image(h, "view_capture", {"width": 640, "height": 480, "mode": "flat",
                                                       "position": [400, -300, 220], "look_at": [30, 0, 70], "fov": 65},
                                   (640, 480), "3d_camera_override.png")
        assert alternate != renders["flat"]
        assert h.call_json("camera_get") == saved_camera

        # Each 2D projection, exact axis-specific center and zoom, fit and override restoration.
        for name, axes in (("top", [0, 1, 2]), ("front", [1, 2, 0]), ("side", [0, 2, 1])):
            state = h.call_json("view2d_set", {"view": name, "center": [32, 48, 64], "zoom": 1.25})
            assert state["axes"] == dict(zip(("horizontal", "vertical", "depth"), axes))
            assert abs(state["zoom"] - 1.25) < 1e-6
            for axis in axes[:2]:
                assert abs(state["center"][axis] - [32, 48, 64][axis]) < 0.001
            assert state == h.call_json("view2d_get", {"view": name})
            before_size = state["size"]
            check_image(h, "view_capture", {"view": name, "fit": ids, "width": 511, "height": 377},
                        (511, 377), "2d_" + name + ".png")
            assert state == h.call_json("view2d_get", {"view": name}), f"{name} capture changed state"
            changed = h.call_json("view2d_set", {"view": name, "fit": ids})
            assert changed["zoom"] > 0 and changed["size"] == before_size
        print("ok: 2D get/set/fit and capture restoration")

        light = h.call_json("entity_create", {"classname": "light", "origin": [0, 0, 192],
                                              "keyvalues": {"_light": "255 255 255 800"}})["id"]
        check_image(h, "view_capture", {"view": "3d", "mode": "lighting_preview", "width": 640, "height": 480,
                                        "fit": ids, "show_selection": False}, (640, 480), "3d_lighting_preview.png", 30)
        h.call("objects_delete", {"ids": [light]})

        # Invalid capture restores state even after overrides were applied.
        before = h.call_json("camera_get")
        expect_error(h, "view_capture", {"position": [1, 2, 3], "width": 32768, "height": 480}, "out of range")
        assert h.call_json("camera_get") == before
        expect_error(h, "camera_set", {"angles": [0, 0, 0], "look_at": [0, 0, 0]}, "not both")
        expect_error(h, "view2d_set", {"view": "top", "zoom": 0}, "positive")
        expect_error(h, "view_capture", {"view": "top", "mode": "flat"}, "only wireframe")
        expect_error(h, "view_capture", {"format": "tiff"}, "format")
        expect_error(h, "view_capture", {"mode": "raytraced"}, "mode")
        expect_error(h, "view_capture", {"quality": 0}, "quality must be")
        expect_error(h, "view_capture_all", {"quality": 101}, "quality must be")
        expect_error(h, "view_capture", {"model_distance": 0}, "model_distance")
        expect_error(h, "view_capture", {"fit": "everything"}, "fit")
        expect_error(h, "view_capture", {"hide_tools": "yes"}, "hide_tools")

        before_views = h.call_json("views_list")
        meta, _ = check_image(h, "view_capture_all", {"width": 803, "height": 605, "fit": ids, "mode": "flat"},
                              (803, 605), "composite.png")
        assert len(meta["panels"]) == 4
        assert h.call_json("views_list") == before_views
        _, images, _ = h.call("view_capture_all", {"width": 320, "height": 240, "fit": ids, "composite": False})
        assert len(images) == 4 and all(png_size(data) == (320, 240) for _, data in images)
        _, images, _ = h.call("view_capture", {"width": 320, "height": 240, "fit": ids, "format": "jpeg", "quality": 85})
        assert len(images) == 1 and images[0][0] == "image/jpeg" and images[0][1].startswith(b"\xff\xd8")
        with open(os.path.join(OUT_DIR, "3d.jpeg"), "wb") as f:
            f.write(images[0][1])

        # Selection hiding must not lose object selection.
        h.call("selection_set", {"ids": ids})
        selected = h.call_json("selection_get")
        check_image(h, "view_capture", {"fit": ids, "width": 320, "height": 240, "show_selection": False},
                    (320, 240), "unselected_capture.png")
        assert h.call_json("selection_get") == selected
        h.call("views_center_on_selection", {"ids": ids})
        h.call("views_center_on_selection", {"point": [16, 24, 32]})
        h.call("views_center_on_selection")

        # A skybox roof has enormous bounds but must not influence world-fit framing.
        # Mixed sky/nodraw shell materials are common in real maps.
        roof = box_vmf(-2048, -2048, 512, 2048, 2048, 528, material="tools/toolsskybox")
        roof = roof.replace('"material" "tools/toolsskybox"', '"material" "tools/toolsnodraw"', 1)
        h.call("vmf_insert", {"vmf": roof, "select": False})
        before = h.call_json("vmf_export", {"all": True})
        camera_before = h.call_json("camera_get")
        args_above = {"position": [0, 0, 1500], "look_at": [0, 0, 48], "fov": 45,
                      "width": 800, "height": 500, "mode": "textured", "show_selection": False}
        _, blocked = check_image(h, "view_capture", {**args_above, "hide_tools": False},
                                 (800, 500), "skybox_blocked.png", min_colors=1)
        _, visible = check_image(h, "view_capture", {**args_above, "hide_tools": True},
                                 (800, 500), "skybox_hidden.png")
        assert sum(a != b for a, b in zip(blocked, visible)) > 1000, "skybox still occludes the geometry"
        _, blocked_again = check_image(h, "view_capture", {**args_above, "hide_tools": False},
                                       (800, 500), "skybox_restored.png", min_colors=1)
        assert blocked_again == blocked, "hide_tools persisted after the capture"
        meta, pix = check_image(h, "view_capture", {"preset": "overview", "detail": "full"},
                                (800, 500), "overview.png")
        assert meta["fit_bounds"] == {"mins": [-96, -64, 0], "maxs": [164, 64, 160]}, meta
        assert meta["render_mode"] == "textured_shaded" and abs(meta["camera"]["angles"][0] - 75) < 0.01, meta
        assert abs(meta["camera"]["angles"][1] % 90) < 0.01, meta
        fill = overview_fill(meta, pix, 800, 500)
        print(f"ok: overview projected fill {fill[0]:.1%} x {fill[1]:.1%}")
        portrait, ppix = check_image(h, "view_capture", {"preset": "overview", "detail": "full", "width": 500, "height": 800},
                                     (500, 800), "overview_portrait.png")
        overview_fill(portrait, ppix, 500, 800)
        assert portrait["camera"]["angles"][1] != meta["camera"]["angles"][1], (meta, portrait)
        meta_world, _ = check_image(h, "view_capture", {"fit": "world", "hide_tools": True, "detail": "full"},
                                    (800, 500), "world_fit.png")
        assert meta_world["fit_bounds"] == meta["fit_bounds"]
        assert_bounds_in_frame(meta_world, 800, 500)
        # Pure tool brushes must not inflate the playable overview's frame.
        clip_ids = h.call_json("vmf_insert", {"vmf": box_vmf(-8192, -8192, -128, 8192, 8192, -64,
                                                           material="tools/toolsplayerclip"), "select": False})["ids"]
        tools_overview, tpix = check_image(h, "view_capture", {"preset": "overview", "detail": "full"},
                                           (800, 500), "overview_ignores_tools.png")
        assert tools_overview["fit_bounds"] == meta["fit_bounds"], tools_overview
        overview_fill(tools_overview, tpix, 800, 500)
        h.call("objects_delete", {"ids": clip_ids})
        check_image(h, "view_capture_all", {"preset": "overview"}, (800, 500), "overview_composite.png")
        assert h.call_json("camera_get") == camera_before
        assert h.call_json("vmf_export", {"all": True}) == before, "capture changed the map"

        # A distant model is large enough in this narrow-FOV shot for a pixel comparison.
        h.call("model_place", {"model": "models/props_c17/oildrum001.mdl", "origin": [2000, 0, 0],
                              "classname": "auto"})
        h.call("selection_clear")
        far = {"position": [2000, -6000, 2600], "angles": [math.degrees(math.atan2(2564, 6000)), 90, 0], "fov": 3,
               "width": 800, "height": 500, "mode": "textured", "show_selection": False, "hide_tools": True}
        _, boxed = check_image(h, "view_capture", {**far, "model_distance": 100},
                               (800, 500), "far_model_box.png", min_colors=1)
        _, modeled = check_image(h, "view_capture", far, (800, 500), "far_model_default.png")
        _, explicit = check_image(h, "view_capture", {**far, "model_distance": 100000},
                                  (800, 500), "far_model_high.png")
        _, boxed_again = check_image(h, "view_capture", {**far, "model_distance": 100},
                                     (800, 500), "far_model_box_restored.png", min_colors=1)
        assert sum(a != b for a, b in zip(boxed, modeled)) > 500, "far model rendered as its box"
        assert len(set(modeled[i:i + 3] for i in range(0, len(modeled), 3))) > \
               len(set(boxed[i:i + 3] for i in range(0, len(boxed), 3))) + 10
        assert modeled == explicit and boxed == boxed_again, "model_distance override is not transactional"
        assert h.call_json("camera_get") == camera_before
        print("ok: hide_tools, world fit, overview preset and far model rendering")
        h.call("map_close", {"discard_changes": True})
        check_capture_visibility(h)
        if args.overview_map:
            with tempfile.TemporaryDirectory(prefix="hammer_mcp_overview_") as tmp:
                copy = os.path.join(tmp, "overview_copy.vmf")
                shutil.copy2(args.overview_map, copy)
                h.call("map_open", {"path": copy})
                before = h.call_json("map_info")
                actual, apix = check_image(h, "view_capture", {"preset": "overview", "detail": "full"},
                                           (800, 500), "real_map_overview.png")
                fill = overview_fill(actual, apix, 800, 500)
                assert 70 <= actual["camera"]["angles"][0] <= 80, actual
                assert abs(actual["camera"]["angles"][1] % 90) < 0.01, actual
                assert h.call_json("map_info") == before, "overview changed the copied map"
                print(f"ok: copied real map overview projected fill {fill[0]:.1%} x {fill[1]:.1%}")
                h.call("map_close", {"discard_changes": True})
    print("all views checks passed; images in " + OUT_DIR)


if __name__ == "__main__":
    main()
