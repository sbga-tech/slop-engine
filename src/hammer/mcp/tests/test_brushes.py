"""Permanent end-to-end brush tests against real, always-headless Hammer.

    python test_brushes.py [--exe <game>/bin/x64/hammer_mcp.exe]

Requires the complete brush and shared document/object/selection/history tools.
Geometry is read back numerically through brush_info and object_get, never inferred
from a successful mutation response. Each scenario uses a fresh unsaved map.
Wall paths cover bisector-partitioned open/closed joints and square gap cuts;
brush_info covers both the single-object id and ordered-list ids forms.
"""
import argparse
import itertools
import math
from pathlib import Path

from hammer_mcp_client import HammerMcp


MATERIAL = "DEV/DEV_MEASUREGENERIC01B"
OTHER_MATERIAL = "TOOLS/TOOLSNODRAW"
TOOLS = {
    "brush_create_box", "brush_create_primitive", "brush_create_from_planes",
    "brush_create_from_points", "brush_hollow", "brush_carve", "brush_clip",
    "brush_merge", "brush_info", "brush_vertices_move", "brush_snap_to_grid",
    "brush_mirror", "brush_scale", "brush_cut_box", "brush_create_roof",
    "brush_create_wall_path", "brush_create_stairs",
}


def close(actual, expected, label="number", tolerance=0.03):
    assert math.isfinite(actual), "%s is not finite: %r" % (label, actual)
    assert math.isclose(actual, expected, abs_tol=tolerance, rel_tol=1e-5), (
        "%s: expected %r, got %r" % (label, expected, actual))


def vector(actual, expected, label="vector", tolerance=0.03):
    assert len(actual) == len(expected), (label, actual, expected)
    for index, (a, b) in enumerate(zip(actual, expected)):
        close(a, b, "%s[%d]" % (label, index), tolerance)


def bounds(info, mins, maxs):
    vector(info["bounds"]["mins"], mins, "minimum bounds")
    vector(info["bounds"]["maxs"], maxs, "maximum bounds")


def info(h, sid):
    result = h.call_json("brush_info", {"id": sid, "detail": "full"})
    assert result["id"] == sid and result["valid"], result
    return result


def object_ids(h, kind):
    result, offset = set(), 0
    while True:
        page = h.call_json("objects_list", {"kind": kind, "offset": offset, "limit": 50})
        result.update(o["id"] for o in page["objects"])
        if not page["truncated"]:
            return result
        offset += len(page["objects"])


def solid_ids(h):
    return object_ids(h, "solid")


def group_ids(h):
    return object_ids(h, "group")


def created(h, tool, args, count=1):
    result = h.call_json(tool, args)
    assert len(result["ids"]) == count, (tool, result)
    assert result["count"] == count, (tool, result)
    assert len(set(result["ids"])) == count, result
    assert result["top_level_ids"], result
    assert set(result["ids"]) <= solid_ids(h), result
    assert set(result["group_ids"]) <= group_ids(h), result
    for sid in result["ids"]:
        assert info(h, sid)["volume"] > 0
    return result


def box(h, mins=(0, 0, 0), maxs=(128, 128, 128), material=MATERIAL):
    return created(h, "brush_create_box", {
        "mins": list(mins), "maxs": list(maxs), "material": material})["ids"][0]


def new_map(h):
    h.call("map_close", {"discard_changes": True})
    h.call("map_new")
    assert not solid_ids(h)


def failure(h, tool, args):
    texts, _, error = h.call(tool, args, check=False)
    assert error, "%s should reject %r, returned %r" % (tool, args, texts)


def convex(geometry):
    assert geometry["volume"] > 0
    vertices = geometry["vertices"]
    assert geometry["vertex_count"] == len(vertices)
    assert geometry["edge_count"] == len(geometry["edges"])
    assert geometry["face_count"] == len(geometry["faces"])
    assert len(vertices) - len(geometry["edges"]) + len(geometry["faces"]) == 2, "closed convex Euler characteristic"
    for face in geometry["faces"]:
        normal, distance = face["plane"]["normal"], face["plane"]["dist"]
        close(sum(n * n for n in normal), 1, "unit outward normal", 0.005)
        for vertex in vertices:
            tolerance = 0.03 + sum(abs(c) for c in vertex) * 0.00051  # normals serialize to 3 decimals
            assert sum(a * b for a, b in zip(normal, vertex)) - distance <= tolerance, (
                "vertex lies in front of an outward face", face, vertex)
        for vertex in face["vertices"]:
            assert 0 <= vertex < len(vertices)
            point = vertices[vertex]
            tolerance = 0.03 + sum(abs(c) for c in point) * 0.00051
            close(sum(a * b for a, b in zip(normal, point)), distance, "face planarity", tolerance)
        assert len(face["vertices"]) >= 3
        assert face["material"]


def same_geometry(actual, expected):
    bounds(actual, expected["bounds"]["mins"], expected["bounds"]["maxs"])
    close(actual["volume"], expected["volume"], "restored volume")
    assert actual["vertex_count"] == expected["vertex_count"]
    assert actual["face_count"] == expected["face_count"]
    points = sorted(tuple(round(c, 3) for c in v) for v in actual["vertices"])
    expected_points = sorted(tuple(round(c, 3) for c in v) for v in expected["vertices"])
    assert points == expected_points, (points, expected_points)
    assert sorted(f["material"].upper() for f in actual["faces"]) == sorted(
        f["material"].upper() for f in expected["faces"])


def history_edit(h, sid, before, after):
    h.call("undo")
    same_geometry(info(h, sid), before)
    h.call("redo")
    same_geometry(info(h, sid), after)


def history_replacement(h, old_ids, result):
    new_ids = set(result["ids"])
    new_geometry = {sid: info(h, sid) for sid in new_ids}
    new_groups = set(result["group_ids"])
    h.call("undo")
    assert set(old_ids) <= solid_ids(h)
    assert not (new_ids & solid_ids(h))
    assert not (new_groups & group_ids(h))
    h.call("redo")
    assert not (set(old_ids) & solid_ids(h))
    assert new_ids <= solid_ids(h)
    assert new_groups <= group_ids(h)
    for sid in new_ids:
        same_geometry(info(h, sid), new_geometry[sid])


