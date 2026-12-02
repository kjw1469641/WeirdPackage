"""Writes the warehouse TV tutorial art sources (STORY.md, 진우 picked "A VHS 교육 테이프" 2026-12-01).

Plain Python (no Unreal): run with python3 outside the editor. Output, next to this file:
- slides/slide_01.html .. slide_12.html: 1920x1080 slide pictures (title, chapter, 상자 반장, picture). The game draws the
  ▶PLAY overlay and the subtitle (with the player's keys) on top, so nothing here names a key.
- slides/chief.html: 상자 반장 alone on a transparent background (the morning briefing).
- sounds/: blip.wav (상자 반장's 뽀로롱 voice, one syllable; the game varies the pitch), chime.wav (띵동, slide change),
  jingle.wav (company jingle, start and end of the tape).
Render the HTML with render_tv_tutorial_art.ps1 (headless Edge), then import with configure_tv_tutorial_assets.py.
"""
import math
import os
import struct
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
SLIDES = os.path.join(HERE, "slides")
SOUNDS = os.path.join(HERE, "sounds")
FONT_DIR = "file:///E:/unreal/.wp-claude/downloads"

CHIEF_SVG = """
<svg viewBox="0 0 200 200" xmlns="http://www.w3.org/2000/svg" width="100%">
  <polygon points="30,60 100,30 170,60 100,90" fill="#d9a866" stroke="#5e3f1c" stroke-width="3"/>
  <polygon points="30,60 100,90 100,180 30,150" fill="#c48d4c" stroke="#5e3f1c" stroke-width="3"/>
  <polygon points="170,60 100,90 100,180 170,150" fill="#a87236" stroke="#5e3f1c" stroke-width="3"/>
  <polygon points="88,35 112,35 112,86 88,86" fill="#ead9ab" opacity="0.9" transform="matrix(1,0.42,0,1,0,-38)"/>
  <ellipse cx="54" cy="100" rx="7" ry="9" fill="#1b1b1b"/>
  <ellipse cx="82" cy="112" rx="7" ry="9" fill="#1b1b1b"/>
  <path d="M46 88 L64 92" stroke="#1b1b1b" stroke-width="4" stroke-linecap="round"/>
  <path d="M74 99 L92 103" stroke="#1b1b1b" stroke-width="4" stroke-linecap="round"/>
  <path d="M48 126 Q66 148 88 134" stroke="#1b1b1b" stroke-width="5" fill="#f3c6b8" stroke-linecap="round"/>
  <text x="114" y="128" font-size="24" fill="#4a2e10" font-family="Pen" transform="rotate(-24 114 128)">반장</text>
  <path d="M118 140 L160 124" stroke="#4a2e10" stroke-width="2"/>
</svg>"""

BOX = '<div class="box {cls}"></div>'

STYLE = """
@font-face { font-family: Noto; src: url("FONT/notosanskr/NotoSansKR-Regular.ttf"); font-weight: 400; }
@font-face { font-family: Noto; src: url("FONT/notosanskr/NotoSansKR-Bold.ttf"); font-weight: 700; }
@font-face { font-family: Pen; src: url("FONT/nanumpen/NanumPenScript-Regular.ttf"); }
html, body { margin: 0; width: 1920px; height: 1080px; overflow: hidden; font-family: Noto, sans-serif; }
body { background: #0c1018; }
.screen { position: absolute; inset: 0; background: radial-gradient(ellipse at 50% 42%, #3c5a78 0%, #1d2c40 60%, #0c121c 100%); }
.scan { position: absolute; inset: 0; background: repeating-linear-gradient(0deg, rgba(0,0,0,0.2) 0 2px, transparent 2px 5px); }
.title { position: absolute; top: 100px; left: 0; right: 0; text-align: center; color: #fff6c8; font-weight: 700; font-size: 70px;
         text-shadow: 0 0 18px rgba(255,240,170,0.55), 4px 4px 0 #23324a; }
.chapter { position: absolute; top: 188px; left: 0; right: 0; text-align: center; color: #9fd0ff; font-size: 40px; }
.chief { position: absolute; left: 170px; top: 280px; width: 380px; transform: rotate(-4deg); filter: drop-shadow(10px 14px 0 rgba(0,0,0,0.35)); }
.pic { position: absolute; right: 200px; top: 270px; width: 860px; height: 400px; border: 8px solid #fff6c8; background: #2a3c52;
       display: flex; align-items: center; justify-content: center; gap: 36px; color: #fff6c8; font-size: 54px; font-weight: 700;
       overflow: hidden; }
.box { width: 170px; height: 140px; background: #c48d4c; border: 6px solid #7a5428; position: relative; flex: none; }
.box::after { content: ""; position: absolute; left: 0; right: 0; top: 52px; height: 24px; background: #d23a2c; }
.box.blue::after { background: #3a6ad2; }
.box.small { width: 120px; height: 100px; }
.box.small::after { top: 36px; height: 18px; }
.lbl { font-size: 40px; color: #fff6c8; text-align: center; }
.col { display: flex; flex-direction: column; align-items: center; gap: 14px; }
.big { font-size: 120px; }
"""

