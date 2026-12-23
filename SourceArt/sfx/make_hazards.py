"""Guard dog, mower, electric gate, collapsing floor, truck and rain sounds, cut and layered from CC0 recordings (OpenGameArt, list in Docs/ThirdPartyCredits.md).
Run with Blender's python: python make_hazards.py <recordings as mono 44.1 kHz wav> <out_dir> <page.html>
"""
import base64, io, os, sys, wave
import numpy as np
SAMPLES, OUT, PAGE = sys.argv[1:4]
HERE = os.path.dirname(os.path.abspath(__file__))
exec(open(os.path.join(HERE, "make_real.py"), encoding="utf-8").read().split("\nglass = read(")[0].split('"""', 2)[2])   # helpers: read, cut, pitch, lp, hp, norm, mix, sweep, decay ...
def rec(n): return read(os.path.join(SAMPLES, n + ".wav"))
def full(x, k=2.5): return np.tanh(k * norm(x))                      # one stray peak must not make the rest quiet
def loop(x, sec, xf=.25):                                            # the end is blended into the start: no seam
    a, b = n_of(sec), n_of(xf); y = x[:a + b].copy(); w = np.sqrt(np.linspace(0, 1, b)); y[:b] = y[:b] * w + y[a:a + b] * w[::-1]; return y[:a]
def tile(x, sec): return np.tile(x, int(np.ceil(sec * SR / len(x))))[:n_of(sec)]
def thump(f0=120, f1=48, tau=.09): return sweep(.5, f0, f1, .04) * decay(.5, tau, .002)
def even_level(x, w=.08):
    k = n_of(w); p = np.pad(x, (k, k), "reflect"); e = np.sqrt(np.convolve(p ** 2, np.ones(k) / k, "same")) + 1e-3; return norm((p / e)[k:-k])

# ---- dog: six real barks in one recording
RAW = rec("raw_Dog_Bark"); BARK = [cut(RAW, a, b, .004, .06) for a, b in ((.31, .6), (.9, 1.2), (2.64, 2.93), (8.15, 8.42), (9.42, 9.65))]
def bark(i, k, top=5000): return lp(pitch(BARK[i % 5], k), top)
def barks(k, top=5000, body=0): return lambda: mix(1.5, (0, bark(0, k, top)), (.42, .9 * bark(1, k, top)), (.95, bark(2, k, top)), *(((0, body * thump(190, 110, .07)), (.42, body * thump(190, 110, .07)), (.95, body * thump(190, 110, .07))) if body else ()))
G1, G2, G3 = (rec(n) for n in ("dog-growl", "dog-grumble", "dog-snarl"))
def growl(k, top): return lambda: lp(mix(2.0, (0, pitch(cut(G2, .04, .5, .08, .12), k)), (.33 / k, pitch(cut(G1, .02, .5, .1, .12), k)), (.66 / k, pitch(cut(G3, .01, .55, .08, .2), k))), top)
def bite_1(): return mix(.9, (0, .8 * lp(pitch(cut(G3, .01, .4, .01, .1), .9), 3500)), (.2, bark(0, .82)), (.23, .5 * thump(160, 70, .05)))
def bite_2(): return mix(.8, (0, lp(pitch(cut(G3, .01, .5, .01, .15), .8), 3000)), (.3, .9 * norm(lp(rec("wood_hammer_02"), 1500))), (.3, .5 * thump(150, 60, .05)))

