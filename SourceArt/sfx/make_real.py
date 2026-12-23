"""Glass and soda sounds cut and layered from real CC0 recordings (진우 12-23: the synthesised ones sounded fake, harsh and out of place).
Run with Blender's python: python make_real.py <samples folder> <out_dir> <page.html>
Samples: glass_breaking.wav (OpenGameArt "glass break"), ice/*.wav (OpenGameArt "ice breaking/shattering", ogg turned into wav), soda pack (muted.io/soda).
"""
import base64, glob, io, os, struct, sys, wave
import numpy as np
SAMPLES, OUT, PAGE = sys.argv[1:4]
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "make_sfx.py"), encoding="utf-8").read().split("\nSOUNDS = {}")[0]
keep = sys.argv; sys.argv = ["", OUT, PAGE]; exec(src); sys.argv = keep   # its helpers: mix, finish, heavy, sweep, decay ...

def read(f):   # 16/24/32 bit wav to mono 44.1 kHz
    b = open(f, "rb").read(); i = 12
    while i < len(b) - 8:
        k = b[i:i + 4]; n = struct.unpack("<I", b[i + 4:i + 8])[0]; d = b[i + 8:i + 8 + n]
        if k == b"fmt ": _, ch, s, _, _, bits = struct.unpack("<HHIIHH", d[:16])
        if k == b"data": break
        i += 8 + n + (n & 1)
    if bits == 24: a = np.frombuffer(d[:len(d) // 3 * 3], np.uint8).reshape(-1, 3).astype(np.int32); x = ((a[:, 0] << 8 | a[:, 1] << 16 | a[:, 2] << 24) >> 8) / 8388608
    else: x = np.frombuffer(d[:len(d) // 2 * 2], "<i2") / 32768
    x = x[:len(x) // ch * ch].reshape(-1, ch).mean(1).astype(float)
    return x if s == SR else pitch(x, s / SR)
def pitch(x, k):   # k > 1: higher and shorter. Band-limited when going up
    m = int(len(x) / k); X = np.fft.rfft(x); q = min(m // 2 + 1, len(X)); Y = np.zeros(m // 2 + 1, complex); Y[:q] = X[:q]; return np.fft.irfft(Y, m) * m / len(x)
def soda(n): return read(glob.glob(os.path.join(SAMPLES, f"soda*/**/{n}-soda-*.wav"), recursive=True)[0])
def ice(n): return read(os.path.join(SAMPLES, "ice", f"LedasLuzta{n}.wav"))
def cut(x, a, b, fin=.002, fout=.03):
    y = x[n_of(a):n_of(b)].copy(); i, o = n_of(fin), n_of(fout); y[:i] *= np.linspace(0, 1, i); y[-o:] *= np.linspace(1, 0, o) ** 1.5; return y / np.abs(y).max()
def lp(x, fc): return lowpass(np.pad(x, (0, 3000)), fc)[:len(x)]
def hp(x, fc): return x - lp(x, fc)
def norm(x): return x / np.abs(x).max()
def boxed(x, fc=2400):   # heard through cardboard: dull, with the box's own hollow note
    y = lp(x, fc); h = modes(.09, ((190, .02, 1), (320, .014, .7), (510, .009, .4))); return norm(norm(y) + .45 * norm(conv(y, h))[:len(y)])
def swell(x, a=.25, p=1.2): return x * (a + (1 - a) * (np.arange(len(x)) / len(x)) ** p)
def tail(x, tau, att=.03): return x * decay(len(x) / SR, tau, att)[:len(x)]

glass = read(os.path.join(SAMPLES, "glass_breaking.wav")); R = lambda s: rng(s)
def low(): return heavy(R("Box_Drop"))
tss = cut(soda("007"), .625, .86, .001, .08); slam = cut(soda("087"), .07, .75, .001, .3); can = cut(soda("071"), .045, .29, .001, .1)
pour = soda("095"); splash = cut(pour, .72, 1.25, .01, .2)
def even(x, w=.02):   # same loudness all through, so a stray tick does not decide the level
    k = n_of(w); x = np.pad(x, (k, k), 'reflect'); e = np.sqrt(np.convolve(x ** 2, np.ones(k) / k, 'same')) + 1e-4; return (x / e * .25)[k:-k]
foam = lp(even(hp(cut(soda("094"), 4.0, 5.9, .02, .5), 900)), 5500)   # soda foaming, steady
burst = lp(even(hp(tss, 900), .05) * np.exp(-np.arange(len(tss)) / SR / .12), 6500)   # the can's own hiss
def warn_1(): return mix(.75, (0, lp(pitch(cut(ice("4"), .05, .55), .8), 4500)), (.0, .25 * boxed(pitch(cut(ice("4"), .05, .3), .5))))
def warn_2(): return mix(.8, (0, lp(pitch(cut(ice("5"), .385, .62), .6), 3800)), (0, .35 * boxed(pitch(cut(ice("5"), .385, .6), .45))))
def warn_3(): return mix(.6, (0, boxed(pitch(cut(glass, .035, .17, .001, .06), .7), 2600)), (.16, .8 * boxed(pitch(cut(glass, .13, .3, .001, .1), .7), 2600)))
def break_1(): return mix(1.4, (0, lp(cut(glass, .035, 1.25, .001, .3), 6000)), (0, .3 * low()))
def break_2(): return mix(1.3, (0, boxed(cut(glass, .035, 1.15, .001, .3), 2500)), (0, .45 * low()))
def break_3(): return mix(1.7, (0, lp(pitch(cut(glass, .035, 1.2, .001, .3), .72), 5000)), (.01, .45 * lp(pitch(cut(ice("33"), .06, .9, .001, .3), .55), 3500)), (0, .5 * heavy(R("Box_Drop"), .85, 1.35, 700, 0, 1.0)))
def liquid(x, top): y = hp(x, 230); return norm(norm(lp(y, top)) + .8 * norm(hp(lp(x, top * 1.4), 1200)) + .25 * norm(lp(x, 230)))   # the recordings are mostly rumble: keep the gurgle and the bubbles
def fizz_1(): return swell(mix(1.6, (0, liquid(cut(soda("074"), .12, 1.72, .05, .15), 3500)), (.25, .5 * lp(cut(soda("011"), .17, .8, .02, .1), 1500))), .35)
def fizz_2(): return swell(mix(1.6, (0, liquid(cut(soda("094"), .1, 1.7, .05, .15), 4500)), (0, .4 * liquid(cut(soda("033"), .5, 2.1, .05, .15), 4000))), .2)
def fizz_3(): return swell(mix(1.6, (0, .9 * liquid(cut(soda("012"), .17, 1.35, .01, .15), 2600)), (0, .4 * liquid(cut(soda("033"), .5, 2.1, .05, .15), 4000))), .4)
def boom_1(): return mix(2.0, (0, np.tanh(1.5 * mix(.5, (0, norm(lp(pitch(tss, .7), 5000))), (0, .9 * sweep(.4, 170, 60, .04) * decay(.4, .08, .001))))), (0, .5 * lp(can, 4000)), (.004, 1.3 * burst), (.03, 1.2 * tail(foam, .5)))
def boom_2():
    y = mix(2.1, (0, norm(lp(pitch(slam, .55), 3000))), (0, 1.0 * sweep(.8, 140, 42, .06) * decay(.8, .17, .002)), (.005, .7 * lp(pitch(tss, .55), 4000)))
    return np.tanh(1.8 * norm(y)) + mix(2.1, (.1, .45 * lp(splash, 3500)), (.45, .3 * lp(cut(pour, .1, .7, .02, .3), 3000)), (.01, .9 * burst), (.06, .8 * lp(tail(foam, .55), 3800)))
def boom_3(): return mix(2.0, (0, norm(lp(can, 4500))), (.02, .9 * lp(tss, 6000)), (.03, .7 * low()), (.12, .5 * lp(cut(soda("015"), .28, .62, .005, .15), 3000)), (.02, 1.1 * burst), (.05, 1.0 * tail(foam, .4)))
def loud(f): return lambda: np.tanh(3 * norm(f()))   # one stray peak must not make a blast quiet
SECOND_GROUPS = {"GlassWarn": ("유리 금 가는 소리", .5, (("1 쩌적", "얼음 갈라지는 녹음을 낮춤", warn_1), ("2 와지직", "금이 여러 갈래로 가는 느낌", warn_2), ("3 상자 속 짤그랑", "유리 녹음을 상자 안처럼 둔하게", warn_3))),
          "GlassBreak": ("유리 깨짐", .85, (("1 와장창", "유리 녹음 + 상자의 묵직한 쿵", break_1), ("2 상자 속에서 와장창", "상자 안에서 깨져서 둔함", break_2), ("3 크고 두꺼운 유리", "더 낮고 길게", break_3), ("녹음 원본", "비교용, 손대지 않은 것", lambda: glass.copy()))),
          "SodaWarn": ("탄산 경고", .5, (("1 출렁출렁", "액체가 흔들리는 녹음", fizz_1), ("2 따르는 거품", "탄산을 붓는 녹음, 거품이 차오름", fizz_2), ("3 꿀렁꿀렁", "큰 꿀렁거림 + 잔 거품", fizz_3))),
          "SodaBoom": ("탄산 폭발", .95, (("1 캔 따는 소리로 펑", "캔 따는 '칙'을 크게 키우고 거품이 남음", loud(boom_1)), ("2 묵직하게 펑", "낮게 터지고 액체가 쏟아짐", loud(boom_2)), ("3 캔이 터짐", "캔이 찌그러지며 터짐", loud(boom_3))))}
# ---- third round, from what 진우 said (12-23) -----------------------------------------------------------------
# "유리끼리 부딪치는 느낌": the small pieces at the end of the recording knock on each other; each knock also rings a bottle.
KNOCK = [cut(glass, a, b, .001, .04) for a, b in ((.375, .46), (.575, .66), (.665, .76), (.135, .2))]
def clink(i, k=1.0, f=2150, ring=1.0):
    h = pitch(KNOCK[i % 4], k); n = .4 * ring; r = R(f"clink{i}"); f *= k
    b = modes(n, [(f * m * r.uniform(.99, 1.01), ring * d, a) for m, d, a in ((1, .085, 1), (1.62, .055, .55), (2.31, .035, .4), (3.4, .018, .2))]) * np.linspace(1, 0, n_of(n))
    w = conv(hp(h, 900)[:n_of(.03)], b)[:len(b)]; y = .8 * norm(w) + np.pad(.5 * h, (0, max(0, len(w) - len(h))))[:len(w)]; return lp(norm(y), 7000)
def knock_1(): return mix(.75, (0, .75 * clink(0)), (.085, .45 * clink(1, 1.12)), (.24, 1.0 * clink(2, .94)), (.31, .3 * clink(3, 1.2)))      # 짤랑 짤랑
def knock_2(): return mix(.95, (0, 1.0 * clink(2, .66, ring=1.5)), (.19, .7 * clink(0, .74, ring=1.4)), (.27, .3 * clink(1, .8)))               # bottles: lower, rounder
def knock_3(): return mix(.8, (0, boxed(mix(.8, (0, .8 * clink(0, .8)), (.09, .5 * clink(1, .92)), (.25, 1.0 * clink(2, .75)), (.33, .35 * clink(3, .95))), 3600)))
# "첫 소리만 좀 줄여봐": break_1 with only its first moment turned down
def calm(first, thump, hold=.075, back=.05):
    def f():
        g = lp(cut(glass, .035, 1.25, .001, .3), 6000); k = np.interp(np.arange(len(g)) / SR, (0, hold, hold + back), (first, first, 1)); return mix(1.4, (0, g * k), (0, thump * low()))
    return f
# "치이이익 소리만": the can's own hiss, made longer by laying short pieces of it over each other
def stretch(x, sec, seed, g=.06):
    r = R(seed); y = np.zeros(n_of(sec + g)); w = np.hanning(n_of(g)); at = 0
    while at < sec: a = r.integers(0, len(x) - n_of(g)); s = x[a:a + n_of(g)] * w; i = n_of(at); y[i:i + len(s)] += s; at += g / 4
    return y[n_of(g / 2):n_of(g / 2) + n_of(sec)]
def shaped(x, pts): n = len(x) / SR; return x * np.interp(np.arange(len(x)) / SR, [a * n for a, _ in pts], [v for _, v in pts])
def clean(x, sec=.1):   # the stretch of the recording with no tick in it (lowest peak against its loudness)
    n = n_of(sec); c = [(np.abs(x[i:i + n]).max() / np.sqrt((x[i:i + n] ** 2).mean()), i) for i in range(0, len(x) - n, 100)]; i = min(c)[1]; return x[i:i + n]
canhiss = clean(even(hp(cut(soda("007"), .63, .86, .001, .01), 1500), .012))
def hiss_1(): return lp(shaped(stretch(canhiss, 1.5, "h1"), ((0, 0), (.04, .55), (.7, 1), (.85, .9), (1, 0))), 6500)       # a steady leak that grows
def hiss_2(): return mix(1.5, (0, lp(shaped(stretch(canhiss, 1.4, "h2"), ((0, 0), (.015, 1), (.12, .6), (.5, .35), (1, 0))), 6000)))   # let out at once, then dying away
def hiss_3(): return lp(shaped(hp(stretch(even(hp(foam, 800)), 1.6, "h3", .09), 700), ((0, 0), (.1, .4), (.8, 1), (1, 0))), 5000)      # softer and lower, foaming
# "1이랑 2 좀 섞어봐"
def both(a, b): return lambda: mix(2.1, (0, a * norm(np.tanh(3 * norm(boom_1())))), (0, b * norm(np.tanh(3 * norm(boom_2())))))
GROUPS = {"GlassWarn": ("유리 경고: 유리끼리 부딪침", .5, (("1 짤랑짤랑", "작은 유리들이 가볍게 부딪침", knock_1), ("2 유리병 달그랑", "더 크고 낮은 병끼리 부딪침", knock_2), ("3 상자 속에서 달그락", "상자 안이라 조금 둔함", knock_3))),
          "GlassBreak": ("유리 깨짐: 1번에서 첫 소리 줄이기", .85, (("1 조금 줄임", "첫 소리를 절반으로", calm(.5, .16)), ("2 많이 줄임", "첫 소리를 4분의 1로", calm(.25, .08)), ("3 쿵만 뺌", "유리 소리는 그대로, 같이 깔린 쿵만 없앰", calm(1, 0)), ("줄이기 전 1번", "비교용", break_1))),
          "SodaWarn": ("탄산 경고: 치이이익만", .5, (("1 치이이익 점점 크게", "김이 새면서 커짐", hiss_1), ("2 치익 하고 잦아듦", "처음에 세게 새고 줄어듦", hiss_2), ("3 부드러운 치이이", "덜 날카롭고 거품이 섞임", hiss_3))),
          "SodaBoom": ("탄산 폭발: 1번 + 2번", .95, (("1 반반", "", both(1, 1)), ("2 1번을 더", "캔 따는 '칙'과 거품이 더 큼", both(1, .5)), ("3 2번을 더", "묵직하게 터지는 쪽이 더 큼", both(.5, 1))))}
# ---- glass warning, fourth round: "악기 연주하는 느낌" came from the ringing added by code. Only recordings now, irregular and dry.
def bits(k, *at): return [(a, v * lp(pitch(KNOCK[n % 4], k * q), 7000)) for a, v, n, q in at]
def rub_1(): return lp(pitch(cut(glass, .36, .93, .004, .12), .88), 6500)                                         # the pieces of the recording itself, settling against each other
def rub_2(): return mix(.55, *bits(.8, (0, .8, 1, 1), (.035, .5, 3, 1.1), (.15, 1, 2, .92), (.172, .6, 0, 1.05), (.235, .35, 1, 1.2)))   # two dry knocks
def rub_3(): return mix(.7, (0, .9 * lp(pitch(cut(ice(""), .0, .33, .002, .08), .62), 6000)), *bits(.75, (.02, .6, 2, 1), (.2, .8, 0, .9), (.235, .45, 1, 1.05)))        # ice cubes in a glass
def rub_4(): return mix(.75, (0, boxed(mix(.75, *bits(.62, (0, .9, 2, 1), (.05, .5, 0, 1.1), (.21, 1, 1, .9), (.25, .6, 3, 1), (.33, .3, 2, 1.2))), 3800)))    # thick glass in the box
THIRD_GROUPS = GROUPS
GROUPS = {"GlassWarn": ("유리 경고: 악기 느낌 빼기", .5, (("1 짤그락", "깨진 유리 조각끼리 닿는 녹음 그대로", rub_1), ("2 툭 짤각", "유리가 두 번 짧게 부딪침, 울림 없음", rub_2), ("3 유리컵 속 얼음", "얼음과 유리가 부딪치는 느낌", rub_3), ("4 상자 속 두꺼운 유리", "낮고 둔하게 달각달각", rub_4)))}
# "1번 조금만 더 높은 소리로 되나?": rub_1 raised, with less of the low rustle under it
def higher(k, floor): return lambda: hp(lp(pitch(cut(glass, .36, .93, .004, .12), k), 8000), floor)
FOURTH_GROUPS = GROUPS
GROUPS = {"GlassWarn": ("유리 경고: 1번을 더 높게", .5, (("1 조금 높게", "반음 3개쯤 위", higher(1.05, 300)), ("2 더 높게", "반음 5~6개 위", higher(1.22, 450)), ("3 많이 높게", "반음 8개쯤 위", higher(1.4, 600)), ("높이기 전 1번", "비교용", rub_1)))}
# ---- confirmed by 진우 (12-23): python make_real.py <samples> <out_dir> <page.html> game  writes sounds/SW_*.wav -----
CHOSEN = {"GlassWarn": (higher(1.05, 300), .5), "GlassBreak": (calm(.5, .16), .85), "SodaWarn": (hiss_2, .5), "SodaBoom": (both(1, .5), .95)}
if "game" in sys.argv[4:]:
    for n, (f, peak) in CHOSEN.items():
        with wave.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds", f"SW_{n}.wav"), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(finish(f(), peak, .02), -1, 1) * 32767).astype("<i2").tobytes())
    sys.exit()
html = ['<!DOCTYPE html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>유리 경고 시안 5차</title><style>:root{color-scheme:light dark}body{font:16px/1.5 "Malgun Gothic",sans-serif;max-width:720px;margin:24px auto;padding:0 16px}h1{font-size:22px}h2{font-size:18px;margin:28px 0 4px}p{opacity:.75}.r{display:flex;flex-wrap:wrap;gap:4px 12px;align-items:center;padding:8px 0;border-top:1px solid #8884}.r div{flex:1 1 200px}.r small{opacity:.7;display:block}audio{flex:1 1 280px;height:36px}</style><h1>유리 경고 시안 5차</h1><p>말씀하신 대로 고쳤습니다. 게임에는 아직 넣지 않았습니다.</p>']
for name, (title, peak, rows) in GROUPS.items():
    html.append(f"<h2>{title}</h2>")
    for i, (label, note, fn) in enumerate(rows, 1):
        x = finish(fn(), peak, .02); b = io.BytesIO()
        with wave.open(b, "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
        open(os.path.join(OUT, f"R_{name}_{i}.wav"), "wb").write(b.getvalue())
        html.append(f'<div class="r"><div><b>{label}</b><small>{note}</small></div><audio controls src="data:audio/wav;base64,{base64.b64encode(b.getvalue()).decode()}"></audio></div>')
        X = np.abs(np.fft.rfft(x)) ** 2; f = np.fft.rfftfreq(len(x), 1 / SR); T = X.sum(); w = n_of(.01); e = np.array([np.sqrt((x[k:k + w] ** 2).mean()) for k in range(0, len(x) - w, w)])
        print(f"{name}_{i} {len(x)/SR:.2f}s rms {np.sqrt((x**2).mean()):.3f} loudest 10ms {e.max():.2f} at {e.argmax()/100:.2f}s  <250 {100*X[f<250].sum()/T:.0f}%  250-1k {100*X[(f>=250)&(f<1000)].sum()/T:.0f}%  1-4k {100*X[(f>=1000)&(f<4000)].sum()/T:.0f}%  >4k {100*X[f>=4000].sum()/T:.0f}%")
open(PAGE, "w", encoding="utf-8").write("\n".join(html) + "<script>document.addEventListener('play',e=>document.querySelectorAll('audio').forEach(a=>a!==e.target&&a.pause()),true)</script></html>")
