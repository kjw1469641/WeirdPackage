"""What a documents, flowers or toy package sounds like when a blow breaks it, cut and layered from CC0 recordings (list in Docs/ThirdPartyCredits.md).
Run with Blender's python: python make_breaks.py <hazard wavs> <out_dir> <page.html> <footstep wavs> <Kenney RPG wavs> <cardboard wavs> [game]
Cardboard wavs: drop.wav (Freesound 327992) and boxes.wav (215476), made mono 44.1 kHz with ffmpeg.
Round 2 (2026-12-31): one box sound for every kind, its content only a little on top. Round 1 had no real cardboard; 진우 rejected it.
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); STEPS, RPG, CARD = sys.argv[4:7]; GAME = "game" in sys.argv[7:]
keep = sys.argv; sys.argv = keep[:4]
exec(open(os.path.join(HERE, "make_hazards.py"), encoding="utf-8").read().split("\n# ---- dog:")[0].split('"""', 2)[2].replace("os.path.dirname(os.path.abspath(__file__))", "HERE"))   # helpers
sys.argv = keep
def st(n): return norm(read(os.path.join(STEPS, n + ".wav")))
DROP, BOXES = (read(os.path.join(CARD, n + ".wav")) for n in ("drop", "boxes"))
def rp(n): return norm(read(os.path.join(RPG, n + ".wav")))
def soft(n, k, top, f=rec): return norm(lp(pitch(norm(f(n)), k), top))
def flick(k, top=5200): return soft("bookFlip1", k, top, rp)[n_of(.42 / k):]                       # the pages running past, without the silence before

# ---- the box itself: one blow that gives way, no bouncing (진우 2026-12-23: no "통통", heavy)
def card(x, k, g=1.6, top=7000): x = hp(pitch(x, k), 60); return norm(lp(norm(x) + g * hp(norm(x), 700), top))      # the recordings are mostly below 250 Hz: small speakers need the paper too
def fall(sec, hold, tau): t = t_of(sec); return np.where(t < hold, 1, np.exp(-(t - hold) / tau))                     # full while it gives way, then gone
def shaped(x, hold, tau): return x * fall(len(x) / SR + .001, hold, tau)[:len(x)]
def now(x, k=.3): i = max(int(np.argmax(np.abs(x) > k * np.abs(x).max())) - n_of(.003), 0); y = x[i:].copy(); y[:n_of(.002)] *= np.linspace(0, 1, n_of(.002)); return y       # starts with the blow
def glue(x, w=.07, a=.55): return norm((1 - a) * norm(x) + a * norm(even_level(x, w)))                               # separate knocks become one long give
def box_1(): return mix(1.0, (0, shaped(glue(now(card(cut(DROP, 39.955, 40.75, .002, .2), .88))), .26, .12)), (.03, .45 * shaped(card(cut(BOXES, 2.70, 3.25, .004, .2), .9, 2.5), .2, .15)))
def box_2(): return mix(1.1, (0, shaped(now(card(cut(DROP, 17.325, 17.75, .002, .15), .72, 2.4, 5500)), .16, .12)), (0, .3 * thump(120, 48, .08)), (.05, .75 * shaped(card(even_level(cut(DROP, 30.36, 31.0, .02, .2), .06), .8, 4, 5500), .3, .16)))
def box_3(): return mix(1.1, (0, .9 * shaped(now(card(cut(DROP, 8.055, 8.3, .002, .1), .8)), .1, .08)), (.1, shaped(glue(now(card(cut(DROP, 8.375, 9.0, .003, .2), .85))), .32, .13)), (.12, .55 * shaped(card(even_level(cut(DROP, 21.98, 22.65, .05, .1), .04), 1.0, 3), .5, .08)))
BOX = box_1            # the one under the content

# ---- a little of what is inside
def paper_1(): return mix(1.3, (0, BOX()), (.14, .5 * flick(.75)), (.33, .3 * flick(.9)))
def paper_2(): return mix(1.4, (0, BOX()), *[(a, .62 * x) for a, x in ((.2, .75 * soft("bookFlip2", .8, 4500, rp)), (.42, .55 * soft("bookFlip3", .75, 4200, rp)), (.66, .35 * soft("bookFlip2", .65, 3800, rp)))])
def pot_1(): return mix(1.3, (0, BOX()), (.1, 1.0 * norm(hp(soft("bfh1_rock_breaking_01", .72, 4200), 250))))
def pot_2(): return mix(1.4, (0, BOX()), (.1, .8 * norm(hp(soft("bfh1_rock_breaking_01", .66, 3600), 250))), (.2, .4 * soft("leaves01", .9, 5000, st)), (.42, .28 * soft("leaves02", .8, 4500, st)))
PL = rec("ws_hammering_on_plastic")
def knock(a, k=1.0, top=3000): i = int(np.abs(PL[n_of(a):n_of(a + .5)]).argmax()) + n_of(a); return norm(lp(pitch(cut(PL, i / SR - .01, i / SR + .16, .002, .08), k), top))
def toy_1(): return mix(1.2, (0, BOX()), (.09, 1.7 * norm(hp(knock(.2, 1.1, 5500), 400))), (.34, .55 * norm(hp(knock(1.05, 1.5, 5500), 400))))
def toy_2(): x = cut(rp("creak1"), .18, .3, .01, .04); return mix(1.3, (0, BOX()), (.09, 1.4 * norm(hp(knock(.2, 1.1, 5500), 400))), *[(a, v * norm(lp(pitch(x, k), 3600))) for a, v, k in ((.34, .28, .8), (.52, .2, .6))])

