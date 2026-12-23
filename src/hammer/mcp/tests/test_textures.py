"""End-to-end test of the texture tools against a real (headless) Hammer.

    python test_textures.py [--exe <game>/bin/x64/hammer_mcp.exe]

Exits non-zero on the first failed assertion. Preview PNGs are written to %TEMP%/hammer_mcp_textures/.
"""
import argparse
import json
import math
import os
import struct
import sys
import tempfile
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from hammer_mcp_client import HammerMcp, McpError  # noqa: E402

TEX_A = "dev/dev_measuregeneric01b"
TEX_B = "dev/dev_measurewall01a"
OUT_DIR = os.path.join(tempfile.gettempdir(), "hammer_mcp_textures")


def box_vmf(x0, y0, z0, x1, y1, z1, material=TEX_A, scale=0.25):
    def side(p, u, v):
        return (
            "\tside\n\t{\n"
            f'\t\t"plane" "({p[0]}) ({p[1]}) ({p[2]})"\n'
            f'\t\t"material" "{material}"\n'
            f'\t\t"uaxis" "[{u} 0] {scale}"\n'
            f'\t\t"vaxis" "[{v} 0] {scale}"\n'
            '\t\t"rotation" "0"\n\t\t"lightmapscale" "16"\n\t\t"smoothing_groups" "0"\n\t}\n'
        )

    sides = [
        side([f"{x0} {y1} {z1}", f"{x1} {y1} {z1}", f"{x1} {y0} {z1}"], "1 0 0", "0 -1 0"),  # top
        side([f"{x0} {y0} {z0}", f"{x1} {y0} {z0}", f"{x1} {y1} {z0}"], "1 0 0", "0 -1 0"),  # bottom
        side([f"{x0} {y1} {z1}", f"{x0} {y0} {z1}", f"{x0} {y0} {z0}"], "0 1 0", "0 0 -1"),  # west
        side([f"{x1} {y1} {z0}", f"{x1} {y0} {z0}", f"{x1} {y0} {z1}"], "0 1 0", "0 0 -1"),  # east
        side([f"{x1} {y1} {z1}", f"{x0} {y1} {z1}", f"{x0} {y1} {z0}"], "1 0 0", "0 0 -1"),  # north
        side([f"{x1} {y0} {z0}", f"{x0} {y0} {z0}", f"{x0} {y0} {z1}"], "1 0 0", "0 0 -1"),  # south
    ]
    return "solid\n{\n" + "".join(sides) + "}\n"


def png_size(data):
    assert data[:8] == b"\x89PNG\r\n\x1a\n", "not a PNG"
    w, h = struct.unpack(">II", data[16:24])
    return w, h


def png_pixels(data):
    """Decodes an 8-bit RGB/RGBA PNG (non-interlaced) into (w, h, channels, bytes)."""
    w, h = png_size(data)
    ctype = data[25]
    channels = {2: 3, 6: 4}[ctype]
    pos, idat = 8, b""
    while pos < len(data):
        (ln,) = struct.unpack(">I", data[pos:pos + 4])
        tag = data[pos + 4:pos + 8]
        if tag == b"IDAT":
            idat += data[pos + 8:pos + 8 + ln]
        pos += 12 + ln
    raw = zlib.decompress(idat)
    stride = w * channels
    out = bytearray(w * h * channels)
    prev = bytearray(stride)
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - channels] if i >= channels else 0
            b = prev[i]
            c = prev[i - channels] if i >= channels else 0
            if f == 1:
                line[i] = (line[i] + a) & 255
            elif f == 2:
                line[i] = (line[i] + b) & 255
            elif f == 3:
                line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if pa <= pb and pa <= pc else (b if pb <= pc else c)
                line[i] = (line[i] + pred) & 255
        out[y * stride:(y + 1) * stride] = line
        prev = line
    return w, h, channels, bytes(out)


def approx(a, b, eps=1e-3):
    return abs(a - b) <= eps


def vec_approx(a, b, eps=1e-3):
    return len(a) == len(b) and all(approx(x, y, eps) for x, y in zip(a, b))


def cross(a, b):
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def normalize(v):
    l = math.sqrt(dot(v, v))
    return [x / l for x in v]


