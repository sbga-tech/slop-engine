#!/usr/bin/env python3
"""R2 backend loader regressions: build a synthetic v7 .hlight, v4/v5/v6 .hprobe and v7 rshd manifest with the C0
structs and run the production loader entry points on them.

Build the probe from src in an x64 MSVC developer shell (PowerShell):
  cl /nologo /std:c++17 /EHsc /MT /O2 /fp:precise /DCOMPILER_MSVC /DCOMPILER_MSVC64 /DWIN32 /D_WIN32 /DWIN64 `
    /D_WIN64 /DPLATFORM_64BITS /DPROTECTED_THINGS_DISABLE /Ipublic /Ipublic/tier0 /Ipublic/tier1 `
    /Iutils/common /Iutils/vrad_restir utils/vrad_restir/tests/hlight_v7_loader_probe.cpp `
    lib/public/x64/tier1.lib lib/public/x64/tier0.lib lib/public/x64/vstdlib.lib lib/public/x64/mathlib.lib `
    /Fehlight_v7_loader_probe.exe
Then: python utils/vrad_restir/tests/hlight_v7_loader_test.py --probe ./hlight_v7_loader_probe.exe

The probe calls hlight::ValidateFile(FileViewV7), hprobe::ValidateFile + ValidatePair(v4/v5/v6, v7),
hlight::ValidateManifest(ManifestViewV7) and ValidateManifestAsset. Every case is written here with the packed
struct layouts of public/hlight_bsp.h and public/hprobe_bsp.h, not by a bake.
"""
from __future__ import annotations
import argparse
import io
import struct
import subprocess
import sys
import tempfile
import zipfile
import zlib
from pathlib import Path

from shadowmap_contract_test import BSP as LegacyBSP

HLIT, HPRB = 0x54494c48, 0x42525048
ENDIAN = 0x01020304
FACE_HDR, LIGHTING_HDR, WORLDLIGHTS_HDR = 58, 53, 54
FACE_VERSION = LIGHTING_VERSION = 1
GEOMETRY = (1, 2, 3, 6, 12, 13, 14, 26, 33, 43, 44, 48)
MISSING = 0xffffffff
K_FACE_BUMPED, K_FACE_DISPLACEMENT, K_FACE_LIGHTING, K_FACE_SUN, K_FACE_BAKED_DIRECT = 1, 2, 4, 8, 16
K_MODEL_POSE_KNOWN = 1
LEVEL_HDR = 0x00080000
PAGE_SIDE = 2048
RGBA16F = 10


class SidecarBSP(LegacyBSP):
    """The .light container of a v7 bake: the frozen v3 sidecar parser does not apply."""

    def parse_shadow(self):
        return None


def crc(data: bytes) -> int:
    return zlib.crc32(data) & 0xffffffff


def aligned(value: int) -> int:
    return (value + 15) & ~15


def pad(data: bytearray) -> None:
    data.extend(b'\0' * (aligned(len(data)) - len(data)))


def with_crc(data: bytearray) -> bytes:
    # The CRC covers the file with its own field zeroed; the field sits at offset 40 in both headers.
    assert struct.unpack_from('<I', data, 40)[0] == 0
    struct.pack_into('<I', data, 40, crc(bytes(data)))
    return bytes(data)


