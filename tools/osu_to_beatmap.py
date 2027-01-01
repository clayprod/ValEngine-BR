"""Turns osu! beatmaps into songs of the rhythm mode: each one becomes a folder with its .mp4 and five beatmaps, from easy to extreme.

    python tools/osu_to_beatmap.py <beatmaps folder of ValEngine> <.osz, .zip, .7z or a folder of them> ...

Circles become taps; long sliders and spinners, holds; each end of a short slider, a tap. Only what falls on the beat stays, in the finest
division of it that a gun can follow, so that the pulse never fails. An .mp4 that is already there is not made again. Only maps of the osu! mode (not taiko, catch or mania). Needs Python 3.9 and ffmpeg in the PATH.
The songs belong to their artists: keep what you convert to yourself."""
import sys, re, io, zipfile, subprocess, tempfile, bisect
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
LEVELS = (  # gap: least time between orbs (s); pace: orbs per second; jump: farthest one = a + b * time, in heights of the screen
    dict(name="easy", gap=.45, pace=1.3, approach=1100, size=.100, perfect=90, late=250, jump=(.12, .8)),
    dict(name="normal", gap=.30, pace=2.2, approach=900, size=.090, perfect=80, late=220, jump=(.15, 1.0)),
    dict(name="hard", gap=.155, pace=3.4, approach=720, size=.080, perfect=65, late=180, jump=(.18, 1.1)),
    dict(name="insane", gap=.115, pace=5.0, approach=580, size=.070, perfect=55, late=150, jump=(.22, 1.5)),
    dict(name="extreme", gap=.115, pace=7.0, approach=480, size=.062, perfect=45, late=125, jump=(.28, 1.9)))
def parse(t):
    s = {}; k = None
    for l in t.replace("\r", "").split("\n"):
        if m := re.match(r"\[(\w+)\]", l): k = m[1]; s[k] = []
        elif k and l.strip() and not l.startswith("//"): s[k].append(l.strip())
    kv = lambda n: dict((a.strip(), b.strip()) for a, _, b in (l.partition(":") for l in s.get(n, [])))
    return s, kv("General"), kv("Metadata"), kv("Difficulty")
def notes(s, dif):
    sm = float(dif.get("SliderMultiplier", 1.4)); red = []; sv = []
    for l in s.get("TimingPoints", []):
        c = l.split(","); t, b = float(c[0]), float(c[1])
        if b > 0: red.append((t, b)); sv.append((t, 1.))
        else: sv.append((t, min(10, max(.1, -100 / b)) if b else 1.))
    red.sort(); sv.sort(key=lambda a: a[0]); r = []
    em = lambda L, t: L[max(0, bisect.bisect_right([a[0] for a in L], t + 1) - 1)][1]
    for l in s.get("HitObjects", []):
        c = l.split(","); x, y, t, k = float(c[0]), float(c[1]), float(c[2]), int(c[3]); d = 0
        if k & 2: d = float(c[7]) * int(c[6]) / (sm * 100 * em(sv, t)) * em(red, t)
        elif k & 8: d = float(c[5]) - t; x, y = 256, 192
        r.append((t / 1000, x, y, d / 1000 if d >= 450 else 0))
        if k & 2 and 0 < d < 450:  # a short slider: each of its ends is on a beat
            p = [tuple(map(float, q.split(":"))) for q in c[5].split("|")[1:]]; v = int(c[6]); ex, ey = p[-1]; D = ((ex - x) ** 2 + (ey - y) ** 2) ** .5 or 1; u = min(1, float(c[7]) / D); ex, ey = x + (ex - x) * u, y + (ey - y) * u
            for j in range(1, v + 1): r.append(((t + d * j / v) / 1000, *((ex, ey) if j % 2 else (x, y)), 0))
    r.sort(key=lambda n: n[0]); return red, r
