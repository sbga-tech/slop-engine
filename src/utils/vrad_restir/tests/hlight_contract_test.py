#!/usr/bin/env python3
"""Check a real -restir_shadowmaps bake (<map>.light beside an untouched BSP) without invoking a bake.

hlight v7 / rshd v7 (one HDR mode): the manifest lists the runtime lights only, with their window radius, the
asset carries lightmap pages and nothing per light, and every identity binds to the map BSP's own lumps.
--before additionally requires the map BSP to be byte-identical to the input it was baked from.

The optional dense diagnostics and density-one control must be produced by the real baker with
-restir_shadowmap_diagnostics. --raw-radiance additionally requires -restir_denoiser none and a fixture with no
macro texture or entity _minlight.
"""
from __future__ import annotations
import argparse
import io
import json
import math
import re
from pathlib import Path
import struct
import sys
import zipfile
from shadowmap_contract_test import BSP as LegacyBSP, require, unpack, crc, worldlight_record

GEOMETRY = (1, 2, 3, 6, 12, 13, 14, 26, 33, 43, 44, 48)
MISSING = 0xffffffff
VERSION = 7
LIGHT_STRIDE = 128  # ShadowMapLightDiskV7
CASTS_SHADOWS = 1
PREVIEW = 1


class BSP(LegacyBSP):
    def __init__(self, path):
        super().__init__(path)
        if not self.lumps[58] and not self.lumps[53] and self.lumps[8]:
            for hdr, ldr in ((58, 7), (53, 8), (54, 15), (51, 52), (55, 56)):
                self.lumps[hdr], self.directory[hdr] = self.lumps[ldr], self.directory[ldr]

    def parse_shadow(self):
        # The common BSP/ZIP reader is reused, not its frozen v3 parser.
        return None


def section(data, cursor, offset, size):
    aligned = (cursor + 15) & ~15
    require(offset == aligned and size >= 0 and offset + size <= len(data), 'noncanonical section range')
    require(not any(data[cursor:aligned]), 'nonzero section padding')
    return offset + size


def f32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def native_faces(bsp, lump):
    raw = bsp.lumps[lump]
    require(len(raw) % 56 == 0, 'native face stride')
    result = []
    for at in range(0, len(raw), 56):
        texinfo = unpack('<h', raw, at + 10)[0]
        offset, area, *domain = unpack('<if4i', raw, at + 20)
        styles = tuple(s for s in raw[at+16:at+20] if s != 255)
        flags = unpack('<I', bsp.lumps[6], texinfo*72+64)[0] if texinfo >= 0 else 0
        result.append(dict(styles=styles, offset=offset, mins=tuple(domain[:2]), extents=tuple(domain[2:]),
                           channels=4 if flags & 0x800 else 1, geometry=raw[at:at+16]+raw[at+24:at+56]))
    return result