# ---- robot mower: the steady part of an electric drill; the blade beats on top
DRILL = even_level(cut(rec("ws_drill_long"), .7, 2.95, .001, .001)); GEN = rec("loop_generator_1")
def beat(sec, hz, depth): return 1 - depth * (.5 + .5 * np.cos(2 * np.pi * round(hz * sec) / sec * t_of(sec)))
def mow_1(): return loop(lp(pitch(DRILL, .62), 2600), 3.0) * beat(3.0, 13, .45)
def mow_2(): s = 3.0; return .8 * norm(loop(lp(pitch(DRILL, .5), 1900), s)) * beat(s, 11, .6) + .7 * norm(loop(lp(full(pitch(GEN, 1.5), 3), 900), s)) * beat(s, 11, .3)
def mow_3(): s = 3.0; return loop(lp(even_level(pitch(cut(rec("ws_machine"), 2, 8, .01, .01), .7), .5), 2400), s) + .35 * norm(loop(lp(full(pitch(GEN, 1.3), 3), 700), s))
def hit_1(): return mix(.9, (0, norm(lp(rec("wood_hit_09"), 2500))), (0, .8 * thump()), (.02, .5 * lp(pitch(cut(rec("ws_drill_short_1"), .12, 1.0, .002, .5), .5), 2500)))
def hit_2(): return mix(1.0, (0, 1.1 * thump(140, 50, .1)), *((a, v * norm(lp(rec("wood_hit_04"), 3000))) for a, v in ((0, 1), (.07, .55), (.14, .4), (.21, .25))))

# ---- electric gate
SP = rec("continuousspark"); ZAP = [cut(SP, a, a + .022, .0005, .008) for a in (.0, .036, .072, .108, .143, .18)]
def hum(sec, amps=(.35, 1, .3, .8, .3, .5, .2, .4, .1, .25)): return norm(sum(a * np.sin(2 * np.pi * 60 * (i + 1) * t_of(sec) + i) for i, a in enumerate(amps)))
def sparks(sec, count, k, seed, top=6000):
    r = rng(seed); y = np.zeros(n_of(sec))
    for at in r.uniform(0, sec - .06, count): z = pitch(ZAP[r.integers(6)], k * r.uniform(.85, 1.2)); i = n_of(at); y[i:i + len(z)] += r.uniform(.25, 1) * z
    return lp(y, top)
def fence_1(): return .55 * hum(3.0) + .7 * norm(sparks(3.0, 26, .55, "f1", 4500))
def fence_2(): return .25 * hum(3.0) + norm(sparks(3.0, 95, .5, "f2", 5000))
def fence_3(): return .9 * full(hum(3.0), 1.5) * beat(3.0, 7, .35) + .25 * norm(sparks(3.0, 8, .5, "f3", 3500))
def zap(sec, k, top, seed): return norm(sparks(sec, int(sec * 260), k, seed, top) * decay(sec, sec * .45, .001))
def shock_1(): return mix(.8, (0, full(zap(.5, .5, 5000, "z1"))), (0, .7 * thump(150, 55, .1)), (0, .4 * hum(.45) * decay(.45, .2)))
def shock_2(): return mix(.9, (0, 1.2 * thump(170, 45, .14)), (0, .9 * full(zap(.22, .38, 3500, "z2"))), (.3, .35 * zap(.4, .5, 4000, "z3")))

# ---- floor
CR5 = rec("impactcrunch05")
def creak_1(): return lp(pitch(even_level(cut(CR5, .1, .6, .02, .05), .15), .72), 3200)
def creak_2(): return mix(.9, (0, lp(pitch(norm(rec("wood_squeak_01")), .6), 3000)), (.12, .7 * lp(pitch(norm(rec("wood_cracking_04")), .55), 2500)))
def creak_3(): return mix(1.0, *((a, v * lp(pitch(norm(rec(n)), k), 2800)) for a, v, n, k in ((0, .6, "wood_cracking_02", .55), (.18, .5, "wood_cracking_01", .5), (.32, .9, "wood_breaking_01", .55), (.62, .6, "wood_cracking_04", .5))))
def debris(at, v): return ((at, v * lp(pitch(norm(rec("wood_falling_05")), .7), 3000)), (at + .45, .6 * v * lp(pitch(norm(rec("wood_falling_03")), .7), 2500)))
def fall_1(): return mix(1.9, (0, full(lp(pitch(cut(CR5, .6, 1.25, .002, .2), .75), 3800))), (0, 1.0 * thump(130, 42, .16)), *debris(.35, .5))
def fall_2(): return mix(2.0, (0, full(lp(pitch(cut(rec("impactcrunch03"), .1, .8, .002, .2), .6), 3200))), (.02, 1.2 * thump(110, 38, .2)), *debris(.6, .45))
def fall_3(): return mix(1.7, (0, norm(lp(pitch(rec("wood_breaking_01"), .6), 3500))), (.05, full(lp(pitch(cut(rec("impactcrunch04"), .1, .75, .002, .2), .65), 2600))), (.05, 1.1 * thump(120, 40, .18)), (.9, .45 * norm(lp(rec("bfh1_wood_hit_02"), 900))))

