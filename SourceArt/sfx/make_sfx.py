"""Synthesises the game's sound candidates (no samples used) and a listening page.
Run with Blender's python (it has numpy): python make_sfx.py <out_dir> <preview.html>
"""
import base64, os, sys, wave, zlib
import numpy as np

SR = 44100
OUT, PAGE = sys.argv[1], sys.argv[2]
os.makedirs(OUT, exist_ok=True)

def rng(name): return np.random.default_rng(zlib.crc32(name.encode()))
def n_of(sec): return int(sec * SR)
def t_of(sec): return np.arange(n_of(sec)) / SR

def band(r, sec, lo, hi, tilt=0.0):
    """Noise between lo and hi Hz. Periodic, so a whole buffer loops without a seam."""
    n = n_of(sec); f = np.fft.rfftfreq(n, 1 / SR); f[0] = 1e-3
    mask = 1 / (1 + (lo / f) ** 6) / (1 + (f / hi) ** 6) * (f / max(lo, 1)) ** tilt
    x = np.fft.irfft(np.fft.rfft(r.standard_normal(n)) * mask, n)
    return x / (np.abs(x).max() + 1e-9)

def decay(sec, tau, attack=0.001):
    t = t_of(sec); return np.minimum(t / attack, 1) * np.exp(-t / tau) * np.minimum((sec - t) / (sec * .25), 1)  # no click at the cut

def modes(sec, parts):
    t = t_of(sec); return sum(a * np.sin(2 * np.pi * f * t) * np.exp(-t / d) for f, d, a in parts)

def sweep(sec, f0, f1, tau):
    t = t_of(sec); f = f1 + (f0 - f1) * np.exp(-t / tau)
    return np.sin(2 * np.pi * np.cumsum(f) / SR)

def lowpass(x, fc):
    X = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / SR)
    return np.fft.irfft(X / (1 + (f / fc) ** 4), len(x))

def conv(x, h):
    n = len(x) + len(h) - 1; return np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(h, n), n)

def room(x, r, sec=1.2, tau=0.28, wet=0.35, fc=2500):
    h = lowpass(r.standard_normal(n_of(sec)) * decay(sec, tau, 0.012), fc); h /= np.sqrt((h ** 2).sum())
    w = conv(x, h); w[:len(x)] = w[:len(x)] * wet + x; w[len(x):] *= wet
    return w

def mix(sec, *parts):
    y = np.zeros(n_of(sec))
    for at, x in parts:
        i = n_of(at); m = min(len(x), len(y) - i)
        if m > 0: y[i:i + m] += x[:m]
    return y

def finish(x, peak, fade=0.01):
    x = x - x.mean(); k = n_of(fade); x[-k:] *= np.linspace(1, 0, k)
    return x / (np.abs(x).max() + 1e-9) * peak

# ---- dark corridor ------------------------------------------------------------------------------------------
LOOP = 10.0
def slow(r, cycles):
    t = t_of(LOOP); return sum(np.sin(2 * np.pi * c * t / LOOP + r.uniform(0, 6.28)) for c in cycles) / len(cycles)

def amb_hum(r):       # a dead building's hum: slightly detuned mains harmonics (whole cycles per loop)
    t = t_of(LOOP); y = 0
    for f, a in ((60, .8), (60.3, .7), (120.1, .55), (120.5, .45), (180.2, .22), (240.4, .12), (301, .05)):
        y = y + a * np.sin(2 * np.pi * f * t + r.uniform(0, 6.28))
    return y * (0.8 + 0.2 * slow(r, (1, 2))) + 0.35 * band(r, LOOP, 70, 350)
def amb_wind(r):      # air moving through a long corridor
    a, b = band(r, LOOP, 120, 420), band(r, LOOP, 420, 900)
    return a * (0.6 + 0.4 * slow(r, (1, 3))) + 0.35 * b * np.clip(0.4 + 0.6 * slow(r, (2, 3, 5)), 0, 1)
def amb_dream(r):     # soft detuned chord, a far-off music box feeling
    t = t_of(LOOP); y = 0
    for i, f in enumerate((110, 110.4, 164.8, 165.3, 207.7, 233.1, 311.1)):
        y = y + (0.8 ** i) * np.sin(2 * np.pi * round(f * LOOP) / LOOP * t + r.uniform(0, 6.28)) * (0.6 + 0.4 * slow(r, (1 + i % 3,)))
    return y + 0.5 * band(r, LOOP, 90, 300)

def creak(r, sec=1.5):
    n = n_of(sec); x = np.arange(n) / n
    rate = 16 + 45 * np.sin(np.pi * x) ** 1.5 + 5 * np.interp(x, np.linspace(0, 1, 12), r.standard_normal(12))
    ph = np.cumsum(np.maximum(rate, 8)) / SR; hits = np.flatnonzero(np.diff(np.floor(ph)) > 0)
    y = np.zeros(n); y[hits] = r.uniform(.5, 1, len(hits)) * np.sin(np.pi * hits / n)
    body = modes(.12, ((310, .02, 1), (655, .014, .8), (1080, .010, .6), (1720, .006, .35)))
    return lowpass(room(conv(y, body), r, 1.8, .45, .8), 1800)
def knock(r):
    one = modes(.3, ((95, .05, 1), (172, .035, .7), (330, .015, .4))) + .3 * band(r, .3, 200, 900) * decay(.3, .01)
    return lowpass(room(mix(1.5, (0, one), (.34, .8 * one), (.62, .9 * one)), r, 2, .35, .3), 1100)
