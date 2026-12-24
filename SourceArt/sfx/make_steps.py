"""Footsteps per floor, layered from CC0 recordings (OpenGameArt, list in Docs/ThirdPartyCredits.md) over the soft thump of the carpet step 진우 chose, so it is the same courier everywhere.
Run with Blender's python: python make_steps.py <step recordings wav> <hazard recordings wav> <out_dir> <page.html> [game]
"""
import base64, io, os, sys, wave
import numpy as np
STEPS, HITS, OUT, PAGE = sys.argv[1:5]; MODE = sys.argv[5:]
HERE = os.path.dirname(os.path.abspath(__file__))
keep = sys.argv; sys.argv = ["", HITS, OUT, PAGE]
exec(open(os.path.join(HERE, "make_real.py"), encoding="utf-8").read().split("\nglass = read(")[0].split('"""', 2)[2]); sys.argv = keep   # helpers: read, pitch, lp, hp, norm, mix, sweep, decay, room ...
SEC = .34
def rec(n):
    for d in (STEPS, HITS):
        if os.path.exists(os.path.join(d, n + ".wav")): return read(os.path.join(d, n + ".wav"))
    raise FileNotFoundError(n)
def env(x, w=.006): k = n_of(w); c = np.cumsum(np.pad(x ** 2, (k, 0))); return np.sqrt(np.maximum(c[k:] - c[:-k], 0) / k)
def piece(n, k, top, lo=0, sec=.2, soft=.004, sat=2.0):   # one recorded step from its first contact on, k = pitch
    x = pitch(rec(n), k); e = env(x); i = max(0, int(np.argmax(e > .25 * e.max())) - n_of(.008)); x = x[i:i + n_of(sec)]
    x = np.pad(x, (0, n_of(sec) - len(x))); x = lp(x, top); x = hp(x, lo) if lo else x
    x = x * np.minimum(np.arange(len(x)) / n_of(soft), 1) * np.linspace(1, 0, len(x)) ** .7
    return np.tanh(sat * norm(x)) / np.tanh(sat)
def thud(r, a=1.0, low=1.0, tau=.035): p = r.uniform(.92, 1.08) * low; return a * .9 * sweep(.2, 130 * p, 62 * p, .02) * decay(.2, tau, .003)
def carpet(r, i): return step_carpet(r)
FAN, SAND = ("StoneL1", "StoneR1", "StoneL2", "StoneR2", "StoneL3"), ("SandL1", "SandR1", "SandL2", "SandR2", "SandR3")
RPG = ("footstep00", "footstep03", "footstep07", "footstep08", "footstep06"); LTH = ("step_lth1", "step_lth2", "step_lth33", "step_lth4", "step_lth1")
def j(r, w=.05): return r.uniform(1 - w, 1 + w)
# ---- tiles of the warehouse
def tile_1(r, i): return mix(SEC, (0, thud(r, .8)), (0, .75 * piece(RPG[i], .82 * j(r), 2200, 120, .1)))
def tile_2(r, i): return mix(SEC, (0, thud(r, .7)), (0, .55 * piece(FAN[i], .62 * j(r), 2600, 250, .13)), (.012, .3 * piece(LTH[i], .9, 1800, 150, .14)))
def tile_3(r, i): return mix(SEC, (0, thud(r, .9, .85, .05)), (0, .4 * piece(FAN[i], .42 * j(r), 1500, 160, .2)), (0, .35 * piece(RPG[i], .62 * j(r), 1100, 100, .08)))
# ---- road and pavement
def road_1(r, i): return mix(SEC, (0, thud(r, .9)), (0, .45 * piece(FAN[i], .5 * j(r), 1900, 200, .15)))
def road_2(r, i): return mix(SEC, (0, thud(r, .8)), (.004, .34 * piece(FAN[i], .6 * j(r), 2300, 250, .13)), (.03, .22 * piece(SAND[i], .55 * j(r), 3200, 700, .16, .02)))
def road_3(r, i): return mix(SEC, (0, thud(r, .9, .9)), (0, .6 * piece(LTH[i], .75 * j(r), 1500, 120, .07)), (.01, .12 * piece(SAND[i], .4 * j(r), 1800, 400, .14, .02)))
# ---- grass
def grass_1(r, i): return mix(SEC, (0, thud(r, .55, .85)), (.004, .5 * piece(SAND[i], .5 * j(r), 3000, 500, .22, .015)))
def grass_2(r, i): return mix(SEC, (0, thud(r, .5, .85)), (0, .5 * piece(("leaves01", "leaves02")[i % 2], (.8, .86, .74, .8, .84)[i] * j(r), 3600, 600, .17, .02)))
def grass_3(r, i): return mix(SEC, (0, thud(r, .9, .75, .045)), (.008, .26 * piece(SAND[i], .42 * j(r), 2100, 400, .24, .025)), (.03, .16 * piece(("leaves01", "leaves02")[i % 2], .55 * j(r), 3200, 700, .24, .03)))
# ---- steel deck and ramp of the truck
SHEET, MHIT = ("metal_sheet_01", "metal_sheet_02", "metal_sheet_04", "metal_sheet_05", "metal_sheet_01"), ("metal_hit_02", "metal_hit_03", "metal_hit_04", "metal_hit_05", "metal_hit_01")
def deck(r, tau=.09): p = j(r, .03); return modes(SEC, ((121 * p, tau, 1), (242 * p, tau * .6, .5), (363 * p, tau * .35, .35))) * np.minimum(t_of(SEC) / .003, 1)   # in step with each other: no wobble
def steel_1(r, i): return mix(SEC, (0, thud(r, .8)), (0, .45 * deck(r)), (0, .3 * piece(SHEET[i], .6 * j(r), 1800, 150, .2)))
def steel_2(r, i): return mix(SEC, (0, thud(r, .8)), (0, .5 * piece(MHIT[i], .5 * j(r), 2200, 150, .28)))
def steel_3(r, i): return mix(SEC, (0, thud(r, .9, .9, .05)), (0, .4 * deck(r, .05)), (0, .3 * piece(RPG[i], .7 * j(r), 1500, 120, .07)), (0, .12 * piece(SHEET[i], .45 * j(r), 1100, 150, .2)))
# ---- the plank over a hole
WH, KDD = ("wood_hit_01", "wood_hit_02", "wood_hit_03", "wood_hit_08", "wood_hit_05"), ("wood01", "wood02", "wood03", "wood01", "wood03")
def wood_1(r, i): return mix(SEC, (0, thud(r, .7)), (0, .8 * piece(KDD[i], (1.15, 1.1, 1.05, 1.22, 1.12)[i] * j(r), 1800, 90, .22)))
def wood_2(r, i): return mix(SEC, (0, thud(r, .7)), (0, .5 * piece(WH[i], .6 * j(r), 2000, 130, .24)))
def wood_3(r, i): return mix(SEC, (0, thud(r, .7)), (0, .45 * piece(WH[i], .55 * j(r), 1600, 130, .24)), (.05, (.0, .3, .0, .22, .12)[i] * piece("wood_squeak_01", .55 * j(r), 2000, 250, .28, .03)))