def hlight_v7(extra_face_flags=0, version=7, faces_crc=0x1234, lighting_crc=0x5678) -> bytes:
    """One mode, one model, one lit bumped face with one 1x1 tile on a 2048^2 RGBA16F page."""
    density = 1
    face_flags = K_FACE_BUMPED | K_FACE_LIGHTING | extra_face_flags
    data = bytearray(64)
    struct.pack_into('<4I', data, 0, HLIT, version, 64, ENDIAN)
    struct.pack_into('<Q', data, 16, 0)  # fileBytes, patched below
    struct.pack_into('<II', data, 24, density, 1)
    struct.pack_into('<Q', data, 32, 64)  # modesOffset
    struct.pack_into('<I', data, 44, 0)   # visibilitySetCount
    struct.pack_into('<Q', data, 48, 0)   # visibilitySetsOffset
    if version != 7:
        return bytes(data)  # a v6 header alone takes the obsolete path
    modes_offset = len(data)
    data.extend(b'\0' * 128)
    identities_offset = len(data)
    identity = lambda lump, ver, nbytes, digest: struct.pack('<IIQII', lump, ver, nbytes, digest, 0)
    for lump in GEOMETRY:  # ascending lump ids: geometry, then the selected lighting lump, then the faces
        data.extend(identity(lump, 1, 1, 0))
    data.extend(identity(LIGHTING_HDR, LIGHTING_VERSION, 4, lighting_crc))
    data.extend(identity(FACE_HDR, FACE_VERSION, 56, faces_crc))
    assert len(data) - identities_offset == 14 * 24
    models_offset = len(data)
    data.extend(struct.pack('<4I12f', 0, 0, 1, K_MODEL_POSE_KNOWN, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0))
    faces_offset = len(data)
    # A bumped lit face has one tile per plane (0..3) of its single style.
    tiles = [0, 1, 2, 3] + [MISSING] * 12
    data.extend(struct.pack('<8I6I16I2I', 0, 0, 0, 0, 0, 0, density, density, face_flags, 1,
                            0, 255, 255, 255, *tiles, 0, 0))
    tiles_offset = len(data)
    for plane in range(4):
        data.extend(struct.pack('<8I', 0, 0, plane, 0, 1 + 3 * plane, 1, 1, 1))
    pages_offset = len(data)
    data.extend(b'\0' * 48)
    pixels_offset = len(data)
    pixels_bytes = PAGE_SIDE * PAGE_SIDE * 8
    pixels = bytearray(pixels_bytes)
    # A 1x1 tile owns its one-texel gutter: the 3x3 block is one repeated texel. Only style 0 / plane 0 carries the
    # sun alpha (1.0 because the face has no kFaceHasSun); the reserved alpha of the other planes is zero.
    for y in range(3):
        for x in range(3):
            struct.pack_into('<4H', pixels, (y * PAGE_SIDE + x) * 8, 0, 0, 0, 0x3c00)
    data.extend(pixels)
    struct.pack_into('<4I', data, modes_offset, FACE_HDR, LIGHTING_HDR, FACE_VERSION, LIGHTING_VERSION)
    struct.pack_into('<2Q', data, modes_offset + 16, 56, 4)
    struct.pack_into('<4I', data, modes_offset + 32, faces_crc, lighting_crc, 1, 1)
    struct.pack_into('<5Q', data, modes_offset + 48, faces_offset, models_offset, tiles_offset, pages_offset, identities_offset)
    struct.pack_into('<4I', data, modes_offset + 88, 4, 1, 14, 0)
    struct.pack_into('<Q', data, modes_offset + 104, 0)
    struct.pack_into('<4I', data, modes_offset + 112, 0, 0, 0, 0)
    struct.pack_into('<4I4I2Q', data, pages_offset, PAGE_SIDE, PAGE_SIDE, RGBA16F, 0, 0, 4, 0, 0,
                     pixels_offset, pixels_bytes)
    struct.pack_into('<Q', data, 16, len(data))
    return with_crc(data)


def hprobe(version, hlight_crc, faces_crc=0x1234, lighting_crc=0x5678) -> bytes:
    grid_offset = 128
    texels = 125
    grid_bytes = 64 + 4 + texels * 33
    data = bytearray(64)
    struct.pack_into('<4I', data, 0, HPRB, version, 64, ENDIAN)
    struct.pack_into('<Q', data, 16, grid_offset + grid_bytes)
    struct.pack_into('<II', data, 24, hlight_crc, 1)
    struct.pack_into('<Q', data, 32, 64)
    if version != 4:
        return bytes(data)  # a v3 header alone takes the obsolete path
    data.extend(struct.pack('<4I2Q8I', FACE_HDR, LIGHTING_HDR, faces_crc, lighting_crc, 4, grid_offset, 1,
                            0, 0, 0, 0, 0, 0, 0))
    data.extend(struct.pack('<4f4I3I5I', 0.0, 0.0, 0.0, 16.0, 1, 1, 1, 1, 1, 1, 1, 0, 26, 31, 61, 42))
    data.extend(struct.pack('<I', 0))                    # indirection: slot 0
    data.extend(struct.pack(f'<{texels}I', *([0] * texels)))  # DC: R11G11B10F zero
    data.extend(b'\0' * (texels * 6 * 4))                # bands: RGBA8_SNORM zero
    data.extend(bytes([255] * texels))                   # validity
    data.extend(struct.pack(f'<{texels}I', *([0] * texels)))
    return with_crc(data)


def adaptive_grid(hlight_crc, address=1 << 30, duplicate=False, index=0, distance=0xabcdef, sectors=False):
    data = bytearray(hprobe(4, hlight_crc)[:192])
    struct.pack_into('<I', data, 4, 6 if sectors else 5)
    struct.pack_into('<I', data, 40, 0)
    count = 2 if duplicate else 1
    struct.pack_into('<I', data, 96, count)
    struct.pack_into('<5I', data, 144, 2, 2, 2, count, count)
    data.extend(struct.pack('<126I', address, *([index] * 125)) * count)
    data.extend(struct.pack('<I24bI', 123, -42, *([0] * 23), distance))
    if sectors:
        struct.pack_into('<I', data, 188, 3)
        data.extend(struct.pack('<II', 0x12345678, 0x87654321))
    struct.pack_into('<Q', data, 16, len(data))
    return with_crc(data)