def drip(r):
    t = t_of(.18); f = 950 + 900 * (t / .18) ** .6
    return room(np.sin(2 * np.pi * np.cumsum(f) / SR) * decay(.18, .03, .002), r, 2, .5, .8, 4000)
def groan(r):
    t = t_of(2.6); y = 0
    for f, a in ((83, 1), (131, .7), (197, .6), (311, .35), (452, .2)):
        bend = 1 + .03 * np.sin(2 * np.pi * .35 * t + 1) + .006 * np.sin(2 * np.pi * 5.1 * t)
        y = y + a * np.sin(2 * np.pi * np.cumsum(f * bend) / SR)
    return lowpass(room(y * np.sin(np.pi * t / 2.6) ** 2 * (.7 + .3 * band(r, 2.6, 4, 14)), r, 2, .6, .8), 1200)

# ---- footsteps ----------------------------------------------------------------------------------------------
def step_carpet(r):
    p = r.uniform(.9, 1.1)
    return mix(.3, (0, .9 * sweep(.2, 130 * p, 62 * p, .02) * decay(.2, .035, .003)), (0, .8 * band(r, .2, 90, 520) * decay(.2, .03, .003)),
               (.05, .22 * band(r, .2, 700, 2600) * decay(.2, .035, .02)))
def step_hard(r):
    p = r.uniform(.93, 1.07)
    hit = modes(.15, ((190 * p, .022, 1), (415 * p, .014, .7), (880 * p, .008, .5))) + .7 * band(r, .15, 1400, 5000) * decay(.15, .005)
    return room(mix(.25, (0, hit), (.055, .45 * hit)), r, .9, .2, .3, 3500)
def step_toy(r):
    s = r.uniform(.1, .13); t = t_of(s); f = r.uniform(620, 760) * (1 + .5 * np.sin(np.pi * t / s))
    ph = 2 * np.pi * np.cumsum(f) / SR
    return mix(.32, (0, step_carpet(r)), (.03, .3 * (np.sin(ph) + .4 * np.sin(2 * ph) + .2 * np.sin(3 * ph)) * np.sin(np.pi * t / s) ** 1.5))

# ---- packages: A = real cardboard, B = toy-like --------------------------------------------------------------
def crinkle(r, sec, count, lo=700, hi=5000):
    y = np.zeros(n_of(sec))
    for at in np.sort(r.beta(1.6, 2.6, count)) * (sec - .04):
        g = band(r, .03, lo, hi) * decay(.03, r.uniform(.002, .008)) * r.uniform(.2, 1); i = n_of(at); y[i:i + len(g)] += g
    return y
def pick_a(r): return .8 * crinkle(r, .34, 26) + mix(.34, (.02, .5 * band(r, .3, 300, 1800) * np.sin(np.pi * t_of(.3) / .3) ** 2))
def pick_b(r): return mix(.3, (0, sweep(.16, 260, 620, .06) * decay(.16, .05, .004)), (0, .25 * crinkle(r, .2, 10)))
def drop_a(r):
    return mix(.45, (0, sweep(.3, 170, 68, .025) * decay(.3, .06)), (0, .6 * modes(.2, ((165, .04, 1), (238, .03, .8), (390, .015, .5)))),
               (0, .7 * band(r, .2, 300, 2600) * decay(.2, .018)), (.05, .25 * crinkle(r, .2, 8)))
def drop_b(r): return mix(.4, (0, sweep(.3, 420, 130, .035) * decay(.3, .07, .002)), (0, .3 * band(r, .1, 400, 2000) * decay(.1, .01)))
def hit_a(r): return mix(.6, (0, 1.2 * drop_a(r)), (0, .9 * band(r, .3, 200, 4500) * decay(.3, .03)), (.03, .7 * crinkle(r, .4, 26)))
def hit_b(r):
    t = t_of(.45); f = 170 + 120 * np.exp(-t / .05) + 28 * np.sin(2 * np.pi * 17 * t) * np.exp(-t / .15)
    return mix(.5, (0, np.sin(2 * np.pi * np.cumsum(f) / SR) * decay(.45, .12, .002)), (0, .5 * drop_a(r)))
def glass_warn(r):
    y = np.zeros(n_of(.6))
    for at, a in ((0, .6), (.07, .4), (.19, 1), (.24, .5)):
        y += a * mix(.6, (at, modes(.25, ((r.uniform(3000, 3600), .03, .7), (r.uniform(5200, 6400), .015, .5))) + .8 * band(r, .25, 2500, 9000) * decay(.25, .003)))
    return y
def glass_break(r):
    y = mix(1.6, (0, band(r, .3, 1800, 11000) * decay(.3, .03)), (0, .6 * sweep(.15, 300, 120, .02) * decay(.15, .03)))
    for _ in range(75):
        at = min(r.exponential(.16), 1.2); f = r.uniform(1900, 8200); d = r.uniform(.015, .11)
        y += mix(1.6, (at, r.uniform(.05, .3) * np.exp(-at * 1.6) * modes(.4, ((f, d, 1), (f * 1.52, d * .6, .5), (f * 2.31, d * .4, .25)))))
    return y
def soda_warn(r):
    t = t_of(1.6); fizz = band(r, 1.6, 2800, 9000) * (.25 + .75 * (t / 1.6) ** 1.5); y = .6 * fizz
    for _ in range(26):
        at = 1.45 * r.uniform() ** .6; y += mix(1.6, (at, .35 * sweep(.06, r.uniform(500, 800), r.uniform(1100, 1700), .02) * decay(.06, .015, .003)))
    return y * np.minimum(t / .08, 1)