def test_creation(h):
    sid = box(h)
    cube = info(h, sid)
    convex(cube)
    bounds(cube, [0, 0, 0], [128, 128, 128])
    close(cube["volume"], 128 ** 3, "cube volume")
    assert (cube["vertex_count"], cube["edge_count"], cube["face_count"]) == (8, 12, 6)
    assert all(f["material"].upper() == MATERIAL for f in cube["faces"])
    summary = h.call_json("brush_info", {"id": sid})
    assert summary["face_count"] == 6
    assert not {"faces", "vertices", "edges"} & summary.keys(), summary
    full = h.call_json("object_get", {"ids": [sid], "detail": "full"})["objects"][0]
    assert len(full["faces"]) == 6
    assert {f["id"] for f in full["faces"]} == {f["id"] for f in cube["faces"]}
    for face in full["faces"]:
        assert len(face["points"]) == 4
    h.call("undo")
    assert sid not in solid_ids(h)
    h.call("redo")
    same_geometry(info(h, sid), cube)

    sid = created(h, "brush_create_box", {"center": [256.25, 256.5, 64.25], "size": [31.5, 63, 16.5]})["ids"][0]
    bounds(info(h, sid), [240.5, 225, 56], [272, 288, 72.5])
    close(info(h, sid)["volume"], 31.5 * 63 * 16.5, "fractional box volume")
    requested = [sid, cube["id"], sid]
    summaries = h.call_json("brush_info", {"ids": requested})
    assert isinstance(summaries, list) and [s["id"] for s in summaries] == requested, summaries
    for summary in summaries:
        assert summary["valid"] and summary["face_count"] == 6
        assert not {"faces", "vertices", "edges"} & summary.keys(), summary
    details = h.call_json("brush_info", {"ids": requested, "detail": "full"})
    assert details == [info(h, solid) for solid in requested]
    failure(h, "brush_info", {})
    failure(h, "brush_info", {"id": sid, "ids": [sid]})
    failure(h, "brush_info", {"ids": [sid, 2147483647]})
    failure(h, "brush_create_box", {"mins": [0, 0, 0], "maxs": [0, 8, 8]})
    failure(h, "brush_create_box", {"center": [0, 0, 0], "size": [8, -8, 8]})
    failure(h, "brush_create_box", {"mins": [0, 0, 0], "maxs": [8, 8, 8], "center": [0, 0, 0], "size": [8, 8, 8]})

    for primitive, faces in (("block", 6), ("wedge", 5), ("cylinder", 10), ("spike", 9), ("sphere", 64)):
        result = created(h, "brush_create_primitive", {
            "type": primitive, "bounds": {"mins": [-128, -128, -128], "maxs": [128, 128, 128]},
            "sides": 8, "material": MATERIAL})
        geometry = info(h, result["ids"][0])
        assert geometry["face_count"] == faces, (primitive, geometry["face_count"])
        convex(geometry)
        bounds(geometry, [-128, -128, -128], [128, 128, 128])
        if primitive == "wedge":
            close(geometry["volume"], 256 ** 3 / 2, "wedge volume")
        for face in geometry["faces"]:
            assert face["material"].upper() == MATERIAL

    for axis in ("x", "y", "z"):
        result = created(h, "brush_create_primitive", {
            "type": "cylinder", "mins": [32, 48, 64], "maxs": [96, 176, 256], "axis": axis, "sides": 8})
        geometry = info(h, result["ids"][0])
        bounds(geometry, [32, 48, 64], [96, 176, 256])
        axis_index = "xyz".index(axis)
        caps = [f for f in geometry["faces"] if abs(f["plane"]["normal"][axis_index]) > 0.999]
        assert len(caps) == 2 and all(len(f["vertices"]) == 8 for f in caps), axis
        convex(geometry)

    arch = created(h, "brush_create_primitive", {
        "type": "arch", "mins": [-128, -128, 0], "maxs": [128, 128, 32],
        "sides": 8, "arc": 360, "start_angle": 0, "wall_width": 16, "add_height": 0,
        "material": MATERIAL}, 8)
    assert len(arch["group_ids"]) == 1 and arch["top_level_ids"] == arch["group_ids"]
    for sid in arch["ids"]:
        geometry = info(h, sid)
        assert geometry["face_count"] == 6
        close(geometry["bounds"]["mins"][2], 0)
        close(geometry["bounds"]["maxs"][2], 32)
        convex(geometry)
    arch_volume = sum(info(h, sid)["volume"] for sid in arch["ids"])
    # Native MakeArc rounds diagonal coordinates: 128/sqrt(2)->91,
    # 112/sqrt(2)->79. The full octagonal annulus has an exact integer area.
    close(arch_volume, (4 * 128 * 91 - 4 * 112 * 79) * 32, "arch ring volume")
    h.call("undo")
    assert not set(arch["ids"]) & solid_ids(h)
    h.call("redo")
    assert set(arch["ids"]) <= solid_ids(h)

    torus = created(h, "brush_create_primitive", {
        "type": "torus", "mins": [-256, -256, 0], "maxs": [256, 256, 64],
        "sides": 8, "arc": 360, "start_angle": 0, "wall_width": 8,
        "cross_section_radius": 32, "rotation_start_angle": 0, "rotation_sides": 8,
        "rotation_arc": 360, "add_height": 0, "material": OTHER_MATERIAL}, 64)
    assert len(torus["group_ids"]) == 1
    for sid in torus["ids"]:
        geometry = info(h, sid)
        assert geometry["face_count"] == 6
        convex(geometry)
        assert all(f["material"].upper() == OTHER_MATERIAL for f in geometry["faces"])
    torus_geometry = [info(h, sid) for sid in torus["ids"]]
    vector([min(g["bounds"]["mins"][i] for g in torus_geometry) for i in range(3)], [-256, -256, 0], "torus overall mins")
    vector([max(g["bounds"]["maxs"][i] for g in torus_geometry) for i in range(3)], [256, 256, 64], "torus overall maxs")
    failure(h, "brush_create_primitive", {"type": "cylinder", "mins": [0, 0, 0], "maxs": [64, 64, 64], "sides": 2})


