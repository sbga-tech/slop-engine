"""End-to-end test for the displacement tools (disp_*) against a real headless Hammer.

    python test_displacements.py [--exe <game>/bin/x64/hammer_mcp.exe]
"""
import argparse
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hammer_mcp_client import HammerMcp, McpError  # noqa: E402

FAILS = []


def check(cond, msg):
    if not cond:
        FAILS.append(msg)
        print("FAIL:", msg)
    else:
        print("ok:", msg)


def close(a, b, tol=1e-3):
    return abs(a - b) <= tol


def box_vmf(x0, y0, z0, x1, y1, z1, material="DEV/DEV_MEASUREGENERIC01B"):
    def side(plane, u, v):
        return ('side { "plane" "%s" "material" "%s" "uaxis" "[%s 0] 0.25" "vaxis" "[%s 0] 0.25" '
                '"rotation" "0" "lightmapscale" "16" "smoothing_groups" "0" }' % (plane, material, u, v))

    sides = [
        side("(%g %g %g) (%g %g %g) (%g %g %g)" % (x0, y1, z1, x1, y1, z1, x1, y0, z1), "1 0 0", "0 -1 0"),  # top
        side("(%g %g %g) (%g %g %g) (%g %g %g)" % (x0, y0, z0, x1, y0, z0, x1, y1, z0), "1 0 0", "0 -1 0"),  # bottom
        side("(%g %g %g) (%g %g %g) (%g %g %g)" % (x0, y1, z1, x0, y0, z1, x0, y0, z0), "0 1 0", "0 0 -1"),  # west
        side("(%g %g %g) (%g %g %g) (%g %g %g)" % (x1, y1, z0, x1, y0, z0, x1, y0, z1), "0 1 0", "0 0 -1"),  # east
        side("(%g %g %g) (%g %g %g) (%g %g %g)" % (x1, y1, z1, x0, y1, z1, x0, y1, z0), "1 0 0", "0 0 -1"),  # north
        side("(%g %g %g) (%g %g %g) (%g %g %g)" % (x1, y0, z0, x0, y0, z0, x0, y0, z1), "1 0 0", "0 0 -1"),  # south
    ]
    return "solid {\n" + "\n".join(sides) + "\n}\n"


def make_box(h, x0, y0, z0, x1, y1, z1):
    """Inserts a box and returns (solid_id, top_face_id)."""
    res = h.call_json("vmf_insert", {"vmf": box_vmf(x0, y0, z0, x1, y1, z1)})
    sid = res["ids"][0]
    solid = h.call_json("object_get", {"ids": [sid], "detail": "full"})["objects"][0]
    top = next((f["id"] for f in solid["faces"] if f["normal"][2] > 0.99), None)
    assert top is not None, "upward face not found in object_get output: %r" % solid
    return sid, top