def soda_boom(r):
    y = mix(2.2, (0, 1.3 * sweep(.7, 190, 42, .06) * decay(.7, .16)), (0, 1.1 * band(r, .5, 90, 1600) * decay(.5, .09)),
            (0, .7 * band(r, .3, 1500, 9000) * decay(.3, .035)), (.08, .3 * band(r, 2, 2500, 9500) * decay(2, .5, .05)))
    return np.tanh(1.5 * y)
def click(r):
    one = modes(.05, ((2300, .004, 1), (3900, .003, .6), (900, .006, .5))) + .5 * band(r, .05, 1500, 7000) * decay(.05, .002)
    return mix(.12, (0, .6 * one), (.028, one))


# Second round for the box (the first two were turned down).
def contacts(r, sec, one, times):   # a box lands on an edge first, then flat, then settles
    return mix(sec, *((at, a * one(r)) for at, a in times))
def slap(r, lo, hi, tau): return band(r, .25, lo, hi) * decay(.25, tau, .0008)
def rub(r, sec, lo, hi):            # a hand sliding on paper: noise with a grainy, uneven level
    n = n_of(sec); g = np.interp(np.arange(n), np.linspace(0, n, 40), r.uniform(.2, 1, 40))
    return band(r, sec, lo, hi) * g * np.sin(np.pi * np.arange(n) / n) ** 1.3
def hollow(r):
    p = r.uniform(.95, 1.06)
    return modes(.25, ((118 * p, .045, 1), (187 * p, .035, .8), (296 * p, .02, .5), (470 * p, .012, .35))) + .8 * slap(r, 500, 3200, .010)
def dense(r):
    return 1.1 * sweep(.25, 120, 52, .03) * decay(.25, .06, .002) + .45 * slap(r, 120, 700, .022) + .12 * slap(r, 900, 2500, .008)
def rattle(r, sec, count):
    y = np.zeros(n_of(sec))
    for at in np.sort(r.beta(1.2, 2.4, count)) * (sec - .1):
        f = r.uniform(900, 2100); y += mix(sec, (at, r.uniform(.15, .6) * np.exp(-at * 3) * modes(.08, ((f, .010, 1), (f * 1.7, .006, .5)))))
    return y
def tok(r, f=330): return modes(.14, ((f, .022, 1), (f * 2.02, .012, .5), (f * 3.1, .006, .25))) + .35 * slap(r, 900, 4000, .004)[:n_of(.14)]
BOX = {
 "C": (lambda r: rub(r, .3, 900, 6000) + mix(.3, (.2, .5 * slap(r, 400, 2500, .008))),
       lambda r: contacts(r, .4, hollow, ((0, .5), (.045, .6))),
       lambda r: contacts(r, .5, hollow, ((0, 1), (.06, .55), (.15, .2))),
       lambda r: contacts(r, .7, hollow, ((0, 1.2), (.09, .7), (.21, .4), (.3, .2))) + mix(.7, (0, .7 * slap(r, 1200, 7000, .02)), (.02, .4 * rub(r, .3, 1500, 7000)))),
 "D": (lambda r: .7 * rub(r, .38, 250, 1600) + mix(.38, (.05, .35 * dense(r))),
       lambda r: contacts(r, .4, dense, ((0, .7),)),
       lambda r: contacts(r, .5, dense, ((0, 1), (.07, .35))),
       lambda r: contacts(r, .7, dense, ((0, 1.3), (.1, .5), (.2, .2))) + mix(.7, (0, .6 * slap(r, 300, 3000, .03)))),
 "E": (lambda r: .6 * rub(r, .3, 900, 5000) + .6 * rattle(r, .3, 5),
       lambda r: contacts(r, .5, hollow, ((0, .6),)) + .5 * rattle(r, .5, 5),
       lambda r: contacts(r, .6, hollow, ((0, .9), (.07, .4))) + .7 * rattle(r, .6, 9),
       lambda r: contacts(r, .9, hollow, ((0, 1.1), (.1, .5), (.22, .25))) + 1.1 * rattle(r, .9, 20) + mix(.9, (0, .5 * slap(r, 800, 5000, .02)))),
 "F": (lambda r: mix(.2, (0, .7 * rub(r, .12, 1500, 7000)), (.07, .7 * tok(r, 520))),
       lambda r: .7 * mix(.25, (0, tok(r, 300))),
       lambda r: mix(.3, (0, tok(r, 250)), (0, .6 * sweep(.2, 180, 80, .02) * decay(.2, .04))),
       lambda r: mix(.45, (0, 1.2 * tok(r, 210)), (0, sweep(.3, 230, 60, .03) * decay(.3, .07)), (0, .6 * slap(r, 500, 6000, .03)), (.09, .4 * tok(r, 300)))),
}