def test_planes_and_points(h):
    new_map(h)
    uv = {"uaxis": [0, 1, 0, 13], "vaxis": [0, 0, -1, 7], "scale": [0.5, 0.75], "rotation": 17, "lightmap_scale": 32}
    planes = [
        {"normal": [-2, 0, 0], "dist": 0, "material": OTHER_MATERIAL, "uv": uv},
        {"normal": [1, 0, 0], "dist": 64},
        {"normal": [0, -1, 0], "dist": 0},
        {"normal": [0, 1, 0], "dist": 64},
        {"normal": [0, 0, -1], "dist": 0},
        {"points": [[0, 64, 64], [64, 64, 64], [64, 0, 64]]},
        {"normal": [1, 0, 0], "dist": 128},
    ]
    result = created(h, "brush_create_from_planes", {"planes": planes, "material": MATERIAL})
    assert 6 in result["unused_planes"]
    geometry = info(h, result["ids"][0])
    bounds(geometry, [0, 0, 0], [64, 64, 64])
    close(geometry["volume"], 64 ** 3, "plane intersection volume")
    convex(geometry)
    west = next(f for f in geometry["faces"] if f["plane"]["normal"][0] < -0.99)
    assert west["material"].upper() == OTHER_MATERIAL
    for key in ("uaxis", "vaxis", "scale"):
        vector(west[key], uv[key], key)
    close(west["rotation"], 17)
    assert west["lightmap_scale"] == 32
    invalid = planes[:5]
    before = solid_ids(h)
    failure(h, "brush_create_from_planes", {"planes": invalid})
    assert solid_ids(h) == before, "unbounded plane failure must not insert geometry"
    failure(h, "brush_create_from_planes", {"planes": [{"points": [[0, 0, 0]]}] * 4})

    # Preserve the explicitly mapped west face through both an in-place vertex
    # rebuild and native clipping, not just through the creation response.
    sid = result["ids"][0]
    moves = [{"index": i, "delta": [16, 0, 0]} for i, p in enumerate(geometry["vertices"]) if p[0] > 63]
    h.call("brush_vertices_move", {"id": sid, "moves": moves})
    stretched = info(h, sid)
    bounds(stretched, [0, 0, 0], [80, 64, 64])
    close(stretched["volume"], 80 * 64 * 64, "textured vertex stretch volume")
    preserved = next(f for f in stretched["faces"] if f["plane"]["normal"][0] < -0.99)
    assert preserved["material"].upper() == OTHER_MATERIAL
    for key in ("uaxis", "vaxis", "scale"):
        vector(preserved[key], uv[key], "vertex edit preserves " + key)
    close(preserved["rotation"], uv["rotation"])
    assert preserved["lightmap_scale"] == uv["lightmap_scale"]
    history_edit(h, sid, geometry, stretched)
    clipped = created(h, "brush_clip", {
        "ids": [sid], "plane": {"normal": [1, 0, 0], "dist": 32}, "keep": "back"})
    half = info(h, clipped["ids"][0])
    bounds(half, [0, 0, 0], [32, 64, 64])
    preserved = next(f for f in half["faces"] if f["plane"]["normal"][0] < -0.99)
    assert preserved["material"].upper() == OTHER_MATERIAL
    for key in ("uaxis", "vaxis", "scale"):
        vector(preserved[key], uv[key], "native clip preserves " + key)
    close(preserved["rotation"], uv["rotation"])
    assert preserved["lightmap_scale"] == uv["lightmap_scale"]
    history_replacement(h, [sid], clipped)

    hull_points = [list(p) for p in itertools.product((128, 192), (0, 64), (0, 64))]
    hull_points += [[160, 32, 32], hull_points[0]]
    result = created(h, "brush_create_from_points", {"points": hull_points, "material": MATERIAL})
    hull = info(h, result["ids"][0])
    assert (hull["vertex_count"], hull["face_count"]) == (8, 6)
    bounds(hull, [128, 0, 0], [192, 64, 64])
    close(hull["volume"], 64 ** 3, "hull cube volume")
    convex(hull)
    tetra = created(h, "brush_create_from_points", {
        "points": [[256, 0, 0], [320, 0, 0], [256, 64, 0], [256, 0, 64]]})
    geometry = info(h, tetra["ids"][0])
    assert geometry["face_count"] == 4
    close(geometry["volume"], 64 ** 3 / 6, "tetrahedron volume")
    convex(geometry)
    failure(h, "brush_create_from_points", {"points": [[0, 0, 0], [1, 0, 0], [0, 1, 0], [1, 1, 0]]})


def test_hollow(h):
    new_map(h)
    sid = box(h)
    original = info(h, sid)
    h.call("selection_set", {"ids": [sid], "mode": "replace"})
    result = created(h, "brush_hollow", {"thickness": 16}, 6)
    assert len(result["group_ids"]) == 1
    assert result["top_level_ids"] == result["group_ids"]
    assert sid not in solid_ids(h)
    walls = [info(h, wall) for wall in result["ids"]]
    assert set(result["parts"]) == {"floor", "ceiling", "north", "south", "east", "west"}
    for side, axis, positive in (("floor", 2, False), ("ceiling", 2, True),
                                 ("north", 1, True), ("south", 1, False),
                                 ("east", 0, True), ("west", 0, False)):
        assert len(result["parts"][side]) == 1, result
        wall = info(h, result["parts"][side][0])
        close(wall["bounds"]["mins"][axis], 112 if positive else 0, side + " minimum")
        close(wall["bounds"]["maxs"][axis], 128 if positive else 16, side + " maximum")
    close(sum(w["volume"] for w in walls), 128 ** 3 - 96 ** 3, "hollow wall volume")
    touched_sides = set()
    for wall in walls:
        convex(wall)
        dims = [b - a for a, b in zip(wall["bounds"]["mins"], wall["bounds"]["maxs"])]
        thin = [i for i, d in enumerate(dims) if math.isclose(d, 16, abs_tol=0.03)]
        assert len(thin) == 1, (dims, wall["bounds"])
        axis = thin[0]
        lo, hi = wall["bounds"]["mins"][axis], wall["bounds"]["maxs"][axis]
        assert all(-0.03 <= c <= 128.03 for c in wall["bounds"]["mins"] + wall["bounds"]["maxs"])
        assert math.isclose(lo, 0, abs_tol=0.03) or math.isclose(hi, 128, abs_tol=0.03)
        touched_sides.add((axis, "low" if math.isclose(lo, 0, abs_tol=0.03) else "high"))
        assert all(f["material"].upper() == MATERIAL for f in wall["faces"])
    assert len(touched_sides) == 6, touched_sides
    history_replacement(h, [sid], result)
    h.call("undo")
    same_geometry(info(h, sid), original)
    failure(h, "brush_hollow", {"ids": [sid], "thickness": 64})
    same_geometry(info(h, sid), original)
    outward = created(h, "brush_hollow", {"ids": [sid], "thickness": -16}, 6)
    walls = [info(h, wall) for wall in outward["ids"]]
    close(sum(w["volume"] for w in walls), 160 ** 3 - 128 ** 3, "outward hollow volume")
    vector([min(w["bounds"]["mins"][i] for w in walls) for i in range(3)], [-16] * 3)
    vector([max(w["bounds"]["maxs"][i] for w in walls) for i in range(3)], [144] * 3)
    assert set(itertools.chain.from_iterable(outward["parts"].values())) == set(outward["ids"])
    for side, axis, positive in (("floor", 2, False), ("ceiling", 2, True),
                                 ("north", 1, True), ("south", 1, False),
                                 ("east", 0, True), ("west", 0, False)):
        wall = info(h, outward["parts"][side][0])
        close(wall["bounds"]["mins"][axis], 128 if positive else -16)
        close(wall["bounds"]["maxs"][axis], 144 if positive else 0)
    history_replacement(h, [sid], outward)
    new_map(h)
    wedge = created(h, "brush_create_primitive", {
        "type": "wedge", "mins": [0, 0, 0], "maxs": [128, 128, 128]})["ids"][0]
    hollow = h.call_json("brush_hollow", {"ids": [wedge], "thickness": 8})
    assert hollow["ids"] and "parts" not in hollow
    history_replacement(h, [wedge], hollow)