# ---- truck: loops are played faster or slower with the speed
def periodic(x, lo=.55):   # the length at which the recording best repeats itself, its end blended into its start over 60 ms
    w = n_of(.06); a = x[:w]; c = [(np.corrcoef(a, x[i:i + w])[0, 1], i) for i in range(n_of(lo), len(x) - w, 4)]; return loop(x, max(c)[1] / SR + .5 / SR, .06)
IDLE = periodic(rec("loop_0"))
def engine(k, top, knock, seed, drive=4, mid=1.0):
    p = pitch(IDLE, k); n = 5; x = np.tile(p, n); y = np.tanh(drive * norm(x)); e = np.clip(norm(x), 0, 1) ** 2
    lo = norm(lp(x, 160)); m = norm(np.tile(lp(np.tile(hp(np.tanh(drive * 2 * norm(p)), 170), 3), top)[len(p):2 * len(p)], n))   # the growl above the rumble, or small speakers play nothing
    return .55 * lo + mid * .6 * m + knock * norm(lp(band(rng(seed), len(x) / SR + .001, 250, 1800), 1500)[:len(x)] * e)
def eng_1(): return engine(.62, 600, .12, "e1", 2.5, .8)
def eng_2(): return engine(.55, 1100, .6, "e2")
def eng_3(): return engine(.75, 1500, .3, "e3", 6, 1.2)
def start(k, eng): return lambda: mix(2.6, (0, .8 * lp(pitch(cut(rec("generic_car_startengine"), .0, 1.02, .02, .05), k), 3000)), (.95 / k, np.pad(eng(), (0, 0))[:n_of(1.5)] * decay(1.5, 2, .05) * .9), (.93 / k, .6 * thump(110, 45, .12)))
def door_1(): return mix(.8, (0, lp(rec("door_closing"), 4000)[n_of(.05):]), (.05, .3 * thump(130, 60, .05)))
def door_2(): return mix(.9, (0, lp(pitch(rec("door_closing"), .72), 2800)[n_of(.08):]), (.06, .6 * thump(115, 48, .08)))
def cargo_1(): return mix(1.7, (0, .7 * lp(pitch(norm(rec("metal_open_01")), .7), 3000)), (1.15, lp(pitch(norm(rec("metal_slam_01")), .7), 2600)), (1.15, .7 * thump(115, 48, .09)))
def cargo_2(): return mix(1.7, (0, .55 * lp(pitch(cut(rec("ws_drill4"), .0, 1.1, .05, .2), .45), 1600)), (1.15, lp(pitch(norm(rec("wood_close_01")), .7), 2200)), (1.15, .8 * thump(110, 45, .1)))

# ---- rain
def rain(n, a, top, k=1.0): return lambda: loop(lp(pitch(rec(n), k)[n_of(a):], top), 5.0, 1.0)
def rain_3(): return rain("2_rain", 6, 5500)() * .8 + .5 * norm(rain("1_rain", 12, 2500, .8)()) * np.abs(rain("2_rain", 6, 5500)()).max()
TH = rec("rain-thunder")
def thunder(a, b, k, top, att): return lambda: full(lp(pitch(cut(TH, a, b, att, 1.5), k), top), 1.6)

