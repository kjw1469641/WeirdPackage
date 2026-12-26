"""
Game assets of the yard's rain cloud (진우 chose concept A, 2026-12-26: a low ragged rain cloud; rain as in the picture).

    D:\\Blender\\blender.exe -b --factory-startup -P build_rain_assets.py -- --out SourceArt/hazard_props/output

rain_cloud.png   256x128x32 volume laid out 8x4: R density, G light from the sky, B light from the street lamps (+X, below)
cloud_noise.png  32x32x32 tiling noise laid out 8x4, frays the edges and drifts
SM_RainStreaks   one quad per drop;  UV0 corner, UV1 random (x phase, y size), UV2 place in the yard 0..1. The material moves them.
SM_RainSplashes  one quad per splash; UV0 corner, UV1 (phase, 0.25 crown on lawn / 0.5 crown on the path / 0.75 ring on the path), UV2 random.
"""
import argparse
import os
import random
import struct
import sys
import zlib

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_yard_props import ue, write_fbx

SIZE = np.array([940.0, 2380.0, 250.0])      # the cloud box, cm; its bottom is 30 below the cloud height
NX, NY, NZ = 128, 256, 32


def png(path, rgb):
    h, w = rgb.shape[:2]; raw = b"".join(b"\0" + rgb[y].tobytes() for y in range(h))
    def chunk(k, d): return struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 7)) + chunk(b"IEND", b""))


def fractal(shape, cell, low, high, power, seed):
    """Periodic noise, mean 0, deviation 1; features between low and high cm."""
    rng = np.random.default_rng(seed); f = [np.fft.fftfreq(n, c) for n, c in zip(shape, cell)]
    k = np.sqrt(f[0][:, None, None] ** 2 + f[1][None, :, None] ** 2 + f[2][None, None, :] ** 2); k[0, 0, 0] = 1
    amp = np.where((k > 1 / high) & (k < 1 / low), k ** -power, 0); n = np.fft.ifftn(np.fft.fftn(rng.normal(size=shape)) * amp).real
    return (n - n.mean()) / n.std()


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


def through(d, direction, step=14.0, count=16):
    """How much cloud lies between each point and the light."""
    cell = SIZE / (NX, NY, NZ); total = np.zeros_like(d)
    for i in range(1, count + 1):
        s = [int(round(c)) for c in np.array(direction) * step * i / cell]; pad = np.zeros_like(d)
        src = tuple(slice(max(k, 0), n + min(k, 0)) for k, n in zip(s, d.shape)); dst = tuple(slice(max(-k, 0), n + min(-k, 0)) for k, n in zip(s, d.shape))
        if all(q.stop > q.start for q in src): pad[dst] = d[src]
        total += pad * step
    return total


def cloud(folder):
    cell = SIZE / (NX, NY, NZ); ax = [(np.arange(n) + 0.5) * c for n, c in zip((NX, NY, NZ), cell)]
    X, Y, Z = np.meshgrid(ax[0] - SIZE[0] / 2, ax[1] - SIZE[1] / 2, ax[2] - 30.0, indexing="ij"); far = np.full(X.shape, 1e3); rng = random.Random(11)
    def puff(x, y, z, r, sz):
        nonlocal far
        far = np.minimum(far, (np.sqrt((X - x) ** 2 + (Y - y) ** 2 + ((Z - z) / sz) ** 2) - r) * 0.75)
    for x in range(-300, 301, 120):
        for y in range(-1000, 1001, 145): puff(x + rng.uniform(-55, 55), y + rng.uniform(-60, 60), 85 + rng.uniform(-10, 40), rng.uniform(105, 160), 0.55)
    for _ in range(60): puff(rng.uniform(-390, 390), rng.uniform(-1100, 1100), rng.uniform(5, 32), rng.uniform(30, 72), 0.6)
    shape = X.shape; big, small = fractal(shape, cell, 60, 420, 2.2, 1), fractal(shape, cell, 22, 110, 1.6, 2)
    inside = -far + big * 26 + small * 13; d = smooth(0, 58, inside) * (0.45 + 0.55 * smooth(-1.2, 1.0, small + 0.5 * big))
    for a, n, m in ((0, NX, 7), (1, NY, 7), (2, NZ, 3)):      # nothing may touch the box
        e = np.minimum(np.arange(n), n - 1 - np.arange(n)) / m; sh = [1, 1, 1]; sh[a] = n; d = d * smooth(0, 1, e).reshape(sh)
    def lit(t): return 0.65 * np.exp(-t * 0.030) + 0.35 * np.exp(-t * 0.007)
    sky = 0.75 * lit(through(d, (0.15, 0.2, 0.97), 13)) + 0.25 * lit(through(d, (0, 0, -1), 13)); lamp = lit(through(d, (0.86, 0.12, -0.5)))
    v = (np.clip(np.stack((d, sky, lamp), -1), 0, 1) * 255 + 0.5).astype(np.uint8); tile(v, os.path.join(folder, "rain_cloud.png")); print("CLOUD filled %.2f sky %.2f..%.2f lamp %.2f..%.2f" % ((d > 0.05).mean(), sky[d > .1].min(), sky[d > .1].max(), lamp[d > .1].min(), lamp[d > .1].max()))
    n = fractal((32, 32, 32), (1, 1, 1), 2.5, 18, 1.4, 5); n = (np.clip(0.5 + n * 0.21, 0, 1) * 255).astype(np.uint8); tile(np.stack((n, n, n), -1), os.path.join(folder, "cloud_noise.png"))


def tile(v, path):      # slice z sits at column z % 8, row z // 8; x runs right, y runs down
    nx, ny, nz = v.shape[:3]; out = np.zeros((ny * (nz // 8), nx * 8, 3), np.uint8)
    for z in range(nz): out[(z // 8) * ny:(z // 8 + 1) * ny, (z % 8) * nx:(z % 8 + 1) * nx] = v[:, :, z].transpose(1, 0, 2)
    png(path, out)


def quads(name, count, folder, second):
    rng = random.Random(7); V, F, uv = [], [], [[], [], []]
    for i in range(count):
        place = (rng.random(), rng.random()); r = (rng.random(), second(rng, i)); c = ((place[0] - 0.5) * 820, (place[1] - 0.5) * 2260, rng.uniform(5, 595)); n = len(V)
        for a, b in ((0, 0), (1, 0), (1, 1), (0, 1)):
            V.append(ue(c[0], c[1] + (a - 0.5) * 2, c[2] + (b - 0.5) * 2))
            for layer, q in zip(uv, ((a, b), r, place)): layer.append((q[0], 1 - q[1]))      # Unreal turns V over on import
        F.append((n, n + 1, n + 2, n + 3))
    me = bpy.data.meshes.new(name); me.from_pydata(V, [], F); mat = bpy.data.materials.new("Rain"); me.materials.append(mat)
    for k, layer in enumerate(uv):
        lay = me.uv_layers.new(name="UV%d" % k)
        for li, loop in enumerate(me.loops): lay.data[li].uv = layer[loop.vertex_index]
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); write_fbx(ob, name, folder); print("MESH", name, len(F))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--out", required=True); a = ap.parse_args(sys.argv[sys.argv.index("--") + 1:]); bpy.ops.wm.read_factory_settings(use_empty=True)
    cloud(a.out); quads("SM_RainStreaks", 5200, a.out, lambda r, i: r.random()); quads("SM_RainSplashes", 1500, a.out, lambda r, i: (0.25, 0.5, 0.75)[i % 3])