def test_carve(h):
    new_map(h)
    target = box(h)
    carver = box(h, (48, -16, -16), (80, 144, 144), OTHER_MATERIAL)
    h.call("selection_set", {"ids": [carver], "mode": "replace"})
    result = created(h, "brush_carve", {}, 2)
    assert result["carver_ids"] == [carver]
    assert target not in solid_ids(h) and carver in solid_ids(h)
    pieces = sorted((info(h, sid) for sid in result["ids"]), key=lambda g: g["bounds"]["mins"][0])
    bounds(pieces[0], [0, 0, 0], [48, 128, 128])
    bounds(pieces[1], [80, 0, 0], [128, 128, 128])
    close(sum(p["volume"] for p in pieces), 96 * 128 * 128, "carved slab volume")
    for piece in pieces:
        convex(piece)
    history_replacement(h, [target], result)
    assert carver in solid_ids(h)

    new_map(h)
    target = box(h)
    untouched = box(h, (0, 256, 0), (128, 384, 128))
    carver = box(h, (48, -16, -16), (80, 400, 144))
    result = created(h, "brush_carve", {"ids": [carver], "targets": [target]}, 2)
    assert untouched in solid_ids(h) and carver in solid_ids(h)
    bounds(info(h, untouched), [0, 256, 0], [128, 384, 128])
    failure(h, "brush_carve", {"ids": [carver], "targets": [carver]})


def test_clip(h):
    new_map(h)
    sid = box(h, (240.5, 225, 56), (272, 288, 72.5))
    exact = info(h, sid)
    result = h.call_json("brush_clip", {
        "ids": [sid], "plane": {"normal": [1, 0, 0], "dist": -256}, "keep": "both"})
    assert result["ids"] == result["top_level_ids"] == result["unchanged_ids"] == [sid]
    assert result["group_ids"] == [] and result["front_ids"] == [sid] and result["back_ids"] == []
    assert info(h, sid) == exact, "no-op clip must preserve exact fractional geometry and face ids"
    h.call("undo")
    assert not solid_ids(h), "no-op clip must not add history: next undo removes box creation"
    h.call("redo")
    assert info(h, sid) == exact
    new_map(h)
    for keep in ("front", "back", "both"):
        sid = box(h)
        result = created(h, "brush_clip", {
            "ids": [sid], "plane": {"normal": [1, 0, 0], "dist": 64}, "keep": keep}, 2 if keep == "both" else 1)
        assert len(result["front_ids"]) == (0 if keep == "back" else 1)
        assert result["unchanged_ids"] == []
        assert len(result["back_ids"]) == (0 if keep == "front" else 1)
        for half in result["front_ids"]:
            bounds(info(h, half), [64, 0, 0], [128, 128, 128])
        for half in result["back_ids"]:
            bounds(info(h, half), [0, 0, 0], [64, 128, 128])
        for half in result["ids"]:
            geometry = info(h, half)
            convex(geometry)
            close(geometry["volume"], 64 * 128 ** 2, "clipped half volume")
        history_replacement(h, [sid], result)
    sid = box(h, (256, 0, 0), (384, 128, 128))
    result = h.call_json("brush_clip", {"ids": [sid], "plane": {"normal": [1, 0, 0], "dist": 0}, "keep": "back"})
    assert result["ids"] == [] and sid not in solid_ids(h)
    h.call("undo")
    assert sid in solid_ids(h)
    failure(h, "brush_clip", {"plane": {"normal": [1, 0, 0], "dist": 64}})

    new_map(h)
    split_id = box(h)
    retained_id = box(h, (240.5, 225, 56), (272, 288, 72.5))
    retained = info(h, retained_id)
    result = created(h, "brush_clip", {
        "ids": [split_id, retained_id], "plane": {"normal": [1, 0, 0], "dist": 64}, "keep": "both"}, 3)
    assert result["unchanged_ids"] == [retained_id]
    assert retained_id in result["front_ids"] and retained_id in result["top_level_ids"]
    assert info(h, retained_id) == retained
    assert split_id not in solid_ids(h)
    close(sum(info(h, half)["volume"] for half in result["ids"] if half != retained_id), 128 ** 3, "mixed clip split volume")
    new_ids = set(result["ids"]) - {retained_id}
    h.call("undo")
    assert {split_id, retained_id} <= solid_ids(h) and not (new_ids & solid_ids(h))
    assert info(h, retained_id) == retained
    h.call("redo")
    assert split_id not in solid_ids(h) and new_ids <= solid_ids(h)
    assert info(h, retained_id) == retained