GROUPS = {
 "DogBark": ("경비견: 나를 발견하고 짖기", .85, (("1 녹음 그대로", "보통 크기 개", barks(1)), ("2 큰 개", "조금 낮춤", barks(.8, 4500, .25)), ("3 아주 큰 개", "많이 낮춤, 묵직함", barks(.66, 4000, .45)))),
 "DogGrowl": ("경비견: 쫓아오며 으르렁", .6, (("1 으르렁", "녹음에 가까움", growl(.95, 5000)), ("2 낮게 으르렁", "더 크고 낮은 개", growl(.72, 3500)))),
 "DogBite": ("경비견: 물기", .85, (("1 으르 왕!", "으르렁대다 짖으며 물기", bite_1), ("2 으르 텁", "으르렁대다 이빨이 닫힘", bite_2))),
 "MowerLoop": ("잔디깎이: 돌아다니는 소리 (이어서 반복)", .5, (("1 위이잉", "전동 모터 + 도는 날", mow_1), ("2 우우웅", "더 낮고 힘센 모터", mow_2), ("3 덜덜덜", "고장 난 기계", mow_3))),
 "MowerHit": ("잔디깎이: 부딪힘", .85, (("1 퍽 위잉", "부딪히고 모터가 풀림", hit_1), ("2 퍽 드드득", "부딪히고 날이 걸림", hit_2))),
 "FenceBuzz": ("감전 대문: 전기 흐르는 소리 (이어서 반복)", .45, (("1 웅- 지직", "낮은 웅 소리에 가끔 지직", fence_1), ("2 지지지직", "불꽃이 계속 튐", fence_2), ("3 우웅", "거의 웅 소리만", fence_3))),
 "FenceShock": ("감전 대문: 감전됨", .9, (("1 빠지지직", "전기 소리가 앞섬", shock_1), ("2 펑 지직", "묵직하게 튕겨 나감", shock_2))),
 "FloorCreak": ("꺼지는 바닥: 밟았을 때 경고", .6, (("1 끼기긱", "나무가 휘는 소리", creak_1), ("2 삐걱 뚝", "짧은 삐걱 + 금 감", creak_2), ("3 뚝 뚝 우직", "여기저기 금 감", creak_3))),
 "FloorFall": ("꺼지는 바닥: 무너짐", .95, (("1 와르르", "부서지고 조각이 떨어짐", fall_1), ("2 쿠구궁", "더 낮고 묵직함", fall_2), ("3 우지끈 쿵", "부러지고 한 번에 떨어짐", fall_3))),
 "TruckEngine": ("트럭: 엔진 (이어서 반복, 속도에 따라 높아짐)", .7, (("1 부드러운 엔진", "낮게 부르릉", eng_1), ("2 덜덜대는 디젤", "일하는 트럭 느낌", eng_2), ("3 힘 좋은 엔진", "조금 더 높고 거침", eng_3))),
 "TruckStart": ("트럭: 시동", .75, (("1 끼리리릭 부릉", "보통 빠르기", start(.95, eng_2)), ("2 느리게 걸림", "낡은 트럭", start(.72, eng_2)))),
 "TruckDoor": ("트럭: 타고 내릴 때 문", .8, (("1 탁", "승용차 문에 가까움", door_1), ("2 텅", "크고 무거운 문", door_2))),
 "CargoDoor": ("트럭: 짐칸 문과 경사판", .75, (("1 철컥 쾅", "쇠문", cargo_1), ("2 위잉 쿵", "모터로 움직이는 문", cargo_2))),
 "RainLoop": ("비: 내리는 소리 (이어서 반복)", .5, (("1 잔잔한 비", "", rain("1_rain", 4, 6000)), ("2 세찬 비", "", rain("2_rain", 6, 6500)), ("3 무겁게 쏟아짐", "두 비를 겹치고 낮춤", rain_3))),
 "Thunder": ("비: 구름이 몰려올 때 천둥", .8, (("1 우르릉", "멀리서 구름", thunder(23.7, 27.2, .85, 900, .5)), ("2 콰광 우르릉", "가까이서 침", thunder(21.9, 26.0, .95, 2500, .01))))}