STRAIGHT, TRIPLET = (1 / 4, 1 / 2, 1, 2, 4), (1 / 3, 2 / 3, 1, 2, 4)
def on_beat(r, red, gap, family):  # the notes in the finest division of the beat that is not faster than the gap
    o = []
    for n in r:
        t0, b = max((q for q in red if q[0] <= n[0] * 1000 + 2), default=red[0]); k = (n[0] * 1000 - t0) / b
        step = next((p for p in family if p * b >= gap * 1000 - 4), 4)
        if abs(k / step - round(k / step)) * step * b > 14: continue
        if o and n[0] - o[-1][0] < gap * .96: continue
        o.append(n)
    return o
def place(o, level):  # in the video; a jump too long for its time gets shorter, and notes almost together make a chain
    f = []
    for i, (t, x, y, d) in enumerate(o):
        x, y = .1 + x / 512 * .8, .12 + y / 384 * .76
        if f:
            a = f[-1]; g = t - a[0] - a[3]; dx, dy = (x - a[1]) * 16 / 9, y - a[2]; D = (dx * dx + dy * dy) ** .5; most = level["jump"][0] + level["jump"][1] * g
            if g < .15: most = min(most, .11)
            if D > most: x, y = a[1] + (x - a[1]) * most / D, a[2] + (y - a[2]) * most / D
        room = (o[i + 1][0] - t - .22) if i + 1 < len(o) else d; d = min(d, room, 2.4)
        f.append((t, min(.92, max(.08, x)), min(.9, max(.1, y)), d if d >= .45 else 0))
    return f
def pace(o): return len(o) / max(1, o[-1][0] - o[0][0]) if o else 0
def pick(maps, level):  # the difficulty of osu! that, on the beat, gets closest to the pace of the level
    return min(((M, on_beat(M[4], M[3], level["gap"], f)) for M in maps for f in (STRAIGHT, TRIPLET)), key=lambda q: abs(pace(q[1]) - level["pace"]))