GROUPS = {"StepTile": ("창고 타일", ((("1 단단한 바닥", "낮고 짧은 구두 굽 느낌", tile_1), ("2 매끈한 타일", "또각이 조금 더 또렷함", tile_2), ("3 둥근 바닥", "가장 낮고 묵직함", tile_3)))),
          "StepRoad": ("도로·골목·현관 앞길", (("1 묵직한 길", "돌바닥을 낮게", road_1), ("2 까끌한 길", "작은 모래알이 밟힘", road_2), ("3 부드러운 길", "가장 조용하고 둥근 소리", road_3))),
          "StepGrass": ("잔디", (("1 사박사박", "마른 풀을 밟는 소리", grass_1), ("2 바스락", "잎이 많은 풀", grass_2), ("3 푹신", "발이 묻히는 부드러운 풀", grass_3))),
          "StepSteel": ("트럭 짐칸·경사판", (("1 텅텅", "속 빈 철판", steel_1), ("2 철컹", "쇠 소리가 더 남", steel_2), ("3 둔한 철판", "낮고 짧음", steel_3))),
          "StepWood": ("빌라 무너진 바닥의 판자", (("1 둥근 나무", "속이 찬 나무", wood_1), ("2 두꺼운 판자", "단단하게 툭", wood_2), ("3 삐걱 판자", "2에 가끔 삐걱", wood_3)))}
def ear(x):   # A-weighted level: how loud it seems
    X = np.abs(np.fft.rfft(x, 1 << 15)) ** 2; f = np.fft.rfftfreq(1 << 15, 1 / SR); f2 = f ** 2 + 1e-9
    A = 12194 ** 2 * f2 ** 2 / ((f2 + 20.6 ** 2) * np.sqrt((f2 + 107.7 ** 2) * (f2 + 737.9 ** 2)) * (f2 + 12194 ** 2)); return np.sqrt((X * A ** 2).sum())
def takes(name, fn):
    T = []
    for i in range(5):
        x = np.asarray(fn(rng(f"{name}_{i}"), i), float); x = x - x.mean(); k = n_of(.03); x[-k:] *= np.linspace(1, 0, k); T.append(x)
    return T