# ---- rain, second round. 진우: the first sounded "like a TV with no signal": even hiss, no drops. Recordings with drops now, hiss held down.
def follow(x, w): k = n_of(w) | 1; c = np.cumsum(np.pad(np.pad(x, k // 2, "reflect") ** 2, (1, 0))); return np.sqrt(np.maximum(c[k:] - c[:-k], 0) / k) + 1e-5
def drops_up(x, p=1.2, cap=6): return x * np.clip(follow(x, .004) / follow(x, .25), .15, cap) ** p        # what stands out stands out more
def notch(x, *fs):
    X = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR)
    for lo, hi in fs: X[(f > lo) & (f < hi)] *= .15
    return np.fft.irfft(X, len(x))
def single(n, count, lo=300):   # the clearest single drops of a recording
    x = hp(rec(n), lo); e = follow(x, .004) / follow(x, .3); out = []
    while len(out) < count:
        i = int(e.argmax()); e[max(0, i - n_of(.12)):i + n_of(.12)] = 0
        if n_of(.02) < i < len(x) - n_of(.15): d = x[i - n_of(.006):i + n_of(.1)] * decay(.106, .028, .003)[:n_of(.106)]; out.append(d / np.abs(d).max())
    return out
def patter(sec, per_sec, seed, takes, k=(.6, 1.25), top=5000):   # wrapped round the end, so it loops
    q = rng(seed); y = np.zeros(n_of(sec))
    for _ in range(int(sec * per_sec)):
        d = pitch(takes[q.integers(len(takes))], q.uniform(*k)) * min(q.lognormal(-1.3, .8), 1.2); i = q.integers(len(y)); np.add.at(y, (i + np.arange(len(d))) % len(y), d)
    return lp(y, top)
RS = 8.0
def takes(): return single("rain_window", 40) + single("rain_gutter", 60) + single("drip_basement", 14)
def rain_a(): return loop(lp(drops_up(rec("rain_window"), .9), 4500), RS, 1.0)
def rain_b(): return .30 * norm(loop(lp(drops_up(rec("rain_window"), .5), 2200), RS, 1.0)) + norm(patter(RS, 45, "ra", takes()))
def rain_c(): return .55 * norm(loop(lp(drops_up(rec("rain_window"), .8), 3000), RS, 1.0)) + .8 * norm(patter(RS, 120, "rb", takes(), (.45, .95), 3500)) + .25 * norm(loop(lp(rec("rain_melaa")[n_of(8):], 900), RS, 1.0))
GROUPS["RainLoop2"] = ("비: 내리는 소리 (이어서 반복)", .6, (("1 창가에 듣는 비", "녹음에 가까움, 물방울을 또렷하게", rain_a), ("2 후두둑", "굵은 물방울이 하나하나 들림", rain_b), ("3 쏟아지는 소나기", "물방울이 많고 낮고 묵직함", rain_c), ("지난번 1번", "비교용", rain("1_rain", 4, 6000))))
LOOPS = {"RainLoop2", "MowerLoop", "FenceBuzz", "TruckEngine", "RainLoop"}
def wav(x):
    b = io.BytesIO()
    with wave.open(b, "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    return b.getvalue()
def done(name, fn, peak):
    x = fn(); x = x - x.mean(); x = x / np.abs(x).max() * peak
    if name in LOOPS: k = n_of(.02); x[-k:] += np.linspace(0, 1, k) * (2 * x[0] - x[1] - x[-1]); return x   # the last step to the first sample is as small as any other
    return finish(x, peak, .02)
# ---- confirmed by 진우 (12-23): python make_hazards.py <recordings> <out_dir> <page.html> game  writes sounds/SW_*.wav
CHOSEN = {"DogBark": 2, "DogGrowl": 2, "DogBite": 2, "MowerLoop": 2, "MowerHit": 2, "FenceBuzz": 1, "FenceShock": 1, "FloorCreak": 2, "FloorFall": 1, "TruckEngine": 1, "TruckDoor": 1, "CargoDoor": 2, "RainLoop2": 3}   # no thunder and no engine start, he said
if "game" in sys.argv[4:]:
    for n, i in CHOSEN.items(): open(os.path.join(HERE, "sounds", f"SW_{n.rstrip('2')}.wav"), "wb").write(wav(done(n, GROUPS[n][2][i - 1][2], GROUPS[n][1])))
    sys.exit()
if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    only = sys.argv[4].split(",") if len(sys.argv) > 4 else GROUPS
    again = []; html = ['<!DOCTYPE html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>효과음 2차 시안</title><style>:root{color-scheme:light dark}body{font:16px/1.5 "Malgun Gothic",sans-serif;max-width:720px;margin:24px auto;padding:0 16px}h1{font-size:22px}h2{font-size:18px;margin:28px 0 4px}p{opacity:.75}.r{display:flex;flex-wrap:wrap;gap:4px 12px;align-items:center;padding:8px 0;border-top:1px solid #8884}.r div{flex:1 1 200px}.r small{opacity:.7;display:block}audio{flex:1 1 280px;height:36px}</style><h1>비 소리 다시</h1><p>물방울이 들리는 녹음으로 다시 만들었습니다. 비는 게임에 아직 넣지 않았습니다. "이어서 반복"이라고 적힌 것은 게임에서 끊기지 않고 계속 나는 소리입니다.</p>']
    for name in only:
        title, peak, rows = GROUPS[name]; html.append(f"<h2>{title}</h2>"); again.append(name)
        for i, (label, note, fn) in enumerate(rows, 1):
            x = done(name, fn, peak); d = wav(x); open(os.path.join(OUT, f"H_{name}_{i}.wav"), "wb").write(d)
            html.append(f'<div class="r"><div><label><input type="radio" name="{name}" value="{label}" data-t="{title.split(" (")[0]}"> <b>{label}</b></label><small>{note}</small></div><audio controls {"loop " if name in LOOPS else ""}src="data:audio/wav;base64,{base64.b64encode(d).decode()}"></audio></div>')
            X = np.abs(np.fft.rfft(x)) ** 2; f = np.fft.rfftfreq(len(x), 1 / SR); T = X.sum(); seam = abs(x[0] - x[-1]) / np.abs(np.diff(x)).max()
            print(f"{name}_{i} {len(x)/SR:.2f}s rms {np.sqrt((x**2).mean()):.3f} <250 {100*X[f<250].sum()/T:.0f} 250-1k {100*X[(f>=250)&(f<1000)].sum()/T:.0f} 1-4k {100*X[(f>=1000)&(f<4000)].sum()/T:.0f} >4k {100*X[f>=4000].sum()/T:.0f}" + (f" seam {seam:.2f}" if name in LOOPS else ""))
    open(PAGE, "w", encoding="utf-8").write("\n".join(html) + "".join(f'<!--{n}-->' for n in again) + """<h2>고른 것</h2><p>마음에 드는 것을 고르면 아래에 적힙니다. 복사해서 대화창에 붙여 주세요. 마음에 드는 것이 없으면 고르지 않고 두셔도 됩니다.</p><textarea id="o" rows="16" style="width:100%;box-sizing:border-box;font:inherit" readonly></textarea><button id="c" style="font:inherit;padding:8px 16px;margin:8px 0 40px">복사</button><script>const G=[...new Set([...document.querySelectorAll('input')].map(i=>i.name))],O=document.getElementById('o');function u(){O.value=G.map(g=>{const s=document.querySelector(`input[name="${g}"]:checked`),a=document.querySelector(`input[name="${g}"]`);return a.dataset.t+' → '+(s?s.value:'다시')}).join('\\n')}document.addEventListener('change',u);u();document.getElementById('c').onclick=()=>{O.select();document.execCommand('copy')}</script>""" + "<script>document.addEventListener('play',e=>document.querySelectorAll('audio').forEach(a=>a!==e.target&&a.pause()),true)</script></html>")