def manifest(hlight_crc, faces_crc=0x1234, lighting_crc=0x5678) -> bytes:
    data = bytearray(400)
    struct.pack_into('<4I', data, 0, 400, 1 << 1, 7, 0)  # byteSize, runtimeModeMask HDR, assetVersion, reserved
    ldr = 16  # an absent mode is the canonical empty record: only sunLightIndex is -1
    struct.pack_into('<4I3I2IiI2I3I', data, ldr, 0, 0, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0, 0, 0, 0)
    hdr = 16 + 64
    struct.pack_into('<4I3I2IiI2I3I', data, hdr, FACE_HDR, LIGHTING_HDR, WORLDLIGHTS_HDR,
                     hlight_lighting_bytes(), lighting_crc, faces_crc, 0, 400, 0, -1, 0, 400, 0, 0, 0, 0)
    data[144:144 + len(b'maps/test.hlight')] = b'maps/test.hlight'
    _ = hlight_crc
    return bytes(data)


def hlight_lighting_bytes() -> int:
    return 4


def light_container(light: bytes, grid: bytes, man: bytes) -> bytes:
    """A v20 BSP like maps/<name>.light: the rshd game lump plus a stored pak with the two assets."""
    archive = io.BytesIO()
    with zipfile.ZipFile(archive, 'w', zipfile.ZIP_STORED) as pak:
        pak.writestr('maps/test.hlight', light)
        pak.writestr('maps/test.hprobe', grid)
    pak_bytes = archive.getvalue()
    game_offset = 8 + 64 * 16
    game = struct.pack('<i', 1) + struct.pack('<IHHii', int.from_bytes(b'rshd', 'big'), 0, 7,
                                             game_offset + 20, len(man)) + man
    pak_offset = (game_offset + len(game) + 15) & ~15
    directory = bytearray(64 * 16)
    struct.pack_into('<4i', directory, 35 * 16, game_offset, len(game), 0, 0)
    struct.pack_into('<4i', directory, 40 * 16, pak_offset, len(pak_bytes), 0, 0)
    struct.pack_into('<4i', directory, 59 * 16, pak_offset + len(pak_bytes), 4, 0, 0)
    body = bytearray(b'VBSP' + struct.pack('<i', 20) + bytes(directory))
    body.extend(game)
    body.extend(b'\0' * (pak_offset - len(body)))
    body.extend(pak_bytes)
    body.extend(struct.pack('<I', LEVEL_HDR))
    return bytes(body)