# (chapter, picture HTML). Keys are never written here (the subtitle carries them).
SLIDES_DEF = [
    ("제 1 장 · 환영합니다",
     '<div class="col"><div style="font-size:150px">🌙</div><div style="font-size:96px">꿈결물류</div>'
     '<div class="lbl">새벽배송부</div></div>'),
    ("제 2 장 · 새벽동",
     '<div style="position:absolute;inset:0;background:linear-gradient(#1b2350,#6a5a9a 60%,#f0a8c8)"></div>'
     '<div style="position:absolute;left:40px;right:40px;bottom:0;height:150px;display:flex;gap:16px;align-items:flex-end">'
     + "".join('<div style="flex:1;height:%dpx;background:%s;border-radius:8px 8px 0 0"></div>' % (h, c)
               for h, c in ((120, "#f0ece4"), (150, "#ffd6e8"), (110, "#c8e8f8"), (140, "#f0ece4"), (125, "#ffd6e8")))
     + '</div><div style="position:relative;font-size:130px;color:#fff6c8;text-shadow:0 0 30px #fff">04:00</div>'),
    ("제 3 장 · 컨베이어",
     '<div class="col">' + BOX.format(cls="") + '<div class="lbl">빨간 띠<br>꼭!</div></div>'
     '<div class="col">' + BOX.format(cls="blue") + '<div class="lbl">파란 띠<br>마음이 있으면</div></div>'),
    ("제 4 장 · 상자 드는 법",
     BOX.format(cls="") + '<div class="col"><div style="background:#fff;color:#222;font-size:40px;padding:18px 26px;'
     'border-radius:8px;transform:rotate(-3deg)">새벽동 3-2<br>202호 ○○○ 님</div><div class="lbl">들고 아래를 보면 주소</div></div>'),
    ("제 5 장 · 트럭에 싣기",
     '<div style="display:grid;grid-template-columns:repeat(3,150px);gap:22px;padding:24px;border:10px solid #8a96a4;background:#1a2634">'
     + "".join('<div style="height:120px;border-bottom:8px solid #8a96a4;display:flex;align-items:flex-end;justify-content:center">%s</div>'
               % (BOX.format(cls="small") if i in (0, 1, 3) else BOX.format(cls="small blue") if i == 4 else "")
               for i in range(6))
     + '</div><div class="lbl">빨간 띠를<br>다 실으면<br>출발</div>'),
    ("제 6 장 · 출발",
     '<div style="width:260px;height:340px;background:repeating-linear-gradient(0deg,#9aa4ae 0 26px,#7c868f 26px 30px)"></div>'
     '<div class="col"><div style="width:190px;height:190px;border-radius:50%;background:radial-gradient(#ff6a5a,#b8231a);'
     'border:14px solid #ffd23a;box-shadow:0 12px 0 #6a1410"></div><div class="lbl">새벽동행</div></div>'),
    # No names or pictures of what is inside (2026-12-02, 진우: "힌트가 많어"): taped boxes with a question mark.
    ("제 7 장 · 새벽동 특산 택배",
     '<div class="col"><div style="display:flex;gap:30px;align-items:flex-end">'
     + "".join('<div class="box small" style="transform:rotate(%ddeg);display:flex;align-items:center;justify-content:center">'
               '<span style="position:relative;z-index:1;font-size:72px;color:#fff6c8;text-shadow:3px 3px 0 #4a2e10">?</span></div>' % r
               for r in (-6, 4, -2, 7, -4))
     + '</div><div class="lbl">무슨 성격인지는<br>겪어 보면 알아요</div></div>'),
    ("제 8 장 · 주민 만족도",
     '<div class="col"><div style="font-size:150px;color:#ffd23a;letter-spacing:10px">★★★</div>'
     '<div class="lbl">★ 하나가 되면… 새벽동이 우리를 잊어요</div></div>'),
    ("제 9 장 · 새벽 수당",
     '<div style="width:340px;height:220px;background:#f3e6c4;border:6px solid #8a6a3a;position:relative;transform:rotate(-4deg)">'
     '<div style="position:absolute;left:0;right:0;top:0;height:0;border-left:170px solid transparent;border-right:170px solid transparent;'
     'border-top:110px solid #e2d0a4"></div><div style="position:absolute;bottom:20px;width:100%;text-align:center;color:#8a3a2a;'
     'font-size:46px">새벽 수당</div></div><div class="lbl">만족도가 높을수록<br>두둑하게</div>'),
    ("제 10 장 · 사내 매점",
     '<div style="width:280px;height:380px;background:#e2c23a;border:8px solid #6a5a1a;display:flex;flex-direction:column;'
     'align-items:center;padding-top:30px;box-sizing:border-box"><div style="width:200px;height:140px;background:#2ad66a;'
     'border:6px solid #1a3a2a"></div><div style="margin-top:30px;color:#3a2a0a;font-size:40px">사내 매점</div></div>'
     '<div class="lbl">입구 옆<br>노란 단말기<br>지갑은 팀에 하나</div>'),
    ("제 11 장 · 업무 수첩",
     '<div style="width:300px;height:380px;background:#f3ecd8;border:8px solid #3a2a1a;border-radius:6px 20px 20px 6px;'
     'box-shadow:-14px 0 0 #8a2a1a;display:flex;align-items:center;justify-content:center;color:#3a2a1a;font-size:56px;'
     'font-family:Pen;transform:rotate(3deg)">업무<br>수첩</div><div class="lbl">까먹으면<br>수첩을 펴세요</div>'),
    ("제 12 장 · 안전 배송",
     '<div style="width:330px;transform:rotate(8deg)">' + CHIEF_SVG + '</div>'
     '<div class="col"><div style="font-size:96px">오늘도<br>안전 배송!</div><div class="lbl">뽀로롱!</div></div>'),
]