def rotate_about(v, axis, deg):
    """Rodrigues rotation of v around unit axis by deg (counterclockwise)."""
    c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    k = axis
    kxv = cross(k, v)
    kdv = dot(k, v)
    return [v[i] * c + kxv[i] * s + k[i] * kdv * (1 - c) for i in range(3)]


def solid_faces(h, solid_id):
    res = h.call_json("object_get", {"ids": [solid_id], "detail": "full"})
    objs = res["objects"] if isinstance(res, dict) and "objects" in res else res
    o = objs[0] if isinstance(objs, list) else objs
    return o["faces"]


def face_by_normal(faces, normal):
    for f in faces:
        n = f["plane"]["normal"] if isinstance(f["plane"], dict) else f["plane"][0]
        if vec_approx(n, normal, 1e-3):
            return f
    raise AssertionError(f"no face with normal {normal}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", default=None)
    args = ap.parse_args()
    os.makedirs(OUT_DIR, exist_ok=True)
    checks = 0

    def check(cond, msg):
        nonlocal checks
        checks += 1
        if not cond:
            raise AssertionError(msg)
        print("  ok:", msg)

    with HammerMcp(exe=args.exe, headless=True) as h:
        st = h.call_json("hammer_status")
        check(st["ready"], "hammer ready")

        # --- browsing ---------------------------------------------------------------------------
        r = h.call_json("texture_search", {"query": "dev/", "limit": 10})
        check(r["total"] > 10 and len(r["results"]) == 10, f"texture_search dev/ -> {r['total']} materials")
        check(set(r) == {"total", "offset", "results", "truncated"} and r["offset"] == 0 and r["truncated"],
              "texture_search uses the exact paginated search response")
        names = [e["name"].lower() for e in r["results"]]
        check(names == sorted(names), "texture_search defaults to ascending name order")
        check(all("dev/" in e["name"].lower() for e in r["results"]), "dev/ results match the query")
        check(all(e["width"] >= 0 and e["height"] >= 0 for e in r["results"]) and
              any(e["width"] > 0 and e["height"] > 0 for e in h.call_json("texture_search", {"query": "dev/", "limit": 1000})["results"]),
              "texture_search reports native dimensions (some dev/ effects have no image size)")
        r = h.call_json("texture_search", {"query": "brick", "limit": 5})
        check(r["total"] > 0, f"texture_search brick -> {r['total']} materials")
        brick = r["results"][0]["name"]
        r2 = h.call_json("texture_search", {"query": "brick", "limit": 5, "offset": 2})
        check(r2["results"][0]["name"] == r["results"][2]["name"], "offset pagination")
        check(r2["offset"] == 2 and r2["truncated"] == (r2["total"] > 7), "search pagination metadata")
        terms = h.call_json("texture_search", {"query": "  MEASURE\tdev/  ", "limit": 1000, "sort": "name"})
        check(terms["total"] > 0 and all("measure" in e["name"].lower() and "dev/" in e["name"].lower()
                                      for e in terms["results"]), "search whitespace-separated terms use case-insensitive AND")
        check(any(e["name"].lower() == TEX_A for e in terms["results"]), "multi-term search finds non-adjacent reversed terms")
        sized = h.call_json("texture_search", {"query": "dev/ measure", "limit": 1000, "sort": "size"})
        size_keys = [(-e["width"] * e["height"], e["name"].lower()) for e in sized["results"]]
        check(sized["total"] == terms["total"] and size_keys == sorted(size_keys), "size sorting uses descending pixel area with name tie-break")
        end = h.call_json("texture_search", {"query": "dev/ measure", "offset": terms["total"] + 1})
        check(end["results"] == [] and not end["truncated"] and end["total"] == terms["total"], "search offset beyond end is empty and not truncated")
        empty = h.call_json("texture_search", {"query": "dev/ no_such_texture_xyz"})
        check(empty == {"total": 0, "offset": 0, "results": [], "truncated": False}, "multi-term no-match response")
        r = h.call_json("texture_search", {"query": "dev/", "keyword": "dev"})
        check(r["total"] > 0 and all("dev" in e["keywords"].lower() for e in r["results"]), "keyword filter")
        keywords = h.call_json("texture_keywords")["keywords"]
        check(isinstance(keywords, list) and any("dev" in k.lower() for k in keywords), "texture_keywords contains loaded developer keywords")
        kp = h.call_json("texture_keywords", {"limit": 1})
        check(len(kp["keywords"]) == 1 and kp["truncated"] == (kp["total"] > 1), "texture_keywords is paginated")
        kp_next = h.call_json("texture_keywords", {"limit": 1, "offset": 1})
        check(kp_next["offset"] == 1 and kp_next["keywords"] == keywords[1:2], "texture_keywords offset pagination")

        info = h.call_json("texture_info", {"name": TEX_A})
        check(info["name"].lower() == TEX_A and info["width"] > 0 and not info["dummy"], f"texture_info {TEX_A}: {info['width']}x{info['height']}")
        try:
            h.call("texture_info", {"name": "no/such_material_xyz"})
            check(False, "unknown material rejected")
        except McpError as e:
            check("unknown material" in str(e), "unknown material rejected")

        # --- previews ---------------------------------------------------------------------------
        texts, images, _ = h.call("texture_preview", {"names": [TEX_A], "size": 128})
        check(len(images) == 1 and images[0][0] == "image/png", "single preview returns a PNG")
        check(json.loads(texts[0])["textures"][0]["has_image"], "single preview has material-system image data")
        w, hgt, ch, px = png_pixels(images[0][1])
        with open(os.path.join(OUT_DIR, "preview_single.png"), "wb") as f:
            f.write(images[0][1])
        check(w >= 128 and hgt >= 128, f"single preview size {w}x{hgt}")
        samples = {px[(y * w + x) * ch:(y * w + x) * ch + 3] for y in range(8, 128, 7) for x in range(8, 128, 7)}
        check(len(samples) > 1, "preview texture area contains real varied pixels (excluding labels)")
        texts, images, _ = h.call("texture_preview", {"names": [TEX_A, TEX_B, brick, "tools/toolsnodraw"], "size": 96})
        check(all(t["has_image"] for t in json.loads(texts[0])["textures"]), "every contact-sheet cell has real image data")
        w, hgt = png_size(images[0][1])
        with open(os.path.join(OUT_DIR, "preview_sheet.png"), "wb") as f:
            f.write(images[0][1])
        check(w >= 2 * 96 and hgt >= 2 * (96 + 16), f"contact sheet 2x2 grid {w}x{hgt}")

        # --- map + brushes ----------------------------------------------------------------------
        h.call("map_new")
        ins = h.call_json("vmf_insert", {"vmf": box_vmf(32, 0, 0, 96, 64, 64)})
        solid_a = ins["ids"][0]
        ins = h.call_json("vmf_insert", {"vmf": box_vmf(96, 0, 0, 160, 64, 64, material=TEX_B)})
        solid_b = ins["ids"][0]
        faces_a = solid_faces(h, solid_a)
        check(len(faces_a) == 6, "inserted box has 6 faces")
        top_a = face_by_normal(faces_a, [0, 0, 1])
        east_a = face_by_normal(faces_a, [1, 0, 0])

        used = h.call_json("texture_used")
        by_name = {m["material"].lower(): m for m in used["materials"]}
        check(by_name[TEX_A]["faces"] == 6 and by_name[TEX_B]["faces"] == 6, "texture_used counts faces per material")
        up = h.call_json("texture_used", {"limit": 1})
        check(up["total"] == 2 and len(up["materials"]) == 1 and up["truncated"], "texture_used is paginated")
        up_next = h.call_json("texture_used", {"limit": 1, "offset": 1})
        check(up_next["materials"] == used["materials"][1:] and not up_next["truncated"], "texture_used final-page pagination")
        usage_info = h.call_json("texture_info", {"name": TEX_A})
        check(usage_info["faces_in_map"] == 6 and usage_info["solids_in_map"] == 1 and "ids" not in usage_info,
              "texture_info default usage is compact")
        check(h.call_json("texture_info", {"name": TEX_A, "detail": "full"})["ids"] == [solid_a],
              "texture_info full detail includes solid ids")
        r = h.call_json("texture_search", {"used_in_map_only": True})
        check({e["name"].lower() for e in r["results"]} == {TEX_A, TEX_B}, "texture_search used_in_map_only")

        # --- apply ------------------------------------------------------------------------------
        r = h.call_json("texture_apply", {"material": TEX_B, "ids": [solid_a]})
        check(r == {"ids": [solid_a], "count": 6}, "texture_apply compact response")
        check(all(f["material"].lower() == TEX_B for f in solid_faces(h, solid_a)), "readback: all faces now " + TEX_B)
        h.call("undo")
        check(all(f["material"].lower() == TEX_A for f in solid_faces(h, solid_a)), "undo restores the material")
        r = h.call_json("texture_apply", {"material": brick, "faces": [top_a["id"], {"solid": solid_a, "face": 1}]})
        check(r["count"] == 2 and "faces" not in r, "texture_apply to a face id and a {solid, face} pair")
        mats = [f["material"].lower() for f in solid_faces(h, solid_a)]
        check(mats.count(brick.lower()) == 2, "readback: exactly two faces changed")
        h.call("undo")
        h.call("selection_set", {"ids": [solid_a]})
        r = h.call_json("texture_apply", {"material": TEX_B})
        check(r["count"] == 6 and r["ids"] == [solid_a], "texture_apply selection fallback")
        h.call("undo")

        # --- direction filters and combined material/scale edits ---------------------------------
        for direction, expected in [
            ("top", [top_a["id"]]),
            ("bottom", [face_by_normal(faces_a, [0, 0, -1])["id"]]),
            ("sides", [f["id"] for f in faces_a if abs(f["plane"]["normal"][2]) <= 0.1]),
            ({"normal": [5, 0, 0], "min_dot": 0.99}, [east_a["id"]]),
        ]:
            r = h.call_json("texture_apply", {"ids": [solid_a], "face_filter": direction, "material": TEX_B, "scale": 0.5})
            check(r == {"ids": [solid_a], "count": len(expected)}, f"texture_apply filtered count: {direction}")
            rb = solid_faces(h, solid_a)
            check({f["id"] for f in rb if f["material"].lower() == TEX_B} == set(expected),
                  f"readback only filtered face materials change: {direction}")
            check(all(f["scale"] == ([0.5, 0.5] if f["id"] in expected else [0.25, 0.25]) for f in rb),
                  f"combined scalar scale only changes filtered faces: {direction}")
            h.call("undo")
            check(all(f["material"].lower() == TEX_A and f["scale"] == [0.25, 0.25] for f in solid_faces(h, solid_a)),
                  f"undo restores filtered material and scale together: {direction}")
        for direction, normal in [("+x", [1, 0, 0]), ("-x", [-1, 0, 0]), ("+y", [0, 1, 0]),
                                  ("-y", [0, -1, 0]), ("+z", [0, 0, 1]), ("-z", [0, 0, -1])]:
            found = h.call_json("face_uv_get", {"ids": [solid_a], "face_filter": direction})
            check([f["id"] for f in found["faces"]] == [face_by_normal(faces_a, normal)["id"]],
                  f"face_uv_get direction {direction}")
        normal_found = h.call_json("face_uv_get", {"ids": [solid_a], "face_filter": {"normal": [0, 0, 8]}})
        check([f["id"] for f in normal_found["faces"]] == [top_a["id"]], "normal filter defaults min_dot and normalizes direction")
        diagonal = h.call_json("face_uv_get", {"ids": [solid_a], "face_filter": {"normal": [1, 0, 1], "min_dot": 0.7}})
        check({f["id"] for f in diagonal["faces"]} == {top_a["id"], east_a["id"]}, "custom min_dot selects a normal cone")
        explicit = h.call_json("face_uv_get", {"ids": [solid_a], "faces": [east_a["id"], top_a["id"]], "face_filter": "top"})
        check({f["id"] for f in explicit["faces"]} == {top_a["id"], east_a["id"]} and len(explicit["faces"]) == 2,
              "face_filter affects ids-derived faces only and deduplicates explicit faces")
        r = h.call_json("texture_apply", {"ids": [solid_a], "face_filter": "top", "material": TEX_B,
                                         "uv_scale": [0.5, 0.125], "detail": "full"})
        check(r["ids"] == [solid_a] and r["count"] == 1 and len(r["faces"]) == 1 and
              r["faces"][0]["scale"] == [0.5, 0.125], "texture_apply uv_scale pair and opt-in full detail")
        h.call("undo")
        r = h.call_json("face_uv_set", {"ids": [solid_a], "face_filter": "sides", "uv_scale": 0.5, "shift": [4, 8]})
        check(r == {"ids": [solid_a], "count": 4}, "face_uv_set compact response and uniform uv_scale shortcut")
        rb = h.call_json("face_uv_get", {"ids": [solid_a]})["faces"]
        side_ids = {f["id"] for f in faces_a if abs(f["plane"]["normal"][2]) <= 0.1}
        check(all(f["scale"] == ([0.5, 0.5] if f["id"] in side_ids else [0.25, 0.25]) and
                  f["shift"] == ([4, 8] if f["id"] in side_ids else [0, 0]) for f in rb),
              "face_uv_set sides only changes vertical-face mappings")
        page = h.call_json("face_uv_get", {"ids": [solid_a], "limit": 2, "offset": 1})
        check(page["total"] == 6 and page["offset"] == 1 and len(page["faces"]) == 2 and page["truncated"],
              "face_uv_get is paginated")
        h.call("undo")
        r = h.call_json("face_uv_set", {"ids": [solid_a], "face_filter": "bottom", "scale": 0.75})
        check(r["count"] == 1 and h.call_json("face_uv_get", {"ids": [solid_a], "face_filter": "bottom"})["faces"][0]["scale"] == [0.75, 0.75],
              "face_uv_set scalar scale shortcut")
        h.call("undo")
        for tool, extra in [("face_uv_justify", {"mode": "fit"}), ("face_uv_align", {"mode": "face"})]:
            r = h.call_json(tool, {"ids": [solid_a], "face_filter": "top", **extra})
            check(r == {"ids": [solid_a], "count": 1}, f"{tool} accepts face_filter and is compact by default")
            h.call("undo")
        for tool, bad in [
            ("texture_apply", {"ids": [solid_a], "material": TEX_B, "scale": 0}),
            ("face_uv_set", {"ids": [solid_a], "scale": 0.5, "uv_scale": 0.25}),
            ("face_uv_get", {"faces": [top_a["id"]], "face_filter": "top"}),
            ("face_uv_get", {"ids": [solid_a], "face_filter": {"normal": [0, 0, 0]}}),
            ("face_uv_get", {"ids": [solid_a], "face_filter": {"normal": [0, 0, 1], "min_dot": 2}}),
            ("face_uv_get", {"ids": [solid_a], "face_filter": "ceiling"}),
            ("texture_search", {"query": "dev/", "sort": "pixels"}),
            ("texture_apply", {"ids": [solid_a], "material": TEX_B, "uv_scale": [0.5, 0]}),
            ("face_uv_get", {"faces": [{"solid": solid_a, "face": 0, "typo": True}]}),
        ]:
            try:
                h.call(tool, bad)
                check(False, f"{tool} rejects invalid scale/filter: {bad}")
            except McpError:
                check(True, f"{tool} rejects invalid scale/filter")

        # --- uv get / set -----------------------------------------------------------------------
        uv = h.call_json("face_uv_get", {"faces": [top_a["id"]]})["faces"][0]
        check(vec_approx(uv["uaxis"], [1, 0, 0]) and vec_approx(uv["vaxis"], [0, -1, 0]), "face_uv_get axes as inserted")
        check(uv["scale"] == [0.25, 0.25] and uv["shift"] == [0, 0] and uv["lightmap_scale"] == 16, "face_uv_get scale/shift/lightmap")
        check("world" in uv["alignment"] and "face" in uv["alignment"], "axis-aligned face is world+face aligned")
        tex_w, tex_h = uv["texture_size"]
        # Hammer's rescale mapping: scale *= old_size/new_size, shift /= old_size/new_size.
        nodraw = h.call_json("texture_info", {"name": "tools/toolsnodraw"})
        ratio = [tex_w / nodraw["width"], tex_h / nodraw["height"]]
        check(not vec_approx(ratio, [1, 1]), "rescale test uses different material dimensions")
        h.call("face_uv_set", {"faces": [top_a["id"]], "shift": [16, 32]})
        h.call("texture_apply", {"material": "tools/toolsnodraw", "faces": [top_a["id"]], "keep_alignment": True})
        f = h.call_json("face_uv_get", {"faces": [top_a["id"]]})["faces"][0]
        check(vec_approx(f["scale"], [0.25 * ratio[0], 0.25 * ratio[1]]) and
              vec_approx(f["shift"], [16 / ratio[0], 32 / ratio[1]]), "texture_apply keep_alignment uses Hammer's dimension ratios")
        h.call("undo")
        f = h.call_json("face_uv_get", {"faces": [top_a["id"]]})["faces"][0]
        check(f["material"].lower() == TEX_A and f["scale"] == [0.25, 0.25] and f["shift"] == [16, 32],
              "undo restores material and mapping after keep_alignment")
        h.call("texture_apply", {"material": "tools/toolsnodraw", "faces": [top_a["id"]], "keep_alignment": True, "scale": 0.5})
        overridden = h.call_json("face_uv_get", {"faces": [top_a["id"]]})["faces"][0]
        check(overridden["scale"] == [0.5, 0.5], "explicit scale overrides material-dimension rescaling")
        h.call("undo")
        h.call("undo")

        r = h.call_json("face_uv_set", {"faces": [top_a["id"]], "shift": [16, 32], "scale": [0.5, 0.125], "lightmap_scale": 32, "detail": "full"})
        f = r["faces"][0]
        check(f["shift"] == [16, 32] and f["scale"] == [0.5, 0.125] and f["lightmap_scale"] == 32, "face_uv_set shift/scale/lightmap")
        rb = face_by_normal(solid_faces(h, solid_a), [0, 0, 1])
        check(rb["scale"] == [0.5, 0.125] and rb["lightmap_scale"] == 32, "object_get readback matches face_uv_set")

        r = h.call_json("face_uv_set", {"faces": [top_a["id"]], "rotation": 90, "detail": "full"})
        f = r["faces"][0]
        n = normalize(cross([0, -1, 0], [1, 0, 0]))  # texture normal = V x U
        exp_u, exp_v = rotate_about([1, 0, 0], n, 90), rotate_about([0, -1, 0], n, 90)
        check(vec_approx(f["uaxis"], exp_u) and vec_approx(f["vaxis"], exp_v) and f["rotation"] == 90,
              f"rotation 90 rotates axes around the texture normal: u={f['uaxis']} v={f['vaxis']}")
        r = h.call_json("face_uv_set", {"faces": [top_a["id"]], "rotation": 0, "detail": "full"})
        f = r["faces"][0]
        check(vec_approx(f["uaxis"], [1, 0, 0]) and vec_approx(f["vaxis"], [0, -1, 0]), "rotation back to 0 restores the axes")
        r = h.call_json("face_uv_set", {"faces": [top_a["id"]], "uaxis": [0, 2, 0], "vaxis": [-1, 0, 0], "detail": "full"})
        f = r["faces"][0]
        check(vec_approx(f["uaxis"], [0, 1, 0]) and vec_approx(f["vaxis"], [-1, 0, 0]), "raw axes are normalized")
        h.call("undo")
        h.call("undo")
        h.call("undo")
        h.call("undo")
        uv = h.call_json("face_uv_get", {"faces": [top_a["id"]]})["faces"][0]
        check(vec_approx(uv["uaxis"], [1, 0, 0]) and uv["scale"] == [0.25, 0.25] and uv["shift"] == [0, 0] and uv["lightmap_scale"] == 16,
              "undo x4 restores the original mapping")
        h.call("face_uv_set", {"faces": [top_a["id"]], "rotation": 45})
        f = h.call_json("face_uv_set", {"faces": [top_a["id"]], "uaxis": [1, 0, 0], "vaxis": [0, -1, 0], "detail": "full"})["faces"][0]
        check(f["rotation"] == 0 and vec_approx(f["uaxis"], [1, 0, 0]), "raw axes reset stale rotation")
        h.call("face_uv_set", {"faces": [top_a["id"]], "rotation": 45})
        f = h.call_json("face_uv_set", {"faces": [top_a["id"]], "uaxis": [1, 0, 0], "vaxis": [0, -1, 0], "rotation": 90, "detail": "full"})["faces"][0]
        check(f["rotation"] == 90 and vec_approx(f["uaxis"], exp_u) and vec_approx(f["vaxis"], exp_v),
              "raw axes with rotation use the supplied axes as the zero-rotation basis")
        for _ in range(4):
            h.call("undo")

        # --- justify ----------------------------------------------------------------------------
        # Top face spans x 32..96 (U), y 0..64 (V = -y). Hammer: TopLeft = min(dot(p, axis) / scale).
        for mode, expected in [
            ("left", [math.fmod(-32 / 0.3, tex_w), 11]),
            ("right", [math.fmod(tex_w - 96 / 0.3, tex_w), 11]),
            ("top", [7, math.fmod(64 / 0.2, tex_h)]),
            ("bottom", [7, 0]),
        ]:
            h.call("face_uv_set", {"faces": [top_a["id"]], "shift": [7, 11], "scale": [0.3, 0.2]})
            f = h.call_json("face_uv_justify", {"faces": [top_a["id"]], "mode": mode, "detail": "full"})["faces"][0]
            check(vec_approx(f["shift"], expected), f"justify {mode}: shift={f['shift']} expected={expected}")
            h.call("undo")
            h.call("undo")
        r = h.call_json("face_uv_justify", {"faces": [top_a["id"]], "mode": "left", "detail": "full"})
        f = r["faces"][0]
        check(approx(f["shift"][0], math.fmod(-32 / 0.25, tex_w)), f"justify left: shift u = {f['shift'][0]}")
        r = h.call_json("face_uv_justify", {"faces": [top_a["id"]], "mode": "fit", "detail": "full"})
        f = r["faces"][0]
        exp_scale = [64 / tex_w, 64 / tex_h]
        exp_u = math.fmod(-32 / exp_scale[0], tex_w)
        exp_v = math.fmod(64 / exp_scale[1], tex_h)
        check(vec_approx(f["scale"], exp_scale) and approx(f["shift"][0], exp_u) and approx(f["shift"][1], exp_v),
              f"justify fit: scale={f['scale']} shift={f['shift']} (expected {exp_scale}, [{exp_u}, {exp_v}])")
        r = h.call_json("face_uv_justify", {"faces": [top_a["id"]], "mode": "center", "detail": "full"})
        f = r["faces"][0]
        # center u = (128 + 384) / 2 at scale 0.125 -> -(256+768)/2 + w/2
        cu = -((32 + 96) / 2 / exp_scale[0]) + tex_w / 2
        cv = -((-64 + 0) / 2 / exp_scale[1]) + tex_h / 2
        check(approx(f["shift"][0], math.fmod(cu, tex_w)) and approx(f["shift"][1], math.fmod(cv, tex_h)), f"justify center: shift={f['shift']}")
        h.call("undo")
        h.call("undo")
        h.call("undo")
        # treat_as_one: top faces of both boxes (x 32..96 and 96..160) justified left against the union.
        top_b = face_by_normal(solid_faces(h, solid_b), [0, 0, 1])
        tex_b_w = h.call_json("texture_info", {"name": TEX_B})["width"]
        r = h.call_json("face_uv_justify", {"faces": [top_a["id"], top_b["id"]], "mode": "left", "treat_as_one": True, "detail": "full"})
        sh = {f["id"]: f["shift"][0] for f in r["faces"]}
        check(approx(sh[top_a["id"]], math.fmod(-128, tex_w)) and approx(sh[top_b["id"]], math.fmod(-128, tex_b_w)), f"treat_as_one left: normalized shifts ({sh})")
        h.call("undo")
        r = h.call_json("face_uv_justify", {"faces": [top_a["id"], top_b["id"]], "mode": "left", "detail": "full"})
        sh = {f["id"]: f["shift"][0] for f in r["faces"]}
        check(approx(sh[top_a["id"]], math.fmod(-128, tex_w)) and approx(sh[top_b["id"]], math.fmod(-96 / 0.25, tex_b_w)), f"separate left: normalized shifts ({sh})")
        h.call("undo")

        # --- align ------------------------------------------------------------------------------
        r = h.call_json("face_uv_set", {"faces": [east_a["id"]], "rotation": 30, "detail": "full"})
        f = r["faces"][0]
        check(vec_approx(f["uaxis"], rotate_about([0, 1, 0], [1, 0, 0], 30)) and
              vec_approx(f["vaxis"], rotate_about([0, 0, -1], [1, 0, 0], 30)), "rotated east-face axes follow Hammer's texture normal")
        r = h.call_json("face_uv_align", {"faces": [east_a["id"]], "mode": "world", "detail": "full"})
        f = r["faces"][0]
        check("world" in f["alignment"] and vec_approx(f["uaxis"], rotate_about([0, 1, 0], [1, 0, 0], 30)) and
              vec_approx(f["vaxis"], rotate_about([0, 0, -1], [1, 0, 0], 30)) and f["rotation"] == 30,
              f"align world preserves rotation on reset axes: {f['uaxis']} {f['vaxis']}")
        r = h.call_json("face_uv_align", {"faces": [east_a["id"]], "mode": "face", "detail": "full"})
        f = r["faces"][0]
        check("face" in f["alignment"] and approx(dot(f["uaxis"], [1, 0, 0]), 0) and approx(dot(f["vaxis"], [1, 0, 0]), 0), "align face: axes lie in the face plane")
        h.call("undo")
        h.call("undo")
        h.call("undo")
        f = h.call_json("face_uv_get", {"faces": [east_a["id"]]})["faces"][0]
        check(f["rotation"] == 0 and vec_approx(f["uaxis"], [0, 1, 0]) and vec_approx(f["vaxis"], [0, 0, -1]),
              "undo restores original axes and rotation after align operations")

        # --- replace ----------------------------------------------------------------------------
        r = h.call_json("texture_replace", {"find": TEX_B, "replace": TEX_A, "match": "exact"})
        check(r == {"ids": [solid_b], "count": 6}, "texture_replace compact response replaces the 6 faces of box B")
        check(all(f["material"].lower() == TEX_A for f in solid_faces(h, solid_b)), "readback after replace")
        h.call("undo")
        check(all(f["material"].lower() == TEX_B for f in solid_faces(h, solid_b)), "undo restores replaced materials")
        full_replace = h.call_json("texture_replace", {"find": TEX_B, "replace": TEX_A, "detail": "full"})
        check(full_replace["count"] == 6 and len(full_replace["faces"]) == 6 and
              all(f["material"].lower() == TEX_A for f in full_replace["faces"]), "texture_replace opt-in full changed-face records")
        h.call("undo")
        r = h.call_json("texture_replace", {"find": "measure", "replace": brick, "match": "substring"})
        check(r["count"] == 12, "texture_replace substring hits both boxes")
        h.call("undo")
        r = h.call_json("texture_replace", {"find": "measuregeneric01b", "replace": "measurewall01a", "match": "substitute"})
        check(r["count"] == 6 and all(f["material"].lower() == TEX_B for f in solid_faces(h, solid_a)), "texture_replace substitute rewrites the matched part")
        h.call("undo")
        h.call("selection_set", {"ids": [solid_b]})
        r = h.call_json("texture_replace", {"find": TEX_B, "replace": TEX_A, "scope": "selection"})
        check(r["count"] == 6 and r["ids"] == [solid_b], "texture_replace scope selection")
        h.call("undo")
        r = h.call_json("texture_replace", {"find": "nothing/here", "replace": TEX_A})
        check(r == {"ids": [], "count": 0}, "texture_replace with no matches is compact")
        r = h.call_json("texture_replace", {"find": TEX_A, "replace": "tools/toolsnodraw", "rescale": True})
        f = h.call_json("face_uv_get", {"faces": [top_a["id"]]})["faces"][0]
        check(r["count"] == 6 and vec_approx(f["scale"], [0.25 * ratio[0], 0.25 * ratio[1]]),
              "texture_replace rescale uses Hammer's dimension ratios")
        h.call("undo")
        check(all(f["material"].lower() == TEX_A for f in solid_faces(h, solid_a)), "undo restores rescaled replacement")

        # --- current texture / lock -------------------------------------------------------------
        r = h.call_json("texture_set_current", {"name": TEX_B})
        check(r["current"].lower() == TEX_B, "texture_set_current")
        check(h.call_json("texture_info", {"name": TEX_B})["is_current"], "texture_info reports is_current")
        lock = h.call_json("texture_lock")
        try:
            r = h.call_json("texture_lock", {"lock": not lock["lock"], "scale_lock": not lock["scale_lock"],
                                           "alignment": "face" if lock["alignment"] == "world" else "world"})
        finally:
            restored = h.call_json("texture_lock", lock)
        check(r["lock"] == (not lock["lock"]) and r["scale_lock"] == (not lock["scale_lock"]) and r["alignment"] != lock["alignment"],
              f"texture_lock toggles locking and default alignment: {lock} -> {r}")
        check(restored == lock, "texture_lock restored")

        h.call("map_close", {"discard_changes": True})
    print(f"\nall {checks} checks passed; previews in {OUT_DIR}")


if __name__ == "__main__":
    try:
        main()
    except AssertionError as e:
        print("FAILED:", e)
        sys.exit(1)