def test_merge(h):
    new_map(h)
    a = box(h, (0, 0, 0), (64, 64, 64), MATERIAL)
    b = box(h, (64, 0, 0), (128, 64, 64), OTHER_MATERIAL)
    result = created(h, "brush_merge", {"ids": [a, b]})
    merged = info(h, result["ids"][0])
    bounds(merged, [0, 0, 0], [128, 64, 64])
    close(merged["volume"], 128 * 64 * 64, "merged volume")
    close(result["union_volume"], merged["volume"], "exact adjacent union volume")
    assert merged["face_count"] == 6
    east = next(f for f in merged["faces"] if f["plane"]["normal"][0] > 0.99)
    west = next(f for f in merged["faces"] if f["plane"]["normal"][0] < -0.99)
    assert east["material"].upper() == OTHER_MATERIAL and west["material"].upper() == MATERIAL
    convex(merged)
    history_replacement(h, [a, b], result)

    new_map(h)
    a = box(h, (0, 0, 0), (64, 64, 64))
    b = box(h, (32, 0, 0), (96, 64, 64))
    result = created(h, "brush_merge", {"ids": [a, b]})
    close(result["union_volume"], 96 * 64 * 64, "overlapping union excludes overlap once")
    close(result["hull_volume"], result["union_volume"], "overlapping convex union")

    new_map(h)
    a = box(h, (0, 0, 0), (64, 128, 64))
    b = box(h, (64, 0, 0), (128, 64, 64))
    before_a, before_b = info(h, a), info(h, b)
    failure(h, "brush_merge", {"ids": [a, b]})
    same_geometry(info(h, a), before_a)
    same_geometry(info(h, b), before_b)
    result = created(h, "brush_merge", {"ids": [a, b], "force": True})
    close(result["union_volume"], (64 * 128 + 64 * 64) * 64, "L union volume")
    close(result["hull_volume"], (128 * 128 - 64 * 64 / 2) * 64, "L convex hull volume")
    convex(info(h, result["ids"][0]))
    assert result["hull_volume"] > result["union_volume"]
    history_replacement(h, [a, b], result)


def test_vertices(h):
    new_map(h)
    sid = box(h)
    before = info(h, sid)
    # Translate the complete +X face; the six faces remain planar and convex.
    moves = [{"index": i, "delta": [32, 0, 0]} for i, p in enumerate(before["vertices"]) if p[0] > 127]
    result = h.call_json("brush_vertices_move", {"id": sid, "moves": moves})
    assert result["ids"] == [sid]
    assert "brush" not in result, "edits must not echo bulky geometry"
    after = info(h, sid)
    bounds(after, [0, 0, 0], [160, 128, 128])
    close(after["volume"], 160 * 128 * 128, "vertex face stretch volume")
    convex(after)
    history_edit(h, sid, before, after)
    bad = next(i for i, p in enumerate(after["vertices"]) if all(abs(a - b) < 0.03 for a, b in zip(p, [160, 128, 128])))
    failure(h, "brush_vertices_move", {"id": sid, "moves": [{"index": bad, "to": [80, 64, 64]}]})
    same_geometry(info(h, sid), after)
    failure(h, "brush_vertices_move", {"id": sid, "moves": [{"index": 10000, "to": [0, 0, 0]}]})

    # Moving an outward corner requires splitting the three nonplanar quads.
    h.call("undo")
    geometry = info(h, sid)
    corner = next(i for i, p in enumerate(geometry["vertices"]) if all(abs(c - 128) < 0.03 for c in p))
    h.call("brush_vertices_move", {"id": sid, "moves": [{"index": corner, "to": [144, 144, 144]}]})
    triangulated = info(h, sid)
    bounds(triangulated, [0, 0, 0], [144, 144, 144])
    assert triangulated["face_count"] > 6
    convex(triangulated)
    assert all(f["material"].upper() == MATERIAL for f in triangulated["faces"])
    h.call("undo")
    same_geometry(info(h, sid), before)

    geometry = info(h, sid)
    corner = next(i for i, p in enumerate(geometry["vertices"]) if all(abs(c - 128) < 0.03 for c in p))
    h.call("brush_vertices_move", {"id": sid, "moves": [{"index": corner, "to": [64, 64, 128]}]})
    inward = info(h, sid)
    bounds(inward, [0, 0, 0], [128, 128, 128])
    close(inward["volume"], before["volume"] - 128 ** 3 / 6, "inward corner convex volume")
    convex(inward)
    history_edit(h, sid, before, inward)
    h.call("undo")
    same_geometry(info(h, sid), before)

    # Collapse one vertical edge: requires explicit allow_merge and leaves a
    # valid convex seven-vertex brush rather than a degenerate face.
    geometry = info(h, sid)
    source = next(i for i, p in enumerate(geometry["vertices"]) if all(abs(a - b) < 0.03 for a, b in zip(p, [128, 128, 128])))
    failure(h, "brush_vertices_move", {"id": sid, "moves": [{"index": source, "to": [128, 128, 0]}]})
    h.call("brush_vertices_move", {"id": sid, "moves": [{"index": source, "to": [128, 128, 0]}], "allow_merge": True})
    collapsed = info(h, sid)
    assert collapsed["vertex_count"] == 7
    convex(collapsed)
    history_edit(h, sid, before, collapsed)