GROUPS = {
 "Box": ("1. 상자 소리 (모든 종류가 함께 씀)", .6, (("1 콰직", "한 번에 확 찌그러짐", box_1), ("2 퍽 부스럭", "가장 묵직함. 낮게 부딪히고 종이가 구겨짐", box_2), ("3 쿵 우지끈", "부딪힌 다음 무너지며 뜯어짐. 가장 김", box_3))),
 "PaperBreak": ("2. 서류: 상자 1번 + 책장", .6, (("1 파라락 한 번", "책장이 한 번 넘어감", paper_1), ("2 몇 장 팔랑", "낱장이 띄엄띄엄 떨어짐", paper_2))),
 "FlowerBreak": ("3. 꽃: 상자 1번 + 화분", .6, (("1 화분만", "상자 속에서 화분이 둔하게 깨짐", pot_1), ("2 화분과 잎", "깨진 뒤 잎이 바스락", pot_2))),
 "ToyBreak": ("4. 인형: 상자 1번 + 플라스틱", .6, (("1 달그락", "플라스틱이 부러지고 조각 하나가 구름", toy_1), ("2 달그락 삐익", "소리 내는 장치가 늘어짐", toy_2)))}
LOOPS = set(); CHOSEN = {"PaperBreak": 1, "FlowerBreak": 1, "ToyBreak": 1}   # 진우 2026-12-31, on box 1
def wav(x):
    b = io.BytesIO()
    with wave.open(b, "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    return b.getvalue()
def done(fn, peak): x = np.tanh(1.5 * norm(fn() - 0)); return finish(x / np.abs(x).max() * peak, peak, .02)
if GAME:
    for n, i in CHOSEN.items(): open(os.path.join(HERE, "sounds", f"SW_{n}.wav"), "wb").write(wav(done(GROUPS[n][2][i - 1][2], GROUPS[n][1])))
    sys.exit()
os.makedirs(OUT, exist_ok=True)
html = ['<!DOCTYPE html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>깨지는 소리 시안 2</title><style>:root{color-scheme:light dark}body{font:16px/1.5 "Malgun Gothic",sans-serif;max-width:720px;margin:24px auto;padding:0 16px}h1{font-size:22px}h2{font-size:18px;margin:28px 0 4px}.r{display:flex;flex-wrap:wrap;gap:4px 16px;align-items:center;justify-content:space-between;padding:8px 0;border-top:1px solid #8884}small{display:block;opacity:.7}</style><h1>깨지는 소리 시안 2</h1><p>받아 주신 진짜 종이 상자 녹음으로 만들었습니다. 먼저 상자 소리를 하나 고르고, 그다음 종류마다 내용물을 고르면 됩니다. 2~4번은 모두 상자 1번 위에 얹었고, 다른 상자를 고르면 그 상자로 바꿔 얹습니다. 맨 아래는 견주어 들을 유리 소리입니다.</p>']
def row(label, note, d): html.append(f'<div class="r"><div><b>{label}</b><small>{note}</small></div><audio controls src="data:audio/wav;base64,{base64.b64encode(d).decode()}"></audio></div>')
def report(n, x):
    X = np.abs(np.fft.rfft(x)) ** 2; f = np.fft.rfftfreq(len(x), 1 / SR); T = X.sum(); w = n_of(.03); e = np.array([np.sqrt((x[i:i + w] ** 2).mean()) for i in range(0, len(x) - w, w)])
    print(f"{n:14s} {len(x)/SR:.2f}s rms {np.sqrt((x**2).mean()):.3f} max30ms {e.max():.2f} | <250 {100*X[f<250].sum()/T:3.0f} 250-1k {100*X[(f>=250)&(f<1000)].sum()/T:3.0f} 1-4k {100*X[(f>=1000)&(f<4000)].sum()/T:3.0f} >4k {100*X[f>=4000].sum()/T:3.0f} | " + "".join(str(min(9, int(9 * v / e.max() + .5))) for v in e))
for name, (title, peak, rows) in GROUPS.items():
    html.append(f"<h2>{title}</h2>")
    for i, (label, note, fn) in enumerate(rows, 1):
        x = done(fn, peak); d = wav(x); open(os.path.join(OUT, f"B_{name}_{i}.wav"), "wb").write(d); row(label, note, d); report(f"{name}_{i}", x)
g = os.path.join(HERE, "sounds", "SW_GlassBreak.wav"); html.append("<h2>견주기</h2>"); row("유리 깨짐", "지금 게임에 있는 소리", open(g, "rb").read()); report("GlassBreak", read(g))
open(PAGE, "w", encoding="utf-8").write("\n".join(html) + "<script>document.addEventListener('play',e=>document.querySelectorAll('audio').forEach(a=>a!==e.target&&a.pause()),true)</script></html>")