def cubemap_overrides(light, bsp, asset_path):
    """Prove the optional cubo group only rebinds existing faces to generated VMTs."""
    record = light.games.get('cubo')
    if not record:
        return 0
    raw = record['data']
    require(record['version'] == 1 and not record['flags'] and len(raw) == 148, 'cubo game lump layout')
    count = unpack('<I', raw)[0]
    require(5 <= count <= 6 and not any(raw[4 + count*24:]), 'cubo record count and padding')
    records = [unpack('<6I', raw, 4 + i*24) for i in range(count)]
    ids = [row[0] for row in records]
    require(ids == ([2, 6, 43, 44, 58] if count == 5 else [2, 6, 7, 43, 44, 58]), 'cubo coordinated lump set')
    require(all(not light.lumps[i] for i in range(64) if i not in (*ids, 35, 40, 59)), 'unexpected .light lump')
    for i, version, old_bytes, old_crc, size, digest in records:
        old, new = bsp.lumps[i], light.lumps[i]
        require(version == int(i in (7, 58)) and old_bytes and
                (old_bytes, old_crc, size, digest) == (len(old), crc(old), len(new), crc(new)), f'cubo identity {i}')
        if i not in (7, 58):
            require(len(new) > len(old) and new.startswith(old), f'cubo table {i} must be append-only')

    samples = list(struct.iter_unpack('<3i4x', bsp.lumps[42]))
    map_name = asset_path[5:-7].lower()
    texinfo, texdata, strings, offsets = (light.lumps[i] for i in (6, 2, 43, 44))
    patch_names = set()
    changed = 0
    for face_lump in (i for i in ids if i in (7, 58)):
        old, new = bsp.lumps[face_lump], light.lumps[face_lump]
        require(len(new) == len(old) and len(new) % 56 == 0, 'face count/stride changed')
        for pos in range(0, len(new), 56):
            if old[pos:pos+56] == new[pos:pos+56]:
                continue
            require(old[pos:pos+10] == new[pos:pos+10] and old[pos+12:pos+56] == new[pos+12:pos+56],
                    'cubemap reassignment changed face geometry or lighting')
            src, dst = (unpack('<h', table, pos+10)[0]*72 for table in (old, new))
            require(0 <= src < len(bsp.lumps[6]) <= dst < len(texinfo) and texinfo[src:src+68] == texinfo[dst:dst+68],
                    'texinfo clone changed flags or UVs')
            original, clone = (unpack('<i', texinfo, at+68)[0]*32 for at in (src, dst))
            require(0 <= original < len(bsp.lumps[2]) <= clone < len(texdata) and
                    texdata[original:original+12] == texdata[clone:clone+12] and
                    texdata[original+16:original+32] == texdata[clone+16:clone+32], 'texdata clone changed material geometry')
            old_offset, new_offset = (unpack('<i', offsets, unpack('<i', texdata, at+12)[0]*4)[0] for at in (original, clone))
            original_name = strings[old_offset:strings.index(b'\0', old_offset)].decode().lower()
            name = strings[new_offset:strings.index(b'\0', new_offset)].decode().lower()
            match = re.fullmatch(rf'maps/{re.escape(map_name)}/restir_cube_{original//32}_(\d+)', name)
            require(match and int(match[1]) < len(samples), 'expected a map-owned patch for an authored probe')
            patch = f'materials/{name}.vmt'
            vmt = light.pak[patch].decode().lower()
            x, y, z = samples[int(match[1])]
            require(re.search(r'\bpatch\b', vmt) and f'"materials/{original_name}.vmt"' in vmt and
                    f'"maps/{map_name}/c{x}_{y}_{z}"' in vmt, 'patch did not include the original VMT and fixed probe')
            patch_names.add(patch)
            changed += 1
    require(changed and patch_names == {n for n in light.pak if n.startswith(f'materials/maps/{map_name}/restir_cube_')},
            'empty override or missing/unreferenced patch')
    return changed