def every_other(g, red):  # every whole beat stays; of what falls between them, only the one of every other beat
    o = []
    for n in g:
        t0, b = max((q for q in red if q[0] <= n[0] * 1000 + 2), default=red[0]); k = (n[0] * 1000 - t0) / b
        if abs(k - round(k)) < .15 or int(k // 1) % 2 == 0: o.append(n)
    return o
def levels(maps):  # with a fast beat, the hard level has every note of the insane one: then it leaves some out
    L = [pick(maps, v) for v in LEVELS]; (M, g), fewer = L[2], every_other(L[2][1], L[2][0][3])
    if len(g) > .9 * len(L[3][1]) and len(fewer) > 1.1 * len(L[1][1]): L[2] = M, fewer
    return L
def convert(name, z):
    maps = []
    for n in z.namelist():
        if n.lower().endswith(".osu"):
            s, g, m, d = parse(z.read(n).decode("utf-8-sig", "replace"))
            if g.get("Mode", "0") == "0" and s.get("TimingPoints"):
                red, r = notes(s, d)
                if red and len(r) > 20: maps.append((s, g, m, red, r))
    if not maps: return f"skipped, not of the osu! mode: {name}"
    s, g, m, _, _ = maps[0]; title = re.sub(r"\s+", " ", f"{m.get('Artist', '?')} - {m.get('Title', name)}"); folder = re.sub(r'[<>:"/\\|?*\x00-\x1f]', "", title)[:80].strip(" .") or "song"
    names = {n.lower().replace("\\", "/"): n for n in z.namelist()}; entry = lambda n: names.get(n.strip('"').lower().replace("\\", "/"))
    au = entry(g.get("AudioFilename", "")); ev = [l.split(",") for l in s.get("Events", [])]
    if not au: return f"no audio: {name}"
    bg = next((entry(c[2]) for c in ev if c[0] == "0" and len(c) > 2 and entry(c[2])), None); vd = next(((entry(c[2]), float(c[1])) for c in ev if c[0] in ("1", "Video") and len(c) > 2 and entry(c[2])), None)
    D = OUT / folder; D.mkdir(parents=True, exist_ok=True); mp4 = D / f"{folder}.mp4"
    if not mp4.exists():
        with tempfile.TemporaryDirectory() as T:
            def unpack(n, b): p = Path(T) / (b + Path(n).suffix.lower()); p.write_bytes(z.read(n)); return str(p)
            a = unpack(au, "audio"); q = "scale=1280:720:force_original_aspect_ratio=increase,crop=1280:720,eq=brightness=-0.18:saturation=0.8,fps=30,format=yuv420p"
            sources = ([["-itsoffset", str(vd[1] / 1000), "-i", unpack(vd[0], "video")]] if vd else []) + ([["-loop", "1", "-framerate", "30", "-i", unpack(bg, "picture")]] if bg else []) + [["-f", "lavfi", "-i", "color=0x101418:s=1280x720:r=30"]]
            for f in sources:  # the video of the map, or its picture, or a plain color
                x = subprocess.run(["ffmpeg", "-v", "error", "-y", *f, "-i", a, "-map", "0:v:0", "-map", "1:a:0", "-vf", q, "-c:v", "libx264", "-preset", "veryfast", "-crf", "27", "-g", "60", "-threads", "3", "-c:a", "aac", "-b:a", "192k", "-ar", "48000", "-shortest", "-movflags", "+faststart", str(mp4)], capture_output=True, text=True)
                if x.returncode == 0: break
            else: return f"ffmpeg failed: {name}: {x.stderr[-200:]}"
    said = []
    for v, ((_, _, _, red, _), g) in zip(LEVELS, levels(maps)):
        o = place(g, v); level = v["name"]
        L = ["VALBEAT1", f"title {title} ({level})", f"video {mp4.name}", f"approach {v['approach']}", f"size {v['size']}", f"perfect {v['perfect']}", f"late {v['late']}", f"bpm {min(400, max(20, 60000 / red[0][1])):.3f}", f"first_beat {max(0, red[0][0] / 1000):.3f}", "division 4"]
        for t, x, y, d in o: P = f"{t:.3f} {x:.4f} {y:.4f}"; L.append(f"hold {P} {d * 1000:.0f}" if d else f"tap {P}")
        (D / f"{folder} ({level}).beatmap").write_text("\n".join(L) + "\n", encoding="utf-8", newline="\n"); said.append(f"{level} {len(o)} orbs, {pace(o):.1f}/s")
    return f"ok: {title} | " + " | ".join(said)
def find(p):
    p = Path(p)
    if p.is_dir(): return [x for f in sorted(p.rglob("*")) if f.suffix.lower() in (".osz", ".zip", ".7z") for x in find(f)]
    if p.suffix.lower() == ".7z":
        with tempfile.TemporaryDirectory() as T: subprocess.run([r"C:\Windows\System32\tar.exe", "-xf", str(p), "-C", T], check=True); return [x for f in Path(T).rglob("*.osz") for x in find(f)]
    b = p.read_bytes(); z = zipfile.ZipFile(io.BytesIO(b)); d = [n for n in z.namelist() if n.lower().endswith(".osz")]
    return [(Path(n).stem, zipfile.ZipFile(io.BytesIO(z.read(n)))) for n in d] or [(p.stem, z)]
if __name__ == "__main__":
    for s in (sys.stdout, sys.stderr): s.reconfigure(encoding="utf-8", errors="replace")
    if len(sys.argv) < 3: sys.exit(__doc__)
    OUT = Path(sys.argv[1]); L = [x for a in sys.argv[2:] for x in find(a)]; print(len(L), "maps")
    def attempt(x):
        try: return convert(*x)
        except Exception as e: return f"error in {x[0]}: {e!r}"
    with ThreadPoolExecutor(3) as e:
        for r in e.map(attempt, L): print(r, flush=True)