def test_transforms(h):
    new_map(h)
    sid = box(h, (3, 5, 7), (35, 69, 23))
    before = info(h, sid)
    h.call("selection_set", {"ids": [sid], "mode": "replace"})
    result = h.call_json("brush_snap_to_grid", {"spacing": 16})
    assert result["ids"] == [sid]
    vector(result["delta"], [-3, -5, -7], "snap translation")
    after = info(h, sid)
    bounds(after, [0, 0, 0], [32, 64, 16])
    close(after["volume"], before["volume"], "snap preserves volume")
    history_edit(h, sid, before, after)
    failure(h, "brush_snap_to_grid", {"ids": [sid], "spacing": 0})

    before = info(h, sid)
    h.call("brush_scale", {"factor": 2})  # selection and default combined-center pivot
    after = info(h, sid)
    bounds(after, [-16, -32, -8], [48, 96, 24])
    close(after["volume"], before["volume"] * 8, "uniform scale volume")
    convex(after)
    history_edit(h, sid, before, after)

    before = info(h, sid)
    h.call("brush_scale", {"ids": [sid], "factor": [0.5, 2, 3], "pivot": [0, 0, 0]})
    after = info(h, sid)
    bounds(after, [-8, -64, -24], [24, 192, 72])
    close(after["volume"], before["volume"] * 3, "per-axis scale determinant")
    history_edit(h, sid, before, after)
    failure(h, "brush_scale", {"ids": [sid], "factor": [1, 0, 1]})
    same_geometry(info(h, sid), after)

    for axis in ("x", "y", "z"):
        before = info(h, sid)
        h.call("brush_mirror", {"axis": axis, "pivot": [0, 0, 0]})
        after = info(h, sid)
        mins, maxs = list(before["bounds"]["mins"]), list(before["bounds"]["maxs"])
        index = "xyz".index(axis)
        mins[index], maxs[index] = -maxs[index], -mins[index]
        bounds(after, mins, maxs)
        close(after["volume"], before["volume"], "mirror preserves positive volume")
        convex(after)
        history_edit(h, sid, before, after)
        assert all(f["material"].upper() == MATERIAL for f in after["faces"])

    before = info(h, sid)
    h.call("brush_mirror", {"ids": [sid], "axis": "x"})
    after = info(h, sid)
    bounds(after, before["bounds"]["mins"], before["bounds"]["maxs"])
    history_edit(h, sid, before, after)
    h.call("selection_set", {"ids": [], "mode": "replace"})
    failure(h, "brush_mirror", {"axis": "x"})
    failure(h, "brush_hollow", {"thickness": 16})
    failure(h, "brush_scale", {"factor": 2})
    failure(h, "brush_snap_to_grid", {})


def history_creation(h, result):
    ids = set(result["ids"])
    geometry = {sid: info(h, sid) for sid in ids}
    h.call("undo")
    assert not ids & solid_ids(h), "creation must undo as one step"
    h.call("redo")
    assert ids <= solid_ids(h)
    for sid in ids:
        same_geometry(info(h, sid), geometry[sid])


def inside(geometry, point, tolerance=0.01):
    return all(sum(n * p for n, p in zip(face["plane"]["normal"], point)) <=
               face["plane"]["dist"] + tolerance for face in geometry["faces"])


def test_directional_materials(h):
    new_map(h)
    result = created(h, "brush_create_box", {
        "mins": [0, 0, 0], "maxs": [64, 64, 64], "material": MATERIAL,
        "face_materials": {"top": OTHER_MATERIAL, "sides": OTHER_MATERIAL, "+x": MATERIAL}})
    geometry = info(h, result["ids"][0])
    for face in geometry["faces"]:
        nx, ny, nz = face["plane"]["normal"]
        expected = MATERIAL if nx > .9 or nz < -.9 else OTHER_MATERIAL
        assert face["material"].upper() == expected
    history_creation(h, result)
    for direction, normal in (("top", [0, 0, 1]), ("bottom", [0, 0, -1]),
                              ("+x", [1, 0, 0]), ("-x", [-1, 0, 0]),
                              ("+y", [0, 1, 0]), ("-y", [0, -1, 0]),
                              ("+z", [0, 0, 1]), ("-z", [0, 0, -1])):
        result = created(h, "brush_create_box", {
            "center": [0, 0, 0], "size": [64, 64, 64], "material": MATERIAL,
            "face_filter": direction, "face_materials": {direction: OTHER_MATERIAL}})
        geometry = info(h, result["ids"][0])
        changed = [f for f in geometry["faces"] if f["material"].upper() == OTHER_MATERIAL]
        assert len(changed) == 1, (direction, changed)
        vector(changed[0]["plane"]["normal"], normal)
    result = created(h, "brush_create_primitive", {
        "type": "block", "mins": [0, 0, 0], "maxs": [64, 64, 64], "material": MATERIAL,
        "face_materials": {"top": OTHER_MATERIAL, "bottom": OTHER_MATERIAL, "sides": OTHER_MATERIAL},
        "face_filter": {"normal": [0, 0, 8], "min_dot": 0.99}})
    assert sum(f["material"].upper() == OTHER_MATERIAL for f in info(h, result["ids"][0])["faces"]) == 1
    result = created(h, "brush_create_box", {
        "center": [0, 0, 0], "size": [64, 64, 64], "material": MATERIAL,
        "face_materials": {"top": OTHER_MATERIAL, "bottom": OTHER_MATERIAL, "sides": OTHER_MATERIAL},
        "face_filter": "sides"})
    assert sum(f["material"].upper() == OTHER_MATERIAL for f in info(h, result["ids"][0])["faces"]) == 4
    before = solid_ids(h)
    failure(h, "brush_create_box", {
        "center": [0, 0, 0], "size": [64, 64, 64], "face_filter": {"normal": [0, 0, 0]}})
    assert solid_ids(h) == before


def test_cut_box(h):
    new_map(h)
    wall = box(h, (0, 0, 0), (256, 16, 128))
    openings = [{"mins": [32, -8, 0], "maxs": [64, 24, 80]},
                {"mins": [128, -8, 48], "maxs": [176, 24, 96]}]
    result = h.call_json("brush_cut_box", {"targets": [wall], "boxes": openings})
    assert len(result["ids"]) == 7, result  # native CSG splits the door lintel again at the window's Z planes
    assert result["removed_ids"] == [wall] and result["unchanged_ids"] == []
    assert result["targets"] == [{"id": wall, "ids": result["ids"]}]
    assert set(result["ids"]) == solid_ids(h), "carvers must never enter the document"
    pieces = [info(h, sid) for sid in result["ids"]]
    close(sum(p["volume"] for p in pieces), 256 * 16 * 128 - 32 * 16 * 80 - 48 * 16 * 48, "door/window volume")
    for p in pieces:
        convex(p)
    for opening in openings:
        for sample in itertools.product(*[
                [lo + (hi - lo) * fraction for fraction in (.1, .5, .9)]
                for lo, hi in zip(opening["mins"], opening["maxs"])]):
            assert not any(inside(p, sample, -0.001) for p in pieces), ("solid occupies opening", sample)
    assert not any(inside(p, [48, 8, 40]) or inside(p, [152, 8, 72]) for p in pieces)
    history_replacement(h, [wall], result)

    new_map(h)
    xwall = box(h, (0, 0, 16), (256, 16, 144))
    ywall = box(h, (400, 0, 16), (416, 256, 144))
    result = h.call_json("brush_cut_box", {"openings": [
        {"wall": xwall, "center": 48, "bottom": 0, "width": 32, "height": 80},
        {"wall": ywall, "center": 152, "bottom": 48, "width": 48, "height": 48}]})
    assert set(result["removed_ids"]) == {xwall, ywall}
    assert len(result["targets"]) == 2
    for target in result["targets"]:
        pieces = [info(h, sid) for sid in target["ids"]]
        point = [48, 8, 56] if target["id"] == xwall else [408, 152, 88]
        assert not any(inside(p, point) for p in pieces), (target, point)
    history_replacement(h, [xwall, ywall], result)
    untouched = box(h, (800, 0, 0), (864, 16, 128))
    no_op = h.call_json("brush_cut_box", {"targets": [untouched], "boxes": openings})
    assert no_op["ids"] == no_op["unchanged_ids"] == [untouched]
    assert no_op["removed_ids"] == []
    h.call("undo")
    assert untouched not in solid_ids(h), "nonintersecting cuts must not add undo"
    failure(h, "brush_cut_box", {"boxes": openings})
    removable = box(h, (1024, 0, 0), (1088, 16, 128))
    removed = h.call_json("brush_cut_box", {"targets": [removable], "boxes": [
        {"mins": [1020, -8, -8], "maxs": [1096, 24, 144]}]})
    assert removed["ids"] == [] and removed["removed_ids"] == [removable]
    assert removed["targets"] == [{"id": removable, "ids": []}]
    history_replacement(h, [removable], removed)