def by_xy(positions):
    return {(round(p[0], 2), round(p[1], 2)): p for p in positions}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe")
    ap.add_argument("--log")
    args = ap.parse_args()

    with HammerMcp(exe=args.exe, headless=True, log_file=args.log) as h:
        h.call("map_new")

        # --- create ------------------------------------------------------------------------------
        sid_a, top_a = make_box(h, -256, -256, 0, 256, 256, 64)
        # Reject the complete batch before either creating a displacement or adding an undo step.
        planes = [
            "(1280 0 0) (1024 0 256) (1024 256 0)",
            "(1024 0 0) (1024 256 0) (1024 0 256)",
            "(1024 0 0) (1024 0 256) (1280 0 0)",
            "(1024 0 0) (1280 0 0) (1024 256 0)",
        ]
        tetra = "solid {\n" + "\n".join(
            'side { "plane" "%s" "material" "DEV/DEV_MEASUREGENERIC01B" '
            '"uaxis" "[1 0 0 0] 0.25" "vaxis" "[0 -1 0 0] 0.25" "lightmapscale" "16" }' % p
            for p in planes) + "\n}\n"
        tetra_id = h.call_json("vmf_insert", {"vmf": tetra})["ids"][0]
        tetra_obj = h.call_json("object_get", {"ids": [tetra_id], "detail": "full"})["objects"][0]
        triangle = next(f["id"] for f in tetra_obj["faces"] if len(f["points"]) == 3)
        try:
            h.call("disp_create", {"faces": [top_a, triangle], "power": 3})
            check(False, "disp_create mixed quad/triangle batch must fail")
        except McpError:
            check(h.call_json("disp_list")["count"] == 0, "invalid batch creates no displacement")
        h.call("undo")
        try:
            h.call("object_get", {"ids": [tetra_id]})
            check(False, "invalid batch must not add an undo step")
        except McpError:
            check(True, "invalid batch leaves undo at the previous VMF insertion")

        res = h.call_json("disp_create", {"faces": [top_a], "power": 3})
        d = res["displacements"][0]
        check(d["power"] == 3 and d["vertex_count"] == 81 and d["width"] == 9, "disp_create power 3 -> 81 verts")
        check(d["face_id"] == top_a and d["solid"] == sid_a, "disp_create reports face/solid ids")

        g = h.call_json("disp_get", {"face": top_a})
        check(len(g["positions"]) == 81 and len(g["alphas"]) == 81 and len(g["distances"]) == 81, "disp_get grid sizes")
        check(all(close(p[2], 64) for p in g["positions"]), "fresh displacement is flat at z=64")
        check(close(g["positions"][0][0], g["start_position"][0]) and close(g["positions"][0][1], g["start_position"][1]),
              "vertex 0 is the start position")
        check(all(close(n[2], 1) for n in g["offset_normals"]), "offset normals = face normal")
        # {solid, face} addressing
        g2 = h.call_json("disp_get", {"face": {"solid": sid_a, "face": d["face"]}, "include": ["positions"]})
        check(g2["positions"] == g["positions"] and "alphas" not in g2, "disp_get via {solid, face} and include filter")
        metadata = h.call_json("disp_get", {"face": top_a, "include": []})
        check("positions" not in metadata and metadata["vertex_count"] == 81, "empty include returns metadata only")

        # duplicate create rejected
        try:
            h.call("disp_create", {"faces": [top_a], "power": 2})
            check(False, "disp_create on existing displacement must fail")
        except McpError:
            check(True, "disp_create on existing displacement rejected")

        lst = h.call_json("disp_list")
        check(lst["count"] == 1 and lst["displacements"][0]["face_id"] == top_a, "disp_list shows the displacement")

        # undo removes the displacement
        h.call("undo")
        check(h.call_json("disp_list")["count"] == 0, "undo of disp_create removes it")
        h.call("redo")
        check(h.call_json("disp_list")["count"] == 1, "redo restores it")

        # --- paint -------------------------------------------------------------------------------
        h.call_json("disp_paint", {"faces": [top_a], "center": [0, 0, 64], "radius": 200, "mode": "raise", "amount": 32})
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions", "distances", "normals"]})
        pos = by_xy(g["positions"])
        check(close(pos[(0.0, 0.0)][2], 96), "centre vertex raised by 32 (got %.3f)" % pos[(0.0, 0.0)][2])
        w = 0.5 + 0.5 * math.cos(64.0 / 200.0 * math.pi)
        check(close(pos[(64.0, 0.0)][2], 64 + 32 * w), "vertex at 64 units raised by %.3f (got %.3f)" % (32 * w, pos[(64.0, 0.0)][2]))
        check(close(pos[(-256.0, -256.0)][2], 64), "corner outside brush unchanged")
        centre_index = g["positions"].index(pos[(0.0, 0.0)])
        check(close(g["distances"][centre_index], 32) and close(g["normals"][centre_index][2], 1),
              "distance/normal recomputed by Hammer (dist=%.3f)" % g["distances"][centre_index])

        h.call("undo")
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions"]})
        check(all(close(p[2], 64) for p in g["positions"]), "undo of disp_paint restores the flat surface")
        h.call("redo")

        # lower with an axis direction and hard falloff
        h.call_json("disp_paint", {"faces": [top_a], "center": [0, 0, 64], "radius": 50, "mode": "lower", "amount": 10,
                                   "direction": "z", "falloff": "none"})
        pos = by_xy(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"])
        check(close(pos[(0.0, 0.0)][2], 86), "lower along z by 10 (got %.3f)" % pos[(0.0, 0.0)][2])

        # set height above the base face
        h.call_json("disp_paint", {"faces": [top_a], "center": [0, 0, 64], "radius": 50, "mode": "set", "amount": 20,
                                   "falloff": "none"})
        pos = by_xy(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"])
        check(close(pos[(0.0, 0.0)][2], 84), "set height 20 above base (got %.3f)" % pos[(0.0, 0.0)][2])

        # smooth flattens the bump
        before = pos[(0.0, 0.0)][2]
        h.call_json("disp_paint", {"faces": [top_a], "center": [0, 0, 64], "radius": 200, "mode": "smooth", "amount": 1})
        pos = by_xy(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"])
        check(64 < pos[(0.0, 0.0)][2] < before, "smooth lowers the peak (%.3f -> %.3f)" % (before, pos[(0.0, 0.0)][2]))

        # --- alphas / disp_set -------------------------------------------------------------------
        r = h.call_json("disp_set", {"face": top_a, "alphas": [128] * 81})
        check(r["updated"]["alphas"] == 81, "disp_set full alpha grid")
        h.call_json("disp_set", {"face": top_a, "alphas": [{"index": 0, "value": 255}, {"index": 80, "value": 300}]})
        al = h.call_json("disp_get", {"face": top_a, "include": ["alphas"]})["alphas"]
        check(close(al[0], 255) and close(al[1], 128) and close(al[80], 255), "sparse alpha set + clamp to 255")
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions"]})
        corner = next(i for i, p in enumerate(g["positions"]) if close(p[0], -256) and close(p[1], -256))
        before_alpha = al[corner]
        h.call_json("disp_paint", {"faces": [top_a], "center": [-256, -256, 64], "radius": 10, "mode": "alpha",
                                   "amount": -100, "falloff": "none"})
        al = h.call_json("disp_get", {"face": top_a, "include": ["alphas"]})["alphas"]
        check(close(al[corner], max(0, before_alpha - 100)), "alpha paint lowers corner alpha (got %.1f)" % al[corner])

        r = h.call_json("disp_set", {"face": top_a, "distances": [{"index": 40, "value": 10}],
                                     "normals": [{"index": 40, "value": [0, 0, 1]}]})
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions", "distances"]})
        check(close(g["distances"][40], 10) and close(g["positions"][40][2], 74), "disp_set distance -> position rebuilt")
        h.call_json("disp_set", {"face": top_a, "offsets": [{"index": 40, "value": [0, 0, 5]}]})
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions", "offsets"]})
        check(close(g["offsets"][40][2], 5) and close(g["positions"][40][2], 79), "disp_set offset adds to the position")

        before_full_set = g["positions"]
        h.call_json("disp_set", {"face": top_a, "distances": [2] * 81,
                                 "normals": [[0, 0, 1]] * 81, "offsets": [[0, 0, 3]] * 81})
        full = h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"]
        check(all(close(p[2], 69) for p in full), "disp_set full distance/normal/offset grids")
        h.call("undo")
        check(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"] == before_full_set,
              "undo of disp_set restores vertex channels")

        # --- power / flags -----------------------------------------------------------------------
        r = h.call_json("disp_set_power", {"faces": [top_a], "power": 4})
        check(r["displacements"][0]["vertex_count"] == 289, "disp_set_power 4 -> 289 verts")
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions"]})
        check(len(g["positions"]) == 289, "disp_get after resample")
        h.call("undo")
        check(h.call_json("disp_get", {"face": top_a, "include": []})["vertex_count"] == 81, "undo of disp_set_power")

        r = h.call_json("disp_set_flags", {"faces": [top_a], "no_physics_collide": True, "no_ray_collide": True})
        fl = r["displacements"][0]["flags"]
        check(fl["no_physics_collide"] and fl["no_ray_collide"] and not fl["no_hull_collide"], "disp_set_flags sets flags")
        fl = h.call_json("disp_set_flags", {"faces": [top_a], "no_physics_collide": False})["displacements"][0]["flags"]
        check(not fl["no_physics_collide"] and fl["no_ray_collide"], "disp_set_flags clears only the given flag")
        h.call("undo")
        fl = h.call_json("disp_get", {"face": top_a, "include": []})["flags"]
        check(fl["no_physics_collide"] and fl["no_ray_collide"], "undo restores collision flags")

        # --- second displacement, sew ------------------------------------------------------------
        sid_b, top_b = make_box(h, 256, -256, 0, 768, 256, 64)
        h.call_json("disp_create", {"faces": [top_b], "power": 3})
        # flatten A, then raise A's shared edge only
        h.call_json("disp_heightmap", {"faces": [top_a], "heights": [[0, 0], [0, 0]]})
        h.call_json("disp_paint", {"faces": [top_a], "center": [256, 0, 64], "radius": 150, "mode": "raise", "amount": 40,
                                   "falloff": "none"})
        pa = by_xy(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"])
        pb = by_xy(h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"])
        shared = [k for k in pa if close(k[0], 256) and k in pb]
        check(len(shared) == 9, "9 shared edge vertices between A and B")
        check(any(not close(pa[k][2], pb[k][2]) for k in shared), "edge mismatched before sewing")

        h.call_json("disp_sew", {"faces": [top_a, top_b]})
        ga = h.call_json("disp_get", {"face": top_a, "include": ["positions"]})
        pa = by_xy(ga["positions"])
        pb = by_xy(h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"])
        check(all(close(pa[k][2], pb[k][2]) for k in shared), "shared edge equal after sewing")
        check(close(pa[(256.0, 0.0)][2], 84), "sewn edge is the average of both sides (got %.3f)" % pa[(256.0, 0.0)][2])
        check(ga["neighbors"][2] == top_b or ga["neighbors"].count(top_b) == 1, "A lists B as an edge neighbour: %r" % ga["neighbors"])

        h.call("undo")
        pb = by_xy(h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"])
        restored_a = by_xy(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"])
        check(all(close(pb[k][2], 64) for k in shared) and close(restored_a[(256.0, 0.0)][2], 104),
              "undo of disp_sew restores both original edges")
        h.call("redo")

        # --- heightmap across both displacements -------------------------------------------------
        before_heightmap_a = h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"]
        before_heightmap_b = h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"]
        r = h.call_json("disp_heightmap", {"faces": [top_a, top_b], "heights": [[0, 0, 0], [0, 64, 0], [0, 0, 0]]})
        check(r["vertices_modified"] == 162 and close(r["bounds"][0][0], -256) and close(r["bounds"][1][0], 768),
              "heightmap over both faces (bounds %r)" % r["bounds"])
        pa = by_xy(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"])
        pb = by_xy(h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"])
        check(close(pa[(256.0, 0.0)][2], 128) and close(pb[(256.0, 0.0)][2], 128), "heightmap peak at the shared centre")
        check(all(close(pa[k][2], pb[k][2]) for k in shared), "heightmap gives matching shared edges")
        check(close(pa[(0.0, 0.0)][2], 96), "bilinear sample halfway to the peak (got %.3f)" % pa[(0.0, 0.0)][2])
        h.call("undo")
        check(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"] == before_heightmap_a
              and h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"] == before_heightmap_b,
              "undo of heightmap restores both surfaces")
        h.call("redo")
        h.call_json("disp_heightmap", {"faces": [top_a, top_b], "heights": [[0, 8], [0, 8]],
                                       "bounds": [[-256, -256], [768, 256]], "scale": 2})
        scaled_a = by_xy(h.call_json("disp_get", {"face": top_a, "include": ["positions"]})["positions"])
        scaled_b = by_xy(h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"])
        check(close(scaled_a[(0.0, 0.0)][2], 68) and close(scaled_b[(512.0, 0.0)][2], 76),
              "heightmap uses explicit world-XY bounds and scale")
        h.call("undo")

        # --- noise / subdivide -------------------------------------------------------------------
        before = h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"]
        h.call_json("disp_noise", {"faces": [top_b], "min": -8, "max": 8})
        after = h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"]
        deltas = [a[2] - b[2] for a, b in zip(after, before)]
        check(any(abs(x) > 1e-3 for x in deltas) and all(-8.01 <= x <= 8.01 for x in deltas), "noise within [-8, 8]")
        h.call("undo")
        check(h.call_json("disp_get", {"face": top_b, "include": ["positions"]})["positions"] == before, "undo of noise")

        # A folded pair exercises subdivision of the base mesh (a coplanar pair stays planar).
        solid_a = h.call_json("object_get", {"ids": [sid_a], "detail": "full"})["objects"][0]
        west_a = next(f["id"] for f in solid_a["faces"] if f["normal"][0] < -0.99)
        h.call_json("disp_create", {"faces": [west_a], "power": 3})
        before_subdiv = h.call_json("disp_get", {"face": top_a, "include": ["positions", "offsets"]})
        h.call_json("disp_subdivide", {"faces": [top_a, west_a]})
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions", "offsets"]})
        check(len(g["positions"]) == 81 and g["offsets"] != before_subdiv["offsets"], "subdivide rounds a folded pair")
        h.call("undo")
        g = h.call_json("disp_get", {"face": top_a, "include": ["positions", "offsets"]})
        check(g["positions"] == before_subdiv["positions"] and g["offsets"] == before_subdiv["offsets"],
              "undo of subdivide restores the original surface")
        h.call_json("disp_destroy", {"faces": [west_a]})

        # --- destroy -----------------------------------------------------------------------------
        h.call_json("disp_destroy", {"faces": [top_a, top_b]})
        check(h.call_json("disp_list")["count"] == 0, "disp_destroy removes both")
        h.call("undo")
        check(h.call_json("disp_list")["count"] == 2, "undo of disp_destroy restores both")

        h.call("map_close", {"discard_changes": True})

    if FAILS:
        print("\n%d check(s) failed" % len(FAILS))
        return 1
    print("\nall displacement checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