def page(body):
    return ("<!doctype html><html><head><meta charset='utf-8'><style>" + STYLE.replace("FONT", FONT_DIR)
            + "</style></head><body>" + body + "</body></html>")


def write_slides():
    os.makedirs(SLIDES, exist_ok=True)
    for index, (chapter, picture) in enumerate(SLIDES_DEF, start=1):
        chief = "" if index == 12 else '<div class="chief">' + CHIEF_SVG + "</div>"
        pic_style = ' style="left:200px;right:200px;width:auto"' if index == 12 else ""
        body = ('<div class="screen"></div><div class="title">꿈결물류 신입 배송원 교육</div>'
                '<div class="chapter">' + chapter + "</div>" + chief
                + '<div class="pic"' + pic_style + ">" + picture + '</div><div class="scan"></div>')
        with open(os.path.join(SLIDES, "slide_%02d.html" % index), "w", encoding="utf-8") as f:
            f.write(page(body))
    # Idle picture for the main menu backdrop (2026-12-02, 진우: "대기 화면"): the company card, 상자 반장 dozing.
    idle = ('<div class="screen"></div>'
            '<div style="position:absolute;left:0;right:0;top:250px;text-align:center;color:#fff6c8">'
            '<div style="font-size:120px">🌙</div>'
            '<div style="font-size:130px;font-weight:700;text-shadow:0 0 24px rgba(255,240,170,0.5),5px 5px 0 #23324a">꿈결물류</div>'
            '<div style="font-size:52px;color:#9fd0ff;margin-top:6px">새벽배송부 아침 조회</div>'
            '<div style="font-size:44px;margin-top:70px;letter-spacing:4px">곧 시작합니다 · · ·</div></div>'
            '<div style="position:absolute;right:150px;bottom:110px;width:230px;transform:rotate(6deg);opacity:0.9">'
            + CHIEF_SVG.replace('<ellipse cx="54" cy="100" rx="7" ry="9" fill="#1b1b1b"/>',
                                '<path d="M46 102 Q54 110 62 102" stroke="#1b1b1b" stroke-width="4" fill="none" stroke-linecap="round"/>')
                       .replace('<ellipse cx="82" cy="112" rx="7" ry="9" fill="#1b1b1b"/>',
                                '<path d="M74 114 Q82 122 90 114" stroke="#1b1b1b" stroke-width="4" fill="none" stroke-linecap="round"/>')
            + '</div><div style="position:absolute;right:120px;bottom:330px;color:#9fd0ff;font-size:54px;'
            'font-family:Pen;transform:rotate(-10deg)">Z z z</div><div class="scan"></div>')
    with open(os.path.join(SLIDES, "idle.html"), "w", encoding="utf-8") as f:
        f.write(page(idle))
    # Plain tape background for the morning briefing (the game draws 상자 반장 and the notes on it).
    with open(os.path.join(SLIDES, "background.html"), "w", encoding="utf-8") as f:
        f.write(page('<div class="screen"></div><div class="scan"></div>'))
    chief_page = ("<!doctype html><html><head><meta charset='utf-8'><style>" + STYLE.replace("FONT", FONT_DIR)
                  + "body{background:transparent} html,body{width:512px;height:512px}</style></head><body>"
                  + '<div style="width:500px;margin:6px">' + CHIEF_SVG + "</div></body></html>")
    with open(os.path.join(SLIDES, "chief.html"), "w", encoding="utf-8") as f:
        f.write(chief_page)