def test_roofs(h):
    new_map(h)
    for style in ("gable", "hip", "shed", "flat"):
        for axis in ("x", "y"):
            # Match the long footprint dimension to the ridge for a true hip ridge.
            xy = (256, 128) if axis == "x" else (128, 256)
            result = created(h, "brush_create_roof", {
                "mins": [0, 0, 128], "maxs": [*xy, 128], "ridge_height": 64,
                "ridge_axis": axis, "style": style, "overhang": 16,
                "material": MATERIAL, "gable_material": OTHER_MATERIAL})
            geometry = info(h, result["ids"][0])
            convex(geometry)
            bounds(geometry, [-16, -16, 128], [xy[0] + 16, xy[1] + 16, 192])
            assert geometry["face_count"] == (6 if style == "flat" else 5), (style, geometry["face_count"])
            top_faces = [f for f in geometry["faces"] if f["plane"]["normal"][2] > .001]
            assert len(top_faces) == {"gable": 2, "hip": 4, "shed": 1, "flat": 1}[style]
            for face in geometry["faces"]:
                vertical = abs(face["plane"]["normal"][2]) < .001
                assert face["material"].upper() == (OTHER_MATERIAL if vertical else MATERIAL)
            area, rise = (xy[0] + 32) * (xy[1] + 32), 64
            if style in ("gable", "shed"):
                close(geometry["volume"], area * rise / 2, style + " volume")
            if style == "flat":
                close(geometry["volume"], area * rise, "flat volume")
            if style == "gable":
                across = 1 if axis == "x" else 0
                for face in top_faces:
                    n = face["plane"]["normal"]
                    close(abs(n[across] / n[2]), rise / ((xy[across] + 32) / 2), "gable slope")
            history_creation(h, result)
    pyramid = created(h, "brush_create_roof", {
        "mins": [0, 0, 0], "maxs": [128, 128, 0], "ridge_height": 64, "style": "hip"})
    geometry = info(h, pyramid["ids"][0])
    assert geometry["face_count"] == 5 and geometry["vertex_count"] == 5
    close(geometry["volume"], 128 * 128 * 64 / 3, "hip pyramid volume")
    history_creation(h, pyramid)
    before = solid_ids(h)
    failure(h, "brush_create_roof", {"mins": [0, 0, 0], "maxs": [128, 128, 0], "ridge_height": 0})
    assert solid_ids(h) == before