def run(probe: Path, work: Path, name: str, light: bytes, grid: bytes | None, man: bytes | None) -> tuple[int, str]:
    light_path = work / f'{name}.hlight'
    light_path.write_bytes(light)
    grid_path = '-'
    if grid is not None:
        grid_path = str(work / f'{name}.hprobe')
        Path(grid_path).write_bytes(grid)
    man_path = '-'
    if man is not None:
        man_path = str(work / f'{name}.rsd')
        Path(man_path).write_bytes(man)
    result = subprocess.run([str(probe), str(light_path), grid_path, man_path, str(LEVEL_HDR)],
                            capture_output=True, text=True)
    return result.returncode, (result.stdout + result.stderr).strip()


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def check_light(probe: Path, light: Path) -> None:
    """The real .light of a v7 bake: rshd v7, the pak's v7 .hlight and v4/v5/v6 .hprobe, and their upload sizes."""
    bsp = SidecarBSP(light)
    record = bsp.games.get('rshd')
    require(record is not None, f'{light}: no rshd lump')
    version = record['version']
    if version != 7:
        # The loader's own gate: a v6 sidecar keeps the map on its native lighting (one warning, ordinary route).
        print(f'{light.name}: rshd lump version {version} -> ordinary route '
              f'(Hlight: v6 or older is obsolete; rebake with -restir_shadowmaps)')
        return
    manifest_bytes = record['data']
    asset = manifest_bytes[144:400].split(b'\0', 1)[0].decode('ascii')
    require(asset in bsp.pak, f'{light}: {asset} missing from the pak')
    probe_asset = asset[:-7] + '.hprobe'
    require(probe_asset in bsp.pak, f'{light}: {probe_asset} missing from the pak')
    with tempfile.TemporaryDirectory(prefix='hlight-v7-light-') as folder:
        work = Path(folder)
        light_path = work / 'asset.hlight'
        light_path.write_bytes(bsp.pak[asset])
        grid_path = work / 'asset.hprobe'
        grid_path.write_bytes(bsp.pak[probe_asset])
        manifest_path = work / 'asset.rsd'
        manifest_path.write_bytes(manifest_bytes)
        result = subprocess.run([str(probe), str(light_path), str(grid_path), str(manifest_path), str(bsp.flags)],
                                capture_output=True, text=True)
        out = (result.stdout + result.stderr).strip()
        require(result.returncode == 0, f'{light}: {out}')
        fields = dict(token.split('=', 1) for token in out.split() if '=' in token)
        faces = int(fields['faces'])
        tiles = int(fields['tiles'])
        pages = int(fields['pages'])
        page_bytes = int(fields['allPixelsBytes'])
        print(f'{light.name}: {out}')
        print(f'  upload: faces*132 = {faces * 132} B, tiles*12 = {tiles * 12} B, pages = {pages}, '
              f'page pixels = {page_bytes} B')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--probe', type=Path, required=True)
    parser.add_argument('--light', type=Path, help='a real maps/<name>.light of a v7 bake')
    options = parser.parse_args()
    if options.light:
        check_light(options.probe, options.light)
        return
    light = hlight_v7()
    grid = hprobe(4, struct.unpack_from('<I', light, 40)[0])
    case = manifest(struct.unpack_from('<I', light, 40)[0])
    with tempfile.TemporaryDirectory(prefix='hlight-v7-loader-') as folder:
        work = Path(folder)

        code, out = run(options.probe, work, 'valid', light, grid, case)
        require(code == 0, f'valid triple rejected: {out}')
        require('hlight=1 version=7 density=1 faces=1 models=1 tiles=4 pages=1 pageSide=2048 pageFormat=10' in out,
                f'v7 fields: {out}')
        require('faceFlags=5 high=1x1 modelFlags=1' in out, f'v7 face fields: {out}')
        require('hprobe=1 bricks=1 texels=125' in out, f'v4 probe grid: {out}')
        require('manifest=1 lights=0 sun=-1 removed=0 preview=0' in out, f'v7 manifest: {out}')

        crc = struct.unpack_from('<I', light, 40)[0]
        code, out = run(options.probe, work, 'adaptive', light, adaptive_grid(crc), case)
        require(code == 0 and 'first=1048576 last=1048576 dc=123 distance=11259375 band=-42 valid=255' in out,
                f'coarse leaf coverage and dictionary expansion: {out}')
        code, out = run(options.probe, work, 'sectors', light, adaptive_grid(crc, sectors=True, distance=0xfedcba98), case)
        require(code == 0 and 'sectors=fedcba98,12345678,87654321' in out, f'last texel sector expansion: {out}')
        for reason, kwargs in [('unaligned', dict(address=(1 << 30) | 1)), ('overlapping', dict(duplicate=True)),
                               ('invalid probe reference', dict(index=1)), ('invalid probe texel', dict(distance=1 << 24))]:
            code, out = run(options.probe, work, reason, light, adaptive_grid(crc, **kwargs), None)
            require(code == 1 and reason in out, f'{reason}: {out}')

        code, out = run(options.probe, work, 'hlight_v6', hlight_v7(version=6), None, None)
        require(code == 1 and 'hlight_error=Hlight: v6 or older is obsolete; rebake with -restir_shadowmaps' in out,
                f'v6 .hlight must take the rebake path: {out}')

        code, out = run(options.probe, work, 'hprobe_v3', light, hprobe(3, 0), None)
        require(code == 1 and 'hprobe_error=Hprobe: v3 or older is obsolete; rebake with -restir_shadowmaps' in out,
                f'v3 .hprobe must take the rebake path: {out}')

        code, out = run(options.probe, work, 'baked_direct_bit', hlight_v7(extra_face_flags=K_FACE_BAKED_DIRECT), None, None)
        require(code == 1 and 'Hlight: invalid face density/flags/domain' in out,
                f'v7 forbids the deleted baked-direct face bit: {out}')

        code, out = run(options.probe, work, 'unpaired_probe', light, hprobe(4, 0xdeadbeef), None)
        require(code == 1 and 'Hprobe: probe asset does not match the lightmap asset' in out,
                f'probe pairing: {out}')
        container = work / 'test.light'
        container.write_bytes(light_container(light, grid, case))
        result = subprocess.run([sys.executable, str(Path(__file__).resolve()), '--probe', str(options.probe),
                                 '--light', str(container)], capture_output=True, text=True)
        require(result.returncode == 0, f'.light container: {result.stdout}{result.stderr}')
        require('test.light: hlight=1 version=7' in result.stdout and 'upload: faces*132 = 132 B' in result.stdout,
                f'.light container fields: {result.stdout}')
    print('hlight v7 / hprobe v4/v5/v6 / rshd v7 loader cases pass')


if __name__ == '__main__':
    main()
