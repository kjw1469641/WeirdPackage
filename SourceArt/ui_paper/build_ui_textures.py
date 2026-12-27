"""Pictures of the paper UI (2026-12-27): paper sheet, soft shadow, left-side darkness, stamp ring.

Run: python build_ui_textures.py   (needs numpy only). The PNGs go next to this file;
Content/Python/configure_ui_paper_textures.py brings them into /Game/UI/Paper.
"""
import os, struct, zlib
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
rng = np.random.default_rng(27)


def save(name, rgba):
    data = (np.clip(rgba, 0, 1) * 255 + 0.5).astype(np.uint8)
    h, w = data.shape[:2]
    raw = b"".join(b"\0" + data[y].tobytes() for y in range(h))
    chunk = lambda tag, body: struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
    with open(os.path.join(HERE, name + ".png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
    print(name, w, h)


def noise(h, w, cell):
    """Smooth value noise, 0..1, blobs about `cell` pixels wide."""
    gh, gw = int(h / cell) + 3, int(w / cell) + 3
    g = rng.random((gh, gw))
    y, x = np.arange(h) / cell, np.arange(w) / cell
    yi, xi = y.astype(int), x.astype(int)
    s = lambda t: t * t * (3 - 2 * t)
    fy, fx = s(y - yi)[:, None], s(x - xi)[None, :]
    a, b = g[yi][:, xi], g[yi][:, xi + 1]
    c, d = g[yi + 1][:, xi], g[yi + 1][:, xi + 1]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def edge_distance(h, w, radius):
    """Pixels inside a rounded rectangle (negative outside)."""
    y, x = np.mgrid[0:h, 0:w] + 0.5
    qx, qy = np.abs(x - w / 2) - (w / 2 - radius), np.abs(y - h / 2) - (h / 2 - radius)
    return radius - (np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0))


# Paper: warm sheet, faint blotches and fibres, a little darker along the edge.
H, W = 640, 1024
cloud = 0.5 * noise(H, W, 46) + 0.3 * noise(H, W, 22) + 0.2 * noise(H, W, 9)
fibre = rng.random((H, W))
fibre = (fibre + np.roll(fibre, 1, 1) + np.roll(fibre, 2, 1)) / 3
inside = edge_distance(H, W, 6)
shade = 1 - 0.03 * np.clip((cloud - 0.42) / 0.4, 0, 1) - 0.015 * (fibre - 0.5) - 0.07 * np.exp(-np.maximum(inside, 0) / 14)
paper = np.ones((H, W, 4))
for i, (top, warm) in enumerate(zip((241, 233, 211), (0.8, 1.0, 1.5))):
    paper[..., i] = top / 255 * (1 - (1 - shade) * warm)
paper[..., 3] = np.clip(inside + 0.5, 0, 1)
save("T_UiPaper", paper)

# Shadow: drawn as a 9-slice behind a sheet that sits at left 14, top 10, right 26, bottom 34 (PaperStyle::ShadowPadding).
N = 128
y, x = np.mgrid[0:N, 0:N] + 0.5
soft = lambda v, lo, hi, s: 0.5 * (np.tanh((v - lo) / s) - np.tanh((v - hi) / s))
shadow = np.zeros((N, N, 4))
shadow[..., 3] = 0.62 * soft(x, 20, 108, 6.0) * soft(y, 20, 103, 6.5)
save("T_UiShadow", shadow)

# Darkness from the left behind the menus: one smooth curve, so it shows no steps.
W = 1024
t = np.arange(W) / (W - 1)
fade = np.zeros((8, W, 4))
fade[..., :3] = np.array([11, 16, 22]) / 255
k = np.clip((t - 0.06) / 0.64, 0, 1)
fade[..., 3] = 0.88 * (1 - k * k * (3 - 2 * k))
save("T_UiFade", fade)

# Stamp ring: red ink that did not take everywhere.
N = 288
y, x = np.mgrid[0:N, 0:N] + 0.5
r = np.hypot(x - N / 2, y - N / 2)
ring = np.clip(6.5 - np.abs(r - 134) + 0.5, 0, 1)
worn = np.clip((0.55 * rng.random((N, N)) + 0.45 * noise(N, N, 5) + 0.25 * noise(N, N, 30) - 0.30) * 4, 0.12, 1)
stamp = np.ones((N, N, 4)) * np.array([185, 47, 38, 255]) / 255
stamp[..., 3] = ring * worn
save("T_UiStampRing", stamp)