def test_wall_path(h):
    new_map(h)
    result = created(h, "brush_create_wall_path", {
        "points": [[0, 0], [256, 0], [256, 128]], "z": 16, "height": 96, "thickness": 8,
        "gaps": [{"segment": 0, "from": 64, "to": 96}], "material": MATERIAL}, 3)
    geometries = [info(h, sid) for sid in result["ids"]]
    for geometry in geometries:
        convex(geometry)
        assert geometry["face_count"] == 6
        assert all(f["material"].upper() == MATERIAL for f in geometry["faces"])
    for geometry, lo, hi in zip(geometries, ([0, -4, 16], [96, -4, 16], [252, -4, 16]),
                                ([64, 4, 112], [260, 4, 112], [260, 128, 112])):
        bounds(geometry, lo, hi)
    close(sum(g["volume"] for g in geometries), (256 - 32 + 128) * 8 * 96, "wall path pieces volume")
    assert not any(inside(g, [80, 0, 64]) for g in geometries)
    for point in ([257, -3, 64], [259, -1, 64], [253, 1, 64], [255, 3, 64]):
        owners = [g["id"] for g in geometries if inside(g, point)]
        assert len(owners) == 1, ("open right-angle joint coverage", point, owners)
    history_creation(h, result)
    result = created(h, "brush_create_wall_path", {
        "points": [[0, 0], [96, 128]], "z": 0, "height": 64, "thickness": 10,
        "gaps": [{"segment": 0, "from": 16, "to": 48},
                 {"segment": 0, "from": 32, "to": 64}]}, 2)
    close(sum(info(h, sid)["volume"] for sid in result["ids"]), (160 - 48) * 10 * 64, "angled path merged gaps")
    for sid in result["ids"]:
        convex(info(h, sid))
    history_creation(h, result)
    # A square's mitered trapezoids partition every corner without either the
    # old outer notch or the old inner overlap, for both path orientations.
    square = [[0, 0], [128, 0], [128, 128], [0, 128]]
    for points in (square, list(reversed(square))):
        result = created(h, "brush_create_wall_path", {
            "points": points, "closed": True, "z": 0, "height": 64, "thickness": 8}, 4)
        geometries = h.call_json("brush_info", {"ids": result["ids"], "detail": "full"})
        for geometry in geometries:
            convex(geometry)
            assert geometry["face_count"] == 6
        close(sum(g["volume"] for g in geometries), 4 * 128 * 8 * 64,
              "closed square perimeter * thickness * height")
        for x, y in square:
            for dx, dy in ((-3, -1), (-1, -3), (-3, 1), (1, -3),
                           (3, 1), (1, 3), (-1, 3), (3, -1)):
                point = [x + dx, y + dy, 32]  # Never on a corner bisector.
                owners = [g["id"] for g in geometries if inside(g, point)]
                assert len(owners) == 1, ("closed square corner coverage", points, point, owners)
        assert not any(inside(g, [64, 64, 32]) or inside(g, [-6, -6, 32]) for g in geometries)
        history_creation(h, result)

    # Known offset-line intersections for left/right, acute/obtuse, diagonal
    # incoming, and straight interior joints. Open endpoints remain square.
    for points, miter in (
            ([[-128, 0], [0, 0], [96, 128]], [-2.5, 5]),
            ([[-128, 0], [0, 0], [-96, 128]], [-10, 5]),
            ([[-128, 0], [0, 0], [96, -128]], [2.5, 5]),
            ([[-96, -128], [0, 0], [128, 0]], [-2.5, 5]),
            ([[0, -128], [0, 0], [0, 128]], [-5, 0])):
        result = created(h, "brush_create_wall_path", {
            "points": points, "z": 0, "height": 64, "thickness": 10}, 2)
        geometries = h.call_json("brush_info", {"ids": result["ids"], "detail": "full"})
        for geometry in geometries:
            convex(geometry)
            assert geometry["face_count"] == 6
            for sign in (-1, 1):
                assert any(all(abs(a - b) < .03 for a, b in zip(vertex, [sign * miter[0], sign * miter[1], 0]))
                           for vertex in geometry["vertices"]), (points, miter, geometry["vertices"])
        length = sum(math.dist(a, b) for a, b in zip(points, points[1:]))
        close(sum(g["volume"] for g in geometries), length * 10 * 64, "angled open path volume")
        norm = math.hypot(*miter)
        for lateral, longitudinal in itertools.product((-.5, .5), (-1, 1)):
            point = [lateral * miter[0] + longitudinal * miter[1] / norm,
                     lateral * miter[1] - longitudinal * miter[0] / norm, 32]
            owners = [g["id"] for g in geometries if inside(g, point)]
            assert len(owners) == 1, ("angled open joint coverage", points, point, owners)
        for endpoint, adjacent in ((points[0], points[1]), (points[-1], points[-2])):
            length = math.dist(endpoint, adjacent)
            outside = [endpoint[i] + (endpoint[i] - adjacent[i]) / length for i in range(2)] + [32]
            assert not any(inside(g, outside) for g in geometries), ("open endpoint must be square", points, outside)
        history_creation(h, result)

    # A gap can cross a miter tip: its survivors are convex prisms, not convex
    # hulls that refill the gap or bow-tie quads with crossed segment ends.
    result = created(h, "brush_create_wall_path", {
        "points": [[0, 0], [128, 0], [128, 128]], "z": 0, "height": 64, "thickness": 8,
        "gaps": [{"segment": 0, "from": 126, "to": 127}]}, 3)
    geometries = h.call_json("brush_info", {"ids": result["ids"], "detail": "full"})
    for geometry in geometries:
        convex(geometry)
    assert [g["face_count"] for g in geometries] == [7, 5, 6]
    for point in ([126.5, -2, 32], [126.5, 0, 32]):
        assert not any(inside(g, point) for g in geometries), ("gap must remain empty", point)
    close(sum(g["volume"] for g in geometries), (256 * 8 - 5.5) * 64, "gap clips the miter footprint")
    history_creation(h, result)
    result = created(h, "brush_create_wall_path", {
        "points": [[0, 0], [128, 0], [128, 128]], "closed": True,
        "z": 0, "height": 64, "thickness": 8}, 3)
    geometries = h.call_json("brush_info", {"ids": result["ids"], "detail": "full"})
    for geometry in geometries:
        convex(geometry)
    close(sum(g["volume"] for g in geometries), (256 + math.hypot(128, 128)) * 8 * 64,
          "angled closed path volume")
    history_creation(h, result)
    before = solid_ids(h)
    failure(h, "brush_create_wall_path", {
        "points": [[0, 0], [128, 0]], "z": 0, "height": 64, "thickness": 8,
        "gaps": [{"segment": 0, "from": 64, "to": 256}]})
    assert solid_ids(h) == before


def test_stairs(h):
    new_map(h)
    for direction, axis, sign in (("+x", 0, 1), ("-x", 0, -1), ("+y", 1, 1), ("-y", 1, -1)):
        result = created(h, "brush_create_stairs", {
            "start": [100, 200, 16], "direction": direction, "width": 64,
            "step_count": 5.0, "rise": 8, "run": 16, "material": MATERIAL,
            "face_materials": {"top": OTHER_MATERIAL}}, 5)
        for i, sid in enumerate(result["ids"]):
            geometry = info(h, sid)
            convex(geometry)
            close(geometry["bounds"]["mins"][2], 16)
            close(geometry["bounds"]["maxs"][2], 16 + (i + 1) * 8)
            along = [100, 200][axis]
            close(geometry["bounds"]["mins"][axis], along + (i if sign > 0 else -i - 1) * 16)
            close(geometry["bounds"]["maxs"][axis], along + (i + 1 if sign > 0 else -i) * 16)
            for face in geometry["faces"]:
                assert face["material"].upper() == (OTHER_MATERIAL if face["plane"]["normal"][2] > .9 else MATERIAL)
        history_creation(h, result)
    before = solid_ids(h)
    failure(h, "brush_create_stairs", {
        "start": [0, 0, 0], "direction": "+x", "width": 64, "step_count": 0, "rise": 8, "run": 16})
    assert solid_ids(h) == before


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe")
    parser.add_argument("--log", help="Optional Hammer MCP log file.")
    args = parser.parse_args()
    with HammerMcp(exe=args.exe, headless=True, log_file=args.log) as h:
        tools = {tool["name"]: tool for tool in h.tools()}
        assert TOOLS <= tools.keys(), "missing tools: %s" % sorted(TOOLS - tools.keys())
        h.call("map_new")
        for test in (test_creation, test_planes_and_points, test_hollow, test_carve,
                     test_clip, test_merge, test_vertices, test_transforms, test_directional_materials,
                     test_cut_box, test_roofs, test_wall_path, test_stairs):
            test(h)
            print("PASS:", test.__name__)
        h.call("map_close", {"discard_changes": True})
    print("PASS: all brush tools, numeric geometry and undo/redo")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
