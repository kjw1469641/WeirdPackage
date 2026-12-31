"""Pictures of the loading screens (2026-12-30, 진우 picked C "밤길 트럭" for travel, A "송장 바코드" for the start).

1. python build_loading_art.py html <work folder>   writes one page with every picture
2. render_loading_art.ps1 <work folder>             headless Edge and ffmpeg turn it into PNG files next to this file
3. python build_loading_art.py sky                  the skies and the start background (numpy, dithered)
The truck and its wheel come from render_truck.py. T_Load*.png go to /Game/UI/Loading (configure_loading_textures.py);
Start*.png are read as plain files from Content/Slate/Loading, because the start screen is up before any asset loads.
"""
import os, random, shutil, struct, sys, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = "E:/unreal/.wp-claude/scratch/loading"
NIGHT = {"far": "#1e2a3b", "near": "#121a26", "lit": "#f0c878"}
DAWN = {"far": "#8d7180", "near": "#54495c", "lit": "#f7dfae"}
STRIP_W, STRIP_H = 2048, 512


def houses(seed, col, lit, scale):
    """A row of houses that fits the strip exactly, so the strip can repeat."""
    rng = random.Random(seed)
    row, x = [], 24.0
    while True:
        w, h, r = rng.randint(170, 300) * scale, rng.randint(120, 190) * scale, rng.randint(60, 100) * scale
        kind, gap = rng.random(), rng.randint(20, 140) * scale
        if x + w > STRIP_W - 24:
            break
        if kind < 0.8:
            row.append((x, w, h, r, kind < 0.16, rng.random(), rng.random(), rng.random(), rng.random()))
        x += w + gap
    out = ""
    for x, w, h, r, tall, a, b, c, d in row:
        if tall:
            h, r = h * 2.2, 0
        y = STRIP_H
        out += '<polygon fill="%s" points="%d,%d %d,%d %d,%d %d,%d %d,%d"/>' % (col, x, y, x, y - h, x + w / 2, y - h - r, x + w, y - h, x + w, y)
        for floor, roll in enumerate((a, b, c) if tall else (a,)):
            if roll < 0.75:
                side = 0.2 if (d * (floor + 3)) % 1 < 0.5 else 0.58
                out += '<rect fill="%s" x="%d" y="%d" width="%d" height="%d"/>' % (lit, x + w * side, y - h * 0.75 + floor * 78 * scale, 34 * scale, 40 * scale)
    return out


def barcode(width, seed=8):
    rng, x, out = random.Random(seed), 0, ""
    while x < width - 8:
        w = rng.choice([3, 3, 5, 8])
        out += '<i style="position:absolute;left:%dpx;top:0;bottom:0;width:%dpx;background:#1d1a16"></i>' % (x, w)
        x += w + rng.choice([3, 4, 7])
    return out


def pages():
    svg = lambda w, h, body: (w, h, '<svg width="%d" height="%d" style="display:block">%s</svg>' % (w, h, body))
    yield "T_LoadFarNight", svg(STRIP_W, STRIP_H, houses(5, NIGHT["far"], NIGHT["lit"], 0.62))
    yield "T_LoadNearNight", svg(STRIP_W, STRIP_H, houses(11, NIGHT["near"], NIGHT["lit"], 1.0))
    yield "T_LoadFarDawn", svg(STRIP_W, STRIP_H, houses(5, DAWN["far"], DAWN["lit"], 0.62))
    yield "T_LoadNearDawn", svg(STRIP_W, STRIP_H, houses(11, DAWN["near"], DAWN["lit"], 1.0))
    yield "T_LoadLamp", svg(96, 400, '<rect x="8" y="8" width="9" height="392" fill="#1b2029"/><rect x="8" y="4" width="76" height="9" fill="#1b2029"/><rect x="52" y="11" width="34" height="9" fill="#ffe3a4"/>')
    yield "T_LoadGlow", svg(320, 320, '<defs><radialGradient id="l"><stop offset="0" stop-color="#ffd58a" stop-opacity=".72"/><stop offset=".35" stop-color="#ffd58a" stop-opacity=".34"/><stop offset="1" stop-color="#ffd58a" stop-opacity="0"/></radialGradient></defs><circle cx="160" cy="160" r="158" fill="url(#l)"/>')
    yield "T_LoadBeam", svg(720, 224, '<defs><linearGradient id="b" x1="0" x2="1"><stop offset="0" stop-color="#ffe9b0" stop-opacity=".72"/><stop offset="1" stop-color="#ffe9b0" stop-opacity="0"/></linearGradient><filter id="f"><feGaussianBlur stdDeviation="3"/></filter></defs><polygon filter="url(#f)" points="4,92 716,12 716,212 4,120" fill="url(#b)"/>')
    yield "T_LoadMoon", svg(180, 180, '<path d="M96 16a74 74 0 1 0 66 110a59 59 0 1 1-66-110z" fill="#f3dc9a"/>')
    yield "T_LoadShadow", svg(640, 64, '<defs><filter id="f" x="-10%" y="-60%" width="120%" height="220%"><feGaussianBlur stdDeviation="8"/></filter></defs><ellipse filter="url(#f)" cx="320" cy="32" rx="292" ry="12" fill="#000" fill-opacity=".7"/>')
    grain = '<svg width="0" height="0" style="position:absolute"><filter id="grain" x="0" y="0" width="100%" height="100%"><feTurbulence type="fractalNoise" baseFrequency=".012 .016" numOctaves="4" seed="4"/><feColorMatrix values="0 0 0 0 .55  0 0 0 0 .42  0 0 0 0 .22  .9 0 0 0 -.28"/></filter></svg>'
    label = grain + '<div style="position:absolute;left:40px;top:30px;width:1080px;height:600px;box-sizing:border-box;background:#f7f5ee;border:5px solid #1d1a16;border-radius:4px;padding:36px 52px;filter:drop-shadow(3px 5px 4px #0008) drop-shadow(8px 14px 14px #0006)"><div style="position:absolute;inset:0;filter:url(#grain);opacity:.18;mix-blend-mode:multiply"></div><div style="display:flex;justify-content:space-between;font-size:30px;color:#5c5346"><span>꿈결물류 · 새벽 배송</span><span>No. 0001</span></div><div style="border-top:5px solid #1d1a16;margin:14px 0 26px"></div><div style="font-size:150px;font-weight:700;letter-spacing:-6px;line-height:1.05">이상한 택배</div><div style="font-size:34px;margin-top:14px;color:#5c5346">받는 분 문 앞까지 조심히 옮겨 주세요</div><div style="position:absolute;left:52px;bottom:44px;width:960px;height:130px;opacity:.13">%s</div></div>' % barcode(960)
    yield "StartLabel", (1180, 690, label)
    yield "StartBarcode", (960, 130, barcode(960))
    yield "StartSticker", (260, 110, '<div style="position:absolute;left:18px;top:24px;transform:rotate(-7deg);background:#c8352c;color:#fff;font-size:36px;font-weight:700;padding:8px 26px;line-height:1.3;white-space:nowrap">취급 주의</div>')
    yield "StartNote", (400, 60, '<div style="width:400px;text-align:center;font-size:32px;line-height:60px;color:#f3ecd8;opacity:.85">짐을 싣는 중</div>')