def write_wav(name, samples, rate=44100):
    os.makedirs(SOUNDS, exist_ok=True)
    with wave.open(os.path.join(SOUNDS, name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32000)) for s in samples))


def tone(freq, seconds, rate=44100, attack=0.005, decay=6.0, square=0.0, vibrato=0.0):
    out = []
    for i in range(int(seconds * rate)):
        t = i / rate
        f = freq * (1.0 + vibrato * math.sin(2 * math.pi * 7 * t))
        s = math.sin(2 * math.pi * f * t)
        if square:
            s = (1 - square) * s + square * (1.0 if s > 0 else -1.0)
        env = min(1.0, t / attack) * math.exp(-decay * t)
        out.append(0.55 * s * env)
    return out


def write_sounds():
    # One "뽀" syllable: a rounded square blip that bends up a little (the game varies pitch per letter).
    blip = []
    rate = 44100
    for i in range(int(0.075 * rate)):
        t = i / rate
        f = 560 + 900 * t
        s = math.sin(2 * math.pi * f * t)
        s = 0.6 * s + 0.4 * (1.0 if s > 0 else -1.0)
        env = min(1.0, t / 0.004) * max(0.0, 1.0 - t / 0.075)
        blip.append(0.45 * s * env)
    write_wav("blip.wav", blip)
    # 띵동: two bell tones.
    ding = tone(1046.5, 0.45, decay=5.0) + tone(784.0, 0.7, decay=4.0)
    write_wav("chime.wav", ding)
    # Company jingle: a bright arpeggio with a little tape wobble.
    notes = (523.25, 659.25, 783.99, 1046.5, 783.99, 1046.5)
    lengths = (0.16, 0.16, 0.16, 0.32, 0.16, 0.6)
    jingle = []
    for n, l in zip(notes, lengths):
        jingle += tone(n, l, decay=3.0, square=0.25, vibrato=0.006)
    write_wav("jingle.wav", jingle)


if __name__ == "__main__":
    write_slides()
    write_sounds()
    print("slides and sounds written to", HERE)