# Third round: C was the closest. Its ring came from pure tones, which sound like a plucked string; here the air in the
# box is noise through soft resonances instead, and each variant changes one thing.
def level(x):                       # narrow noise swells and fades by itself, which sounds like a second hit: hold it even
    n = len(x); X = np.fft.fft(x); X[1:n // 2] *= 2; X[n // 2 + 1:] = 0; e = np.abs(np.fft.ifft(X)); return x / (e + .15 * e.mean())
def ring(r, sec, parts, even=False):  # (Hz, width Hz, decay s, level)
    y = np.zeros(n_of(sec))
    for f, w, d, a in parts:
        x = band(r, sec, f - w / 2, f + w / 2); y += a * (.7 * level(x) if even else x) * decay(sec, d, .0015)
    return y
def body(r, dry=1.0, deep=1.0, paper=1.0, soft=1.0, even=False):
    p = r.uniform(.94, 1.06) / deep
    return ring(r, .3, ((105 * p, 50, .050 * dry, 1), (185 * p, 80, .036 * dry, .9), (330 * p, 150, .020 * dry, .55)), even) \
        + .75 * paper * band(r, .3, 450, 3000 / soft) * decay(.3, .012, .0008 * soft ** 2) + .3 * paper * band(r, .3, 2500 / soft, 8000 / soft) * decay(.3, .006, .0008 * soft ** 2)
def paper_flap(r, sec): return band(r, sec, 900, 6500) * decay(sec, .035, .012) * (.4 + .6 * np.abs(band(r, sec, 20, 60)))
def box3(ends=(.05, .13), tail=0.0, **kw):
    one = lambda r: body(r, **kw)
    a, b = ends
    return (lambda r: rub(r, .28, 700, 4500) + mix(.28, (.17, .45 * one(r))),
            lambda r: contacts(r, .4, one, ((0, .6), (a * .8, .35))) + mix(.4, (.01, tail * paper_flap(r, .15))),
            lambda r: contacts(r, .5, one, ((0, 1), (a, .45), (b, .15))) + mix(.5, (.02, 1.3 * tail * paper_flap(r, .2))),
            lambda r: contacts(r, .7, one, ((0, 1.3), (a * 1.4, .55), (b * 1.5, .22))) + mix(.7, (0, .55 * band(r, .3, 600, 5000) * decay(.3, .028)), (.03, 2 * tail * paper_flap(r, .3))))
BOX.update({"1": box3(), "2": box3(dry=.45), "3": box3(tail=.5, paper=1.35), "4": box3(deep=1.45, paper=.7), "5": box3(soft=2.6, paper=.8), "6": box3(ends=(2, 2))})


# Fourth round: no bouncing at all, everything is one contact, and picking up is only the hands on the paper.
def box4(tail=0.0, **kw):
    one = lambda r: body(r, even=True, **kw)
    return (lambda r: rub(r, .26, 700, 4500),
            lambda r: contacts(r, .35, one, ((0, 1),)) + mix(.35, (0, .6 * tail * paper_flap(r, .15))),
            lambda r: contacts(r, .4, one, ((0, 1),)) + mix(.4, (0, tail * paper_flap(r, .2))),
            lambda r: contacts(r, .5, one, ((0, 1.3),)) + mix(.5, (0, .55 * band(r, .3, 600, 5000) * decay(.3, .028)), (0, 1.6 * tail * paper_flap(r, .3))))
BOX.update({"11": box4(), "12": box4(dry=.45), "13": box4(tail=.5, paper=1.35), "14": box4(deep=1.45, paper=.7), "15": box4(soft=2.6, paper=.8),
            "16": box4(dry=.6, deep=1.3, soft=1.8, tail=.2, paper=.8),
            "17": box4(dry=.45, deep=1.45, tail=.5, paper=1.05)})  # 12 + 13 + 14


# Sixth round: 17 was all paper slap ("착착"). Weight instead: soft start, little above 1 kHz, and the body sits at
# 130-350 Hz with some overdrive, so it also sounds heavy on monitor speakers, which play almost nothing below 150 Hz.
def heavy(r, low=1.0, long=1.0, top=900, paper=0.0, thump=.7):
    p = r.uniform(.95, 1.05) * low; n = .3; t = t_of(n)
    y = ring(r, n, ((130 * p, 55, .055 * long, 1), (205 * p, 80, .042 * long, .9), (320 * p, 130, .022 * long, .5)), True)
    y = np.tanh(1.8 * (y + thump * sweep(n, 230 * p, 95 * p, .022) * decay(n, .05 * long, .003)))
    y = lowpass(np.pad(y, (0, 2000)), top)[:n_of(n)] + paper * band(r, n, 500, 1800) * decay(n, .018, .004)   # padded: the filter wraps round, which put a tick at the end
    return y * np.minimum(t / .004, 1)
def box6(**kw):
    one = lambda r: heavy(r, **kw)
    grab = lambda r: .5 * rub(r, .24, 180, 900) + mix(.24, (.03, .55 * lowpass(one(r), 500)))   # hands take the weight: a dull "툭"
    return (grab, lambda r: mix(.35, (0, one(r))), lambda r: mix(.4, (0, one(r))),
            lambda r: mix(.45, (0, np.tanh(1.5 * one(r)))) + mix(.45, (0, .25 * band(r, .2, 300, 1600) * decay(.2, .02, .003))))
BOX.update({"21": box6(), "22": box6(low=.85, long=1.35, top=700, thump=1.0), "23": box6(low=.9, long=.65, top=800, thump=.9), "24": box6(paper=.3)})

# Seventh round: 21 is the chosen body (soft, drop, hit). Only the pick-up changes: PICK[key] replaces its first sound.
def grip(r, **kw): return heavy(r, **{"low": 1.12, "long": .6, "top": 700, "thump": .5, **kw})
def lift(r):   # the weight coming off the floor: a low swell that rises and stops, with no contact in it
    n = .26; t = t_of(n); f = np.interp(t, (0, .2), (105, 185)); env = np.sin(np.pi * np.clip(t / .24, 0, 1)) ** 1.5
    return np.tanh(1.6 * (np.sin(2 * np.pi * np.cumsum(f) / SR) + .4 * np.sin(4 * np.pi * np.cumsum(f) / SR))) * env + .35 * rub(r, n, 150, 500)
PICK = {"1": lambda r: grip(r), "2": lambda r: .8 * rub(r, .34, 130, 480) + mix(.34, (.12, .9 * grip(r)[:n_of(.2)])),
        "3": lift, "4": lambda r: mix(.3, (0, grip(r, low=.8, long=1.0, thump=1.0)))}
BOX.update({"21" + k: (f,) + BOX["21"][1:] for k, f in PICK.items()})   # in the game: 214

# ---- glass and soda, second round (진우 12-23: "소리가 좀 아쉽네") -------------------------------------------------------
# The first ones were thin: glass was only pure tones above 2 kHz and the soda fizz was plain noise.
PLATE = (1, 1.52, 2.03, 2.71, 3.44, 4.3)
def shard(r, f, ring=1.0, tick=.5):      # one piece of glass: uneven plate tones, the high ones die first, and the contact itself
    n = min(.5, .06 + .5 * ring * 900 / f); parts = [(f * k * r.uniform(.97, 1.03), ring * .10 * (900 / f) ** .6 / k ** 1.1 * r.uniform(.6, 1.3), r.uniform(.3, 1) / k ** .5) for k in PLATE if f * k < 15000]
    return modes(n, parts) * np.minimum((n - t_of(n)) / (n * .3), 1) * .4 + tick * band(r, n, min(f, 5000), 12000) * decay(n, .0025, .0002)
def bounce(r, sec, at, f, a, ring=1.0):  # a piece lands and hops a few times, each hop shorter and quieter
    y = np.zeros(n_of(sec)); gap = r.uniform(.06, .13)
    for _ in range(r.integers(2, 6)):
        if at > sec - .05: break
        y += mix(sec, (at, a * shard(r, f * r.uniform(.98, 1.02), ring))); at += gap; gap *= r.uniform(.55, .75); a *= .6
    return y
def crack(r, lo=1300, n=.16, body=1.0):  # the sheet snaps: a hard edge, then a short low-mid body
    return band(r, n, 700, 11000) * decay(n, .004, .0002) + body * .8 * modes(n, ((lo, .016, 1), (lo * 1.47, .012, .8), (lo * 2.2, .008, .6), (lo * .52, .02, .7)))

def gw_run(r):      # "쩌저적": a crack running through the sheet, ticks crowding together, then the snap
    sec = .75; y = np.zeros(n_of(sec)); at = .0
    for i in range(22):
        y += mix(sec, (at, (.15 + .5 * (i / 22) ** 1.5) * r.uniform(.5, 1) * crack(r, r.uniform(1500, 2600), .06, .7))); at += r.uniform(.6, 1.4) * (.032 - .021 * i / 22)
    return y + mix(sec, (at + .02, 1.1 * crack(r, 1150)), (at + .02, .3 * shard(r, 2100, 1.2, 0)))
def gw_snap(r):     # "쩍": one thick, dry snap
    return mix(.5, (0, 1.2 * crack(r, 850, .2, 1.3)), (0, .7 * sweep(.12, 420, 190, .02) * decay(.12, .025, .0005)), (.004, .22 * shard(r, 1700, 1.2, 0)))
def gw_strain(r):   # "끼이익 쩍": the pane is squeezed, then gives
    n = .55; t = t_of(n); f = 70 + 90 * (t / n) ** 2 + 6 * np.sin(2 * np.pi * 9 * t); ph = np.cumsum(f) / SR; saw = np.exp(-(ph % 1) * 9) - .11
    h = modes(.05, ((1250, .008, 1), (1980, .007, .9), (3150, .005, .6))); y = conv(saw * r.uniform(.85, 1.15, len(t)), h)[:len(t)]; y /= np.abs(y).max()
    return mix(1.0, (0, .33 * y * np.sin(np.pi * np.clip(t / n, 0, 1)) ** .6), (.57, 1.1 * crack(r, 950, .2, 1.2)), (.63, .45 * crack(r, 1500, .1)))

def crash(r, sec, count, lo, hi, tau, ring=1.0, fall=9):
    y = np.zeros(n_of(sec))
    for _ in range(count):                # the pane coming apart: big low pieces first and loudest
        f = lo * (hi / lo) ** r.uniform() ** 1.3; at = min(r.exponential(tau), sec - .1); y += mix(sec, (at, r.uniform(.2, 1) * (lo / f) ** .35 * np.exp(-at / (tau * 3)) * shard(r, f, ring)))
    for _ in range(fall): y += bounce(r, sec, r.uniform(.22, .75) * sec * .75, r.uniform(1.6, 5) * lo, r.uniform(.12, .35), ring)
    return y
def gb_real(r):     # "와장창"
    y = mix(1.7, (0, 1.6 * crack(r, 800, .2, 1.3)), (0, 1.0 * band(r, .25, 300, 3500) * decay(.25, .035)), (.015, .8 * crash(r, 1.6, 70, 900, 7500, .075)))
    return np.tanh(1.3 * y / np.abs(y).max() * 1.4)
def gb_box(r):      # broken inside the cardboard box: a dull thump and the pieces rattling behind paper
    y = lowpass(np.pad(crash(r, 1.3, 55, 700, 5200, .06, .7, 8), (0, 2000)), 2600)[:n_of(1.3)]
    return mix(1.4, (0, .9 * heavy(r)), (.012, .75 * y / np.abs(y).max()), (.012, .35 * lowpass(crack(r, 800, .2, 1.2), 3500)))
def gb_big(r):      # a thick pane: lower, heavier, longer
    y = mix(2.1, (0, 1.4 * sweep(.3, 210, 75, .03) * decay(.3, .07, .001)), (0, 1.5 * crack(r, 560, .25, 1.5)), (.02, .9 * crash(r, 2.0, 80, 520, 5200, .11, 1.25, 11)))
    return np.tanh(1.3 * y / np.abs(y).max() * 1.5)

def bubble(r, f, a=1.0):                  # a real bubble: one falling-off tone that creeps upward
    n = min(.16, 26 / f + .03); t = t_of(n); return a * np.sin(2 * np.pi * np.cumsum(f * (1 + 2.2 * t * f / 900)) / SR) * np.exp(-t * f / 9) * np.minimum(t / .002, 1) * np.minimum((n - t) / .01, 1)
def gurgle(r, sec, count, lo, hi, grow=.7):
    y = np.zeros(n_of(sec))
    for _ in range(count):
        at = (sec - .17) * r.uniform() ** grow; f = lo * (hi / lo) ** r.uniform(); y += mix(sec, (at, bubble(r, f, r.uniform(.3, 1) * (lo / f) ** .4 * (.45 + .55 * at / sec))))
    return y
def fizz(r, sec, rate=900, lo=3000, hi=9000): # hundreds of tiny pops instead of a steady noise
    n = n_of(sec); y = np.zeros(n); i = r.integers(0, n, int(rate * sec)); y[i] = r.uniform(.1, 1, len(i)) ** 3 * r.choice((-1, 1), len(i))
    y = conv(y, modes(.004, ((lo, .0006, 1), ((lo + hi) / 2, .0005, .8), (hi, .0004, .5))))[:n]; return y / np.abs(y).max()
def sw_gurgle(r):   # "꾸르륵 꿀렁": the liquid churning in the bottle
    t = t_of(1.6); return (gurgle(r, 1.6, 60, 240, 950) + .18 * fizz(r, 1.6) * (t / 1.6)) * np.minimum(t / .05, 1)
def sw_hiss(r):     # "치이익": pressure leaking at the cap, swelling, with the cap ticking
    n = 1.6; t = t_of(n); flut = 1 + .25 * np.interp(t, np.linspace(0, n, 60), r.uniform(-1, 1, 60)); up = (t / n) ** 1.4
    y = (.75 * band(r, n, 2600, 6500) * up + .25 * fizz(r, n, 1500)) * flut * np.minimum((n - t) / .12, 1)
    for at in (.35, .8, 1.1, 1.28, 1.42): y += mix(n, (at, .35 * modes(.08, ((1450, .010, 1), (2650, .007, .6), (620, .012, .8)))))
    return y + .35 * gurgle(r, n, 16, 260, 700)
def sw_shake(r):    # "덜덜덜": the bottle trembling against the box, faster and faster
    n = 1.6; y = .55 * gurgle(r, n, 34, 260, 900); at = .02; i = 0
    while at < n - .1:
        y += mix(n, (at, (.35 + .55 * at / n) * r.uniform(.7, 1) * (modes(.09, ((165, .018, 1), (330, .013, .8), (690, .008, .5), (1240, .005, .25)))))); at += .115 - .068 * at / n; i += 1
    return y + .15 * fizz(r, n) * (t_of(n) / n)

def spray(r, sec, tau, lo=1400, hi=7000):
    t = t_of(sec); g = 1 + .3 * np.interp(t, np.linspace(0, sec, int(sec * 45)), r.uniform(-1, 1, int(sec * 45))); return (.75 * band(r, sec, lo, hi) + .45 * fizz(r, sec, 1400)) * g * decay(sec, tau, .03)
def drops(r, sec, count, after=.35):
    y = np.zeros(n_of(sec))
    for _ in range(count): at = r.uniform(after, sec - .2); y += mix(sec, (at, r.uniform(.2, .8) * (1 - at / sec) * bubble(r, r.uniform(700, 2100))))
    return y
def sb_cork(r):     # "뻥! 치이이": the cap flies, then the spray
    y = mix(2.2, (0, 1.4 * sweep(.2, 620, 165, .016) * decay(.2, .04, .0006)), (0, .9 * modes(.2, ((310, .03, 1), (470, .02, .6)))), (0, .5 * band(r, .1, 600, 5000) * decay(.1, .008, .0003)), (0, .8 * sweep(.4, 130, 55, .05) * decay(.4, .09, .002)))
    return np.tanh(1.6 * y) + mix(2.2, (.03, .42 * spray(r, 2.1, .55)), (.2, .25 * drops(r, 2.0, 22)))
def sb_heavy(r):    # "펑!!": a heavy blast, the liquid splashing down after it
    y = mix(2.2, (0, 1.6 * sweep(.9, 150, 40, .07) * decay(.9, .2, .002)), (0, 1.3 * band(r, .7, 60, 700) * decay(.7, .13, .001)), (0, .6 * band(r, .25, 500, 3500) * decay(.25, .025, .0005)))
    y = np.tanh(2.6 * y / np.abs(y).max()); return y + mix(2.2, (.05, .28 * spray(r, 1.8, .35, 700, 3800)), (.25, .3 * drops(r, 1.9, 30, .1)))
def sb_splash(r):   # "뽕! 촤아": cartoon pop and a wet splash
    y = mix(2.0, (0, 1.3 * sweep(.16, 190, 780, .05) * decay(.16, .05, .002)), (.05, .9 * sweep(.3, 240, 85, .03) * decay(.3, .06, .001)))
    n = 1.3; t = t_of(n); s = band(r, n, 500, 5000) * np.exp(-((t - .13) / .1) ** 2) + .6 * spray(r, n, .28, 900, 5000)
    return np.tanh(1.5 * y) + mix(2.0, (.05, .55 * s), (.25, .4 * drops(r, 1.7, 34, .08)))
GS = {"GlassWarn": ("유리 금 가는 소리", .5, (("1 쩌저적", "금이 달려가다가 마지막에 쩍", gw_run), ("2 쩍", "두껍고 짧게 한 번", gw_snap), ("3 끼이익 쩍", "눌리는 소리 뒤에 쩍", gw_strain), ("지금 것", "비교용", glass_warn))),
      "GlassBreak": ("유리 깨짐", .85, (("1 와장창", "큰 조각이 먼저 깨지고 잔 조각이 튐", gb_real), ("2 상자 속에서 와장창", "종이 상자 안에서 깨져서 둔하고 답답함", gb_box), ("3 두꺼운 유리", "더 낮고 무겁고 길게", gb_big), ("지금 것", "비교용", glass_break))),
      "SodaWarn": ("탄산 부글부글(경고)", .5, (("1 꾸르륵", "병 속에서 액체가 꿀렁거림", sw_gurgle), ("2 치이익", "뚜껑에서 새고 뚜껑이 딱딱거림", sw_hiss), ("3 덜덜덜", "병이 점점 빠르게 떨림", sw_shake), ("지금 것", "비교용", soda_warn))),
      "SodaBoom": ("탄산 폭발", .95, (("1 뻥 치이이", "뚜껑이 날아가고 뿜어져 나옴", sb_cork), ("2 펑", "무겁게 터지고 액체가 쏟아짐", sb_heavy), ("3 뽕 촤아", "만화 같은 뽕과 물 튀는 소리", sb_splash), ("지금 것", "비교용", soda_boom)))}

SOUNDS = {}
def make(name, fn, peak, loop=False, seed=None):
    x = np.asarray(fn(rng(seed or name)), float)
    x = (x - x.mean()) / np.abs(x - x.mean()).max() * peak if loop else finish(x, peak)
    SOUNDS[name] = x; return x
def save(name, x):
    with wave.open(os.path.join(OUT, name + ".wav"), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())

for n, f in (("Amb_Hum", amb_hum), ("Amb_Wind", amb_wind), ("Amb_Dream", amb_dream)): make(n, f, .5, True)
for n, f, p in (("Far_Creak", creak, .5), ("Far_Knock", knock, .5), ("Far_Drip", drip, .4), ("Far_Groan", groan, .5),
                ("Pick_A", pick_a, .5), ("Pick_B", pick_b, .5), ("Drop_A", drop_a, .7), ("Drop_B", drop_b, .7), ("Hit_A", hit_a, .85), ("Hit_B", hit_b, .85),
                ("Glass_Warn", glass_warn, .5), ("Glass_Break", glass_break, .85), ("Soda_Warn", soda_warn, .5), ("Soda_Boom", soda_boom, .95), ("Flashlight", click, .5)): make(n, f, p)
for kind, f in (("Carpet", step_carpet), ("Hard", step_hard), ("Toy", step_toy)):
    for i in range(1, 6): make(f"Step_{kind}_{i}", f, .6)
for k, fns in BOX.items():
    for part, f, p in zip(("Pick", "Soft", "Drop", "Hit"), fns, (.45, .35, .65, .9)): make(f"Box{k}_{part}", f, p, seed="Box_" + part if k.isdigit() else None)  # same chance for each, so only the change is heard
for n, (_, p, rows) in GS.items():
    for i, (_, _, f) in enumerate(rows, 1): make(f"GS_{n}_{i if i < 4 else 'old'}", f, p, seed=n)
for n, x in SOUNDS.items(): save(n, x)

# ---- listening page -----------------------------------------------------------------------------------------
def walk(kind, sec=4.0, gap=.52, start=.1):
    order = [1, 3, 2, 5, 4, 2, 1, 4, 3, 5]; count = int((sec - start - .3) / gap)
    return mix(sec, *((start + i * gap, SOUNDS[f"Step_{kind}_{order[i % 10]}"] * (1 if i % 2 else .9)) for i in range(count)))
def scene(amb):
    return mix(12, (0, np.tile(SOUNDS[amb], 2) * .7), (.6, SOUNDS["Flashlight"] * .6), (1.4, walk("Carpet", 10, .62) * .55),
               (4.4, SOUNDS["Far_Creak"] * .55), (8.2, SOUNDS["Far_Knock"] * .55))
def seq(gap, *names): return mix(gap * len(names) + 1.2, *((i * gap, SOUNDS[n]) for i, n in enumerate(names)))
S = SOUNDS
PAGE_ROWS = [
 ("1. 정전 복도 분위기", "걸어가는 장면으로 들려드립니다. 손전등 딸깍, 발소리, 멀리서 나는 소리를 함께 섞었습니다.", [
   ("A 낮은 웅웅거림", "죽은 건물의 전기 소리", scene("Amb_Hum")), ("B 바람", "긴 복도로 새는 바람", scene("Amb_Wind")), ("C 꿈결", "드림코어, 흐릿한 화음", scene("Amb_Dream"))]),
 ("2. 멀리서 가끔 나는 소리", "정전 복도에서 몇십 초에 한 번 납니다. 여러 개 골라도 됩니다.", [
   ("삐걱", "", S["Far_Creak"]), ("쿵쿵쿵", "벽 너머 노크", S["Far_Knock"]), ("물방울", "", S["Far_Drip"]), ("쇠 우는 소리", "", S["Far_Groan"])]),
 ("3. 발소리", "", [("A 카펫", "부드럽고 묵직함", walk("Carpet")), ("B 딱딱한 바닥", "또각또각, 울림 있음", walk("Hard")), ("C 장난감 신발", "뽁뽁거리는 코믹", walk("Toy"))]),
 ("4. 상자", "순서: 들기 → 놓기 → 세게 부딪힘", [("A 진짜 종이 상자", "", seq(.9, "Pick_A", "Drop_A", "Hit_A")), ("B 장난감 느낌", "", seq(.9, "Pick_B", "Drop_B", "Hit_B"))]),
 ("5. 특별한 택배와 손전등", "시안은 하나씩입니다. 이상하면 말씀해 주세요.", [
   ("유리 금 감", "", S["Glass_Warn"]), ("유리 깨짐", "", S["Glass_Break"]), ("탄산 부글부글", "", S["Soda_Warn"]), ("탄산 폭발", "", S["Soda_Boom"]), ("손전등", "", S["Flashlight"])]),
]
if "box" in sys.argv[3:]:
    def take(k, i): return finish(np.asarray(BOX[k][0](rng(f"Box_Pick_{i}"))), .45)   # the same three takes the game would get
    def picks(k): return mix(4.2, (.05, S[f"Box{k}_Pick"]), (.9, take(k, 2)), (1.75, take(k, 3)), (3.0, S["Box21_Soft"]))
    PAGE_ROWS = [("상자 소리 7차: 집는 소리", "순서: 집기 세 번(게임에서 번갈아 나는 세 가지) → 살짝 놓기. 놓기는 고르신 '1 묵직' 그대로입니다.", [
        ("1 툭", "비비는 소리 없이 손이 상자를 잡는 짧은 소리", picks("211")), ("2 스윽 툭", "낮게 쓸고 나서 툭", picks("212")),
        ("3 들썩", "부딪히는 소리 없이 무게가 들리는 느낌", picks("213")), ("4 턱", "1번보다 낮고 무겁게", picks("214")), ("방금 전 집는 소리", "비교용", picks("21"))])]
if "gs" in sys.argv[3:]:
    PAGE_ROWS = [(title, "경고음은 주의 단계와 위험 단계에서 두 번 나고, 두 번째는 더 높고 큽니다." if n == "SodaWarn" else "", [(l, d, S[f"GS_{n}_{i if i < 4 else 'old'}"]) for i, (l, d, _) in enumerate(rows, 1)]) for n, (title, _, rows) in GS.items()]
def data_uri(x):
    import io
    b = io.BytesIO()
    with wave.open(b, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    return "data:audio/wav;base64," + base64.b64encode(b.getvalue()).decode()
html = ["""<!DOCTYPE html><html lang="ko"><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>효과음 시안</title><style>
:root{color-scheme:light dark}body{font:16px/1.5 "Malgun Gothic",sans-serif;max-width:720px;margin:24px auto;padding:0 16px}
h1{font-size:22px}h2{font-size:18px;margin:28px 0 4px}p{margin:0 0 8px;opacity:.75}
.r{display:flex;flex-wrap:wrap;gap:4px 12px;align-items:center;padding:8px 0;border-top:1px solid #8884}.r div{flex:1 1 200px}.r small{opacity:.7;display:block}audio{flex:1 1 280px;height:36px}
</style><h1>효과음 시안</h1><p>낮은 소리가 많아서 헤드폰으로 들으시는 것이 좋습니다.</p>"""]
for title, note, rows in PAGE_ROWS:
    html.append(f"<h2>{title}</h2><p>{note}</p>")
    for label, sub, x in rows:
        html.append(f'<div class="r"><div><b>{label}</b><small>{sub}</small></div><audio controls preload="metadata" src="{data_uri(x)}"></audio></div>')
html.append("<script>document.addEventListener('play',e=>document.querySelectorAll('audio').forEach(a=>a!==e.target&&a.pause()),true)</script></html>")
open(PAGE, "w", encoding="utf-8").write("\n".join(html))

# ---- numbers, since the maker cannot listen ------------------------------------------------------------------
print(f"{'name':14}{'sec':>6}{'peak':>6}{'rms':>7}{'centre Hz':>10}{'<80Hz %':>8}{'seam':>7}")
for n, x in SOUNDS.items():
    if n[-1] in "2345": continue
    P = np.abs(np.fft.rfft(x)) ** 2; f = np.fft.rfftfreq(len(x), 1 / SR)
    seam = abs(x[0] - x[-1]) / (np.abs(np.diff(x)).max() + 1e-9) if n.startswith("Amb") else abs(x[-1])
    print(f"{n:14}{len(x)/SR:6.2f}{np.abs(x).max():6.2f}{np.sqrt((x**2).mean()):7.3f}{(P*f).sum()/P.sum():10.0f}{100*P[f<80].sum()/P.sum():8.0f}{seam:7.2f}")
print("page MB", round(os.path.getsize(PAGE) / 1e6, 1), "finite", all(np.isfinite(x).all() for x in SOUNDS.values()))

# ---- the chosen ones for the game: python make_sfx.py <out> <page> game <box letter or number> ------------------
if "game" in sys.argv[3:]:
    key = sys.argv[sys.argv.index("game") + 1]
    dest = os.path.join(os.path.dirname(os.path.abspath(__file__)), "sounds"); os.makedirs(dest, exist_ok=True); OUT = dest
    G = {"DarkHum": S["Amb_Hum"], "FarCreak": S["Far_Creak"], "FarKnock": S["Far_Knock"], "FarGroan": S["Far_Groan"], "Flashlight": S["Flashlight"],
         }   # glass and soda come from make_real.py
    for i in range(1, 6): G[f"Step_{i}"] = S[f"Step_Carpet_{i}"]
    for part, f, p in zip(("Pick", "Soft", "Drop", "Hit"), BOX[key], (.45, .35, .65, .9)):
        for i in range(1, 4): G[f"Box{part}_{i}"] = finish(np.asarray(f(rng("Box_" + part + ("" if i == 1 else f"_{i}")))), p)
    for n, x in G.items(): save("SW_" + n, x)
    print("game", key, len(G), dest)