def wav(x):
    b = io.BytesIO()
    with wave.open(b, "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    return b.getvalue()
REF = [finish(step_carpet(rng(f"Step_Carpet_{i}")), .6) for i in range(1, 6)]; WANT = np.mean([ear(x) for x in REF])
def level(T, over=1.12):   # as loud to the ear as the carpet, a touch more: harder floors carry
    out = []
    for x in T: x = x * WANT * over / ear(x); m = np.abs(x).max(); out.append(x if m < .9 else .9 * np.tanh(x / .9)); 
    return out
ORDER = (0, 2, 1, 4, 3, 1, 0, 3, 2, 4)
def demo(T):   # as in the game: eight walking steps, then eight running ones
    return .8 * mix(5.0, *((.1 + i * .3, .65 * T[ORDER[i % 10]]) for i in range(8)), *((2.7 + i * .25, T[ORDER[(i + 3) % 10]]) for i in range(8)))
CHOSEN = {"StepTile": 1, "StepRoad": 3, "StepGrass": 3, "StepSteel": 3, "StepWood": 1}   # 진우 12-23
if MODE == ["game"]:
    for n, i in CHOSEN.items():
        for t, x in enumerate(level(takes(f"{n}_{i}", GROUPS[n][1][i - 1][2])), 1): open(os.path.join(HERE, "sounds", f"SW_{n}_{t}.wav"), "wb").write(wav(x))
    sys.exit()
os.makedirs(OUT, exist_ok=True)
tail_ = open(os.path.join(HERE, "make_hazards.py"), encoding="utf-8").read().split('for n in again) + """', 1)[1].split('"""', 1)[0].replace("\\\\n", "\\n")
html = ['<!DOCTYPE html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>바닥별 발소리 시안</title><style>:root{color-scheme:light dark}body{font:16px/1.5 "Malgun Gothic",sans-serif;max-width:720px;margin:24px auto;padding:0 16px}h1{font-size:24px}h2{font-size:19px;margin:28px 0 4px}.r{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1.3fr);gap:12px;align-items:center;padding:8px 0;border-top:1px solid #8884}small{display:block;opacity:.75}audio{width:100%}</style><h1>바닥별 발소리 시안</h1><p>각각 걷기 여덟 걸음 뒤에 뛰기 여덟 걸음입니다. 게임에서 나는 박자와 크기 그대로입니다. 아직 게임에는 넣지 않았습니다.</p>']
def row(l, note, x, extra=""): return f'<div class="r"><div><label>{extra} <b>{l}</b></label><small>{note}</small></div><audio controls src="data:audio/wav;base64,{base64.b64encode(wav(x)).decode()}"></audio></div>'
html.append("<h2>지금 소리 (비교용)</h2>" + row("카펫", "빌라 복도는 빨간 카펫이라 그대로 둡니다", demo(REF)))
def again(x): e = env(x, .008); p = int(e.argmax()); q = e[p:]; low = np.minimum.accumulate(q); return 20 * np.log10(max(1e-3, ((q - low) / e.max())[n_of(.03):].max()))   # a second hit in one step, dB under the first
def show(n, T):
    x = np.concatenate(T); X = np.abs(np.fft.rfft(x)) ** 2; f = np.fft.rfftfreq(len(x), 1 / SR); S = X.sum()
    print(f"{n:12} peak {max(np.abs(t).max() for t in T):.2f} ear {np.mean([ear(t) for t in T]) / WANT:.2f} second {" ".join("%3.0f" % again(t) for t in T)} | " + " ".join(f"{100 * X[(f >= a) & (f < b)].sum() / S:3.0f}" for a, b in ((0, 120), (120, 500), (500, 1000), (1000, 2000), (2000, 4000), (4000, 22050))) + " | " + "".join("%d" % min(9, 9 * v / max(env(T[0])) + .5) for v in env(T[0])[::n_of(.015)]))
print("band share:   <120 -500 -1k -2k -4k >4k"); show("carpet", REF)
for n, (title, rows) in GROUPS.items():
    html.append(f"<h2>{title}</h2>")
    for i, (l, note, fn) in enumerate(rows, 1):
        T = level(takes(f"{n}_{i}", fn)); show(f"{n}_{i}", T); open(os.path.join(OUT, f"{n}_{i}.wav"), "wb").write(wav(demo(T)))
        html.append(row(l, note, demo(T), f'<input type="radio" name="{n}" value="{l}" data-t="{title}">'))
open(PAGE, "w", encoding="utf-8").write("\n".join(html) + tail_)