def html(work):
    """All pictures on one page, below each other: one browser start instead of one per picture."""
    os.makedirs(work, exist_ok=True)
    for font in ("NotoSansKR-Regular.ttf", "NotoSansKR-Bold.ttf"):
        if not os.path.exists(os.path.join(work, font)):
            shutil.copy(os.path.join(FONTS, font), work)
    css = "@font-face{font-family:N;src:url(NotoSansKR-Regular.ttf)}@font-face{font-family:N;font-weight:700;src:url(NotoSansKR-Bold.ttf)}*{margin:0}body{font-family:N;color:#2b2620;overflow:hidden;position:relative}"
    y, body, crops = 0, "", []
    for index, (name, (w, h, part)) in enumerate(pages()):
        part = part.replace('id="', 'id="p%d' % index).replace("url(#", "url(#p%d" % index)
        body += '<div style="position:absolute;left:0;top:%dpx;width:%dpx;height:%dpx;overflow:hidden">%s</div>' % (y, w, h, part)
        crops.append("%s %d %d %d" % (name, w, h, y))
        y += h
    with open(os.path.join(work, "all.html"), "w", encoding="utf-8") as f:
        f.write("<!doctype html><meta charset=utf-8><style>%s</style>%s" % (css, body))
    with open(os.path.join(work, "list.txt"), "w") as f:
        f.write("%d %d\n" % (STRIP_W, y) + "\n".join(crops))


def sky():
    import numpy as np
    rng = np.random.default_rng(30)
    def save(name, rgb):
        data = np.clip(rgb * 255 + rng.random(rgb.shape), 0, 255).astype(np.uint8)
        h, w = data.shape[:2]
        raw = b"".join(b"\0" + data[y].tobytes() for y in range(h))
        chunk = lambda tag, body: struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag + body))
        with open(os.path.join(HERE, name + ".png"), "wb") as f:
            f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
        print(name, w, h)
    hexrgb = lambda c: [int(c[i:i + 2], 16) / 255 for i in (1, 3, 5)]
    def ramp(stops, h, w):
        t = np.linspace(0, 1, h)
        cols = np.stack([np.interp(t, [s[0] for s in stops], [hexrgb(s[1])[k] for s in stops]) for k in range(3)], 1)
        return np.repeat(cols[:, None, :], w, 1)
    save("T_LoadSkyNight", ramp([(0, "#0c1320"), (0.75, "#2d3c52"), (1, "#2d3c52")], 1080, 256))
    save("T_LoadSkyDawn", ramp([(0, "#46617f"), (0.55, "#d99a7c"), (0.78, "#f3cf9a"), (1, "#f3cf9a")], 1080, 256))
    y, x = np.mgrid[0:1080, 0:1920]
    d = np.clip(np.hypot((x - 960) / 1300, (y - 486) / 800) / 0.75, 0, 1)[..., None]
    save("StartBack", np.array(hexrgb("#23303f")) * (1 - d) + np.array(hexrgb("#0d131b")) * d)


if __name__ == "__main__":
    html(sys.argv[2]) if sys.argv[1] == "html" else sky()