def manifest(light, bsp):
    game = light.games.get('rshd')
    require(game and game['version'] == VERSION, 'requires rshd version 7 in the .light (rebake old assets)')
    raw = game['data']
    size, mask, asset_version, reserved = unpack('<4I', raw)
    require(size == len(raw) and mask == 2 and asset_version == VERSION and not reserved & ~PREVIEW,
            'HDR-only v7 manifest header')
    require(light.flags == 0x80000, '.light level flags carry exactly the HDR runtime-direct bit')
    require('cubo' in light.games or all(not light.lumps[i] for i in range(64) if i not in (35, 40, 59)),
            '.light holds only map flags, game lumps and pak unless it declares cubemap overrides')
    path_bytes = raw[144:400]
    path, null, tail = path_bytes.partition(b'\0')
    require(null and not any(tail), 'canonical asset path terminator/padding')
    path = path.decode('utf-8')
    require(path.startswith('maps/') and path.endswith('.hlight') and len(path) >= 13 and
            not any(ord(c) < 32 or ord(c) == 127 or c in '/\\\\:' for c in path[5:]), 'safe exact pak asset path')
    cubemap_overrides(light, bsp, path)
    require(raw[16:80] == struct.pack('<9Ii6I', *(0,)*9, -1, *(0,)*6), 'canonical absent LDR manifest mode')
    fields = unpack('<9Ii6I', raw, 80)
    f, lighting, world, count, lighting_crc, face_crc, world_crc, offset, lights, sun, asset, removed_at, removed_count = fields[:13]
    require(not any(fields[13:]) and (f, lighting, world, asset) == (58, 53, 54, 0), 'manifest mode identity/reserved')
    require(count == len(bsp.lumps[lighting]) and lighting_crc == crc(bsp.lumps[lighting]) and
            face_crc == crc(bsp.lumps[f]) and world_crc == crc(bsp.lumps[world]), 'manifest CRCs differ from the map BSP lumps')
    require(offset == 400 and lights >= 0 and sun in (-1, 0) and (sun < 0 or lights > 0), 'canonical runtime-light range/sun')
    cursor = offset+lights*LIGHT_STRIDE
    require(removed_at == cursor and cursor+removed_count*4 == len(raw), 'removed-worldlight span')
    removed = list(memoryview(raw)[removed_at:removed_at+removed_count*4].cast('I'))
    worldlights = bsp.worldlights(1)
    require(removed == sorted(set(removed)) and all(i < len(worldlights) for i in removed), 'removed-worldlight indices')
    runtime = []
    for li in range(lights):
        at = offset+li*LIGHT_STRIDE
        w = unpack('<9f3i7f3i', raw, at)
        source, angle, radius, start, end, cap, zero, cull, flags, zero2 = unpack('<i5fIf2I', raw, at+88)
        require(all(math.isfinite(x) for x in (*w[:9], *w[12:19], angle, radius, start, end, cap, cull)), 'nonfinite runtime light')
        require(all(x >= 0 for x in w[3:6]) and 0 <= w[11] < 64 and not w[19] and source >= -1 and not zero and not zero2,
                'runtime light intensity/style/flags/provenance/reserved')
        require(all(x >= 0 for x in w[14:19]) and all(-1 <= x <= 1 for x in w[12:14]), 'runtime light attenuation/cone range')
        if li == sun:
            require(w[10] == 3 and 0 <= angle < 90 and radius == start == end == cap == 0 and cull == 0 and not flags,
                    'runtime sun record')
        else:
            require(w[10] in (1, 2) and radius >= 0 and angle == 0 and start >= 0 and cap > 0, 'runtime local record')
            require(cull > 0 and (w[15] == 0 or cull <= w[15]) and not flags & ~CASTS_SHADOWS,
                    'runtime local window radius/flags')
        record = worldlight_record(raw, at)
        record.update(source=source, shadow_radius=radius, fade_start=start, fade_end=end, cap=cap, cull=cull,
                      shadowed=bool(flags & CASTS_SHADOWS))
        runtime.append(record)
    # Every point and spot worldlight leaves the lump. With a snapshot, stale authored directional lights
    # can also be replaced by their edited baked forms instead of joining the runtime manifest.
    locals_removed = [i for i, w in enumerate(worldlights) if w['type'] in (1, 2)]
    others = sorted(set(removed) - set(locals_removed))
    require(set(locals_removed) <= set(removed), 'a point or spot worldlight stays in the engine lump')
    require(all(worldlights[i]['type'] == 3 for i in others), 'removed non-light worldlight')
    if path[:-7].lower() + '.ledit' not in light.pak:
        require(len(others) <= (sun >= 0), 'more than the runtime sun was removed without light edits')
    mode = dict(face=f, lighting=lighting, lighting_bytes=count, face_crc=face_crc, lighting_crc=lighting_crc,
                sun=sun, lights=lights, asset=asset, removed=removed, preview=bool(reserved & PREVIEW), runtime=runtime,
                shadowed=sum(r['shadowed'] for r in runtime), baked_locals=len(locals_removed)-(lights-(sun >= 0)))
    return path, mode


def asset(light, bsp, path, mm, density):
    require(path in light.pak, 'manifest asset missing from the .light pak')
    data = light.pak[path]
    h = unpack('<4IQ2IQ2IQ2I', data)
    magic, version, header, endian, size, actual_density, count, modes_offset, checksum, sets, sets_at, *reserved = h
    require((magic, version, header, endian) == (0x54494c48, VERSION, 64, 0x01020304) and size == len(data),
            'asset header/manifest identity')
    density = density or actual_density
    require(actual_density == density and count == 1 and not sets and not sets_at and not any(reserved),
            'asset density/mode count/no visibility set/reserved')
    require(checksum == crc(data[:40]+bytes(4)+data[44:]), 'whole-file CRC')
    cursor = section(data, 64, modes_offset, 128)
    r = unpack('<4I2Q4I5Q4IQ4I', data, modes_offset)
    face, lighting, fv, lv, face_bytes, lighting_bytes, face_crc, lighting_crc, faces, models = r[:10]
    face_at, model_at, tile_at, page_at, identity_at, tiles, pages, identities, zero, zero64, visibility_set, *reserved = r[10:]
    require(not visibility_set and not any(reserved), 'mode visibility index/reserved')
    require((face, lighting) == (58, 53), 'single HDR asset mode')
    require(fv == bsp.directory[face][2] and lv == bsp.directory[lighting][2] and not zero and not zero64, 'mode version/reserved')
    require(face_bytes == len(bsp.lumps[face]) == faces*56 and lighting_bytes == len(bsp.lumps[lighting]), 'native mode byte counts')
    require(face_crc == crc(bsp.lumps[face]) and lighting_crc == crc(bsp.lumps[lighting]), 'asset native mode CRC')
    require(all((face, lighting, lighting_bytes, face_crc, lighting_crc)[i] == mm[k] for i, k in
                enumerate(('face', 'lighting', 'lighting_bytes', 'face_crc', 'lighting_crc'))), 'manifest asset identity')
    cursor = section(data, cursor, identity_at, identities*24)
    ids = [unpack('<IIQII', data, identity_at+i*24) for i in range(identities)]
    require([x[0] for x in ids] == sorted((*GEOMETRY, face, lighting)), 'complete sorted effective identity set')
    for lump, lump_version, length, checksum, reserved in ids:
        require(not reserved and lump_version == bsp.directory[lump][2] and length == len(bsp.lumps[lump]) and
                checksum == crc(bsp.lumps[lump]), f'effective lump identity {lump}')
    cursor = section(data, cursor, model_at, models*64)
    model_records = [unpack('<4I12f', data, model_at+i*64) for i in range(models)]
    require(models == len(bsp.lumps[14])//48, 'native model count')
    next_face = 0
    for i, model in enumerate(model_records):
        index, first, num, flags = model[:4]
        native_first, native_num = unpack('<2i', bsp.lumps[14], i*48+40)
        require((index, first, num) == (i, native_first, native_num) and first == next_face and
                flags in (0, 1) and all(math.isfinite(x) for x in model[4:]), 'native model partition/pose')
        next_face += num
    require(next_face == faces, 'model face partition coverage')
    cursor = section(data, cursor, face_at, faces*128)
    fs = [unpack('<2I2i28I', data, face_at+i*128) for i in range(faces)]
    ns = native_faces(bsp, face)
    for i, f in enumerate(fs):
        ordinal, owner, minx, miny, ex, ey, w, h, flags, styles = f[:10]
        require(ordinal == i and owner < models and model_records[owner][1] <= i < sum(model_records[owner][1:3]), 'face ordinal/model owner')
        require((minx, miny) == ns[i]['mins'] and (ex, ey) == tuple(max(0, x) for x in ns[i]['extents']), 'native unchanged face domain')
        require((w, h) == (ex*density+1, ey*density+1), 'true high-grid endpoint dimensions')
        require(not flags & ~15 and not any(f[30:]) and styles <= 4 and
                bool(flags & 4) == bool(flags & 1) == bool(styles), 'v7 face flags/styles/reserved (no baked-local-direct bit)')
        require(bool(flags & 8) == bool(styles and model_records[owner][3] & 1 and mm['sun'] >= 0), 'sun face eligibility')
        require(all(0 <= s < 64 for s in f[10:10+styles]) and len(set(f[10:10+styles])) == styles and
                (not styles or f[10] == 0) and all(s == 255 for s in f[10+styles:14]), 'authored highres styles')
        require(not styles or f[10:10+len(ns[i]['styles'])] == ns[i]['styles'] or ns[i]['styles'][:1] != (0,),
                'the native styles are the first highres styles')
        for s in range(4):
            for p in range(4):
                used = s < styles
                require((f[14+s*4+p] < tiles) if used else f[14+s*4+p] == MISSING, 'complete style/bump tile references')
    cursor = section(data, cursor, tile_at, tiles*32)
    ts = [unpack('<8I', data, tile_at+i*32) for i in range(tiles)]
    cursor = section(data, cursor, page_at, pages*48)
    ps = [unpack('<8I2Q', data, page_at+i*48) for i in range(pages)]
    next_tile = 0
    for pi, page in enumerate(ps):
        side, height, fmt, zero, first, num, r0, r1, pixel_at, pixel_bytes = page
        pixel_stride = 4 if fmt == 26 else 8
        require(side in (2048, 4096, 8192, 16384) and side == height and not (zero or r0 or r1) and
                fmt in (10, 26) and side == ps[0][0], 'page format/side')
        require(first == next_tile and num > 0 and first+num <= tiles and pixel_bytes == side*side*pixel_stride,
                'canonical page tile prefix/byte count')
        cursor = section(data, cursor, pixel_at, pixel_bytes)
        row_y = row_end = next_x = 0
        for ti in range(first, first+num):
            fi, style, plane, owner, x, y, width, height = ts[ti]
            require(fi < faces and style < fs[fi][9] and plane < 4 and owner == pi and
                    fs[fi][14+style*4+plane] == ti and (width, height) == fs[fi][6:8], 'tile backlink/dimensions')
            require(x >= 1 and y >= 1 and x+width < side and y+height < side, 'padded tile bounds')
            require(fmt != 26 or plane != 0, 'packed directional tile has no base alpha channel')
            if y-1 != row_y:
                require(y-1 == row_end and x == 1, 'canonical shelf row transition')
                row_y, next_x = y-1, 0
            require(x-1 == next_x, 'tile shelf overlap/gap')
            next_x = x+width+1
            row_end = max(row_end, y+height+1)
            for yy in range(y-1, y+height+1):
                for xx in range(x-1, x+width+1):
                    at = pixel_at+(yy*side+xx)*pixel_stride
                    if fmt == 26:
                        bits, = unpack('<I', data, at)
                        require(all(bits & mask != mask for mask in (0x7c0, 0x3e0000, 0xf8000000)), 'finite packed RGB')
                    else:
                        rgb = unpack('<4e', data, at)
                        require(all(math.isfinite(v) and v >= 0 for v in rgb[:3]), 'finite nonnegative retained half RGB')
                        expected_sun = style == plane == 0
                        require(0 <= rgb[3] <= 1 if expected_sun else rgb[3] == 0, 'designated base alpha/reserved alpha')
                        if expected_sun and not fs[fi][8] & 8:
                            require(rgb[3] == 1, 'neutral sun alpha without eligible sun')
                    cx = min(max(xx, x), x+width-1)
                    cy = min(max(yy, y), y+height-1)
                    gutter_at = pixel_at+(cy*side+cx)*pixel_stride
                    require(data[at:at+pixel_stride] == data[gutter_at:gutter_at+pixel_stride], 'replicated LOD0 gutter')
        next_tile += num
    require(next_tile == tiles, 'all tiles belong to a canonical page')
    require(cursor == len(data), 'trailing asset bytes: v7 carries nothing per light')
    return data, density, dict(faces=fs, native=ns, tiles=ts, pages=ps, models=model_records)


def packed_rgb(bits):
    def component(value, fraction_bits):
        exponent, fraction = divmod(value, 1 << fraction_bits)
        if exponent == 0:
            return math.ldexp(fraction, -14-fraction_bits)
        return math.ldexp((1 << fraction_bits)+fraction, exponent-15-fraction_bits)
    return (component(bits & 0x7ff, 6), component(bits >> 11 & 0x7ff, 6), component(bits >> 22, 5))


def pixel(data, mode, face, style, plane, x, y):
    tile = mode['tiles'][face[14+style*4+plane]]
    page = mode['pages'][tile[3]]
    stride = 4 if page[2] == 26 else 8
    at = page[8]+((tile[5]+y)*page[0]+tile[4]+x)*stride
    if stride == 4:
        return (*packed_rgb(unpack('<I', data, at)[0]), 0)
    return unpack('<4e', data, at)


def diagnostics(base, control, mode, data, density, raw_radiance):
    """Dense sample evidence of the real bake: the asset RGB is the receiver radiance and nothing else."""
    d = json.loads(Path(str(base)+'.hdr.json').read_text())
    require(d['hlightDensity'] == density and d['sampleCellCount'] == len(d['sampleCells']) and
            d['highGridCount'] == len(d['luxelPositions']), 'real dense sample diagnostics')
    require(abs(d['assetRGBScale']-1/255) < 1e-11, 'linear pre-conversion RGB normalization')
    c = json.loads(Path(str(control)+'.hdr.json').read_text()) if control else None
    if c:
        require(c['hlightDensity'] == 1 and d['sampleCellCount'] > c['sampleCellCount'], 'no actual independent sample-cell increase')
        old = {f['dface']: f for f in c['faces']}
    cells = 0
    for scene_index, f in enumerate(d['faces']):
        require(f['luxelW'] == (f['nativeW']-1)*density+1 and f['luxelH'] == (f['nativeH']-1)*density+1, 'diagnostic endpoint density')
        samples = d['sampleCells'][f['firstSample']:f['firstSample']+f['numSamples']]
        require(len(samples) == f['numSamples'] and all(s['face'] == scene_index for s in samples), 'dense face sample-cell range')
        require(all(math.isfinite(s['worldArea']) and s['worldArea'] >= 0 and all(math.isfinite(x) for x in s['position']) for s in samples), 'real finite dense cells/areas')
        if c and f['nativeW'] > 1 and f['nativeH'] > 1 and f['numSamples']:
            coarse = old[f['dface']]
            old_samples = c['sampleCells'][coarse['firstSample']:coarse['firstSample']+coarse['numSamples']]
            # A sub-cell-sized planar sliver need not cross any new cell
            # boundary. Its real clipping still runs at the requested density.
            splits_cell = f['flags'] & 2 or any(s['maxs'][a]-s['mins'][a] > 2/density for s in old_samples for a in (0, 1))
            if splits_cell:
                require(f['numSamples'] > coarse['numSamples'], 'face output enlarged without independently subdividing sample cells')
                require(len({tuple(s['position']) for s in samples}) > len({tuple(s['position']) for s in old_samples}), 'denser rays reused only the original receiver origins')
            if not f['flags'] & 2:
                area = sum(s['worldArea'] for s in samples)
                old_area = sum(s['worldArea'] for s in old_samples)
                require(abs(area-old_area) <= max(area, old_area)*0.002+1e-5, 'subdivision did not conserve clipped planar world area')
        disk = mode['faces'][f['dface']]
        require(tuple(disk[10:10+disk[9]]) == tuple(f['styles']) and f['numChannels'] == 4,
                'the asset palette is the bake face palette, four planes each')
        count = f['luxelW']*f['luxelH']
        for slot in range(disk[9]):
            for plane in range(4):
                for y in range(f['luxelH']):
                    for x in range(f['luxelW']):
                        local = y*f['luxelW']+x
                        high = pixel(data, mode, disk, slot, plane, x, y)
                        if slot == plane == 0 and disk[8] & 8:
                            expected = f32(d['sunVisibility'][f['firstLuxel']+local])
                            require(high[3] == struct.unpack('<e', struct.pack('<e', expected))[0], 'independent designated sun alpha changed')
                        if not raw_radiance:
                            continue
                        receiver = tuple(f32(f32(v)*f32(1/255)) for v in
                                         d['receiverRadiance'][f['firstOutput']+(slot*4+plane)*count+local])
                        tile = mode['tiles'][disk[14+slot*4+plane]]
                        if mode['pages'][tile[3]][2] == 26:
                            for channel, (actual, expected) in enumerate(zip(high, receiver)):
                                fraction_bits = 6 if channel < 2 else 5
                                exponent = math.frexp(expected)[1] if expected else -13
                                quantum = 2.0**(max(-13, exponent)-1-fraction_bits)
                                require(abs(actual-expected) <= quantum*.55+abs(expected)*2e-5+1e-8,
                                        'packed directional RGB differs from bake radiance')
                        else:
                            expected = tuple(struct.unpack('<e', struct.pack('<e', v))[0] for v in receiver)
                            require(high[:3] == expected, 'dense HDR RGB/style/bump output differs from the receiver radiance')
        cells += len(samples)
    return cells


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('bsp', type=Path, help='the map BSP the .light belongs to')
    parser.add_argument('--light', type=Path, help='the .light (default: <bsp>.light)')
    parser.add_argument('--before', type=Path, help='copy of the input BSP taken before the bake')
    parser.add_argument('--density', type=int, help='required density (default: the asset header value)')
    parser.add_argument('--diagnostics', type=Path, help='base path passed to the real dense bake diagnostics option')
    parser.add_argument('--control-diagnostics', type=Path, help='base path from a separate real density-one control bake')
    parser.add_argument('--raw-radiance', action='store_true', help='compare every float style/bump output on a no-macro/minlight, no-denoiser fixture')
    parser.add_argument('--require-displacement', action='store_true')
    parser.add_argument('--require-styles', action='store_true', help='require retained authored style slots')
    parser.add_argument('--require-zero-lights', action='store_true', help='require a bake without runtime lights')
    parser.add_argument('--require-sun', action='store_true')
    parser.add_argument('--require-unshadowed', action='store_true', help='require a `_shadowmap 2` runtime light')
    parser.add_argument('--require-preview', action='store_true', help='require the -restir_preview manifest bit')
    parser.add_argument('--overrides', type=Path, help='require this exact override snapshot as stored .ledit text')
    parser.add_argument('--exclude-manifest-source', type=int, action='append', default=[],
                        help='require this BSP entity ID (e.g. a cookie projector) to be absent from the manifest')
    args = parser.parse_args()
    try:
        require(not (args.control_diagnostics or args.raw_radiance) or args.diagnostics, 'diagnostic checks need --diagnostics')
        bsp = BSP(args.bsp)
        light = BSP(args.light or args.bsp.with_suffix('.light'))
        if args.before:
            require(bsp.raw == BSP(args.before).raw, 'the bake modified the map BSP')
        path, mm = manifest(light, bsp)
        if args.overrides:
            with zipfile.ZipFile(io.BytesIO(light.lumps[40])) as pak:
                member = pak.getinfo(path[:-7] + '.ledit')
                require(member.compress_type == zipfile.ZIP_STORED, '.ledit is not a stored ZIP member')
                require(pak.read(member) == args.overrides.read_bytes(), '.ledit differs from the bake input')
        if args.exclude_manifest_source:
            sources = {r['source'] for r in mm['runtime']}
            for source in args.exclude_manifest_source:
                require(source not in sources, f'BSP entity {source} unexpectedly appears in the manifest')
        data, density, mode = asset(light, bsp, path, mm, args.density)
        if args.require_displacement:
            require(any(f[9] and f[8] & 2 for f in mode['faces']), 'forward displacement sampling was not exercised')
        if args.require_styles:
            require(any(f[9] > 1 for f in mode['faces']), 'multiple authored styles were not exercised')
        if args.require_zero_lights:
            require(mm['lights'] == 0 and mm['sun'] == -1, 'the bake has runtime lights')
        if args.require_sun:
            require(mm['sun'] == 0, 'a runtime sun was not exercised')
        if args.require_unshadowed:
            require(mm['shadowed'] < mm['lights']-(mm['sun'] >= 0), 'no unshadowed runtime light')
        require(mm['preview'] == args.require_preview or not args.require_preview, 'not a preview bake')
        cells = diagnostics(args.diagnostics, args.control_diagnostics, mode, data, density, args.raw_radiance) \
            if args.diagnostics else 0
        locals_count = mm['lights']-(mm['sun'] >= 0)
        print(f'PASS hlight v{VERSION} density={density} preview={int(mm["preview"])} runtime-lights={mm["lights"]} '
              f'(sun={int(mm["sun"] >= 0)} shadowed={mm["shadowed"]} unshadowed={locals_count-mm["shadowed"]}) '
              f'baked-locals={mm["baked_locals"]} removed-worldlights={len(mm["removed"])} lit-faces='
              f'{sum(1 for f in mode["faces"] if f[9])} tiles={len(mode["tiles"])} pages={len(mode["pages"])} '
              f'real-cells={cells} asset-bytes={len(data)} path={path}')
        return 0
    except (AssertionError, OSError, ValueError, KeyError, IndexError, struct.error) as error:
        print(f'FAIL hlight: {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    raise SystemExit(main())
