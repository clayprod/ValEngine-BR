"""Turns osu! beatmaps into songs of the rhythm mode: each one becomes a folder with its .mp4 and two beatmaps, easy and hard.

    python tools/osu_to_beatmap.py <beatmaps folder of ValEngine> <.osz, .zip, .7z or a folder of them> ...

Circles become taps; sliders and spinners, holds when they are long enough to shoot at. Notes too close for a gun are left out, the
ones off the beat first. Only maps of the osu! mode (not taiko, catch or mania). Needs Python 3.9 and ffmpeg in the PATH.
The songs belong to their artists: keep what you convert to yourself."""
import sys, re, io, zipfile, subprocess, tempfile, bisect
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
LEVELS = (("easy", .60, 1100, .095), ("hard", .33, 800, .08))  # least time between orbs (s), approach (ms), size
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
        r.append((t / 1000, x, y, d / 1000))
    return red, r
def thin(r, gap, red):  # of two notes too close, the one on the beat stays
    def strength(t):
        t0, b = max((q for q in red if q[0] <= t * 1000 + 1), default=red[0]); f = ((t * 1000 - t0) / b) % 1; f = min(f, 1 - f); return 2 if f < .06 else 1 if abs(f - .5) < .06 else 0
    o = []
    for n in r:
        if o and n[0] - o[-1][0] < gap * .97:
            if strength(n[0]) > strength(o[-1][0]) and (len(o) < 2 or n[0] - o[-2][0] >= gap * .97): o[-1] = n
        else: o.append(n)
    f = []
    for i, (t, x, y, d) in enumerate(o):
        room = (o[i + 1][0] - t - .3) if i + 1 < len(o) else d; d = min(d, room, 2.4); f.append((t, x, y, d if d >= .4 else 0))
    return f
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
    with tempfile.TemporaryDirectory() as T:
        def unpack(n, b): p = Path(T) / (b + Path(n).suffix.lower()); p.write_bytes(z.read(n)); return str(p)
        a = unpack(au, "audio"); q = "scale=1280:720:force_original_aspect_ratio=increase,crop=1280:720,eq=brightness=-0.18:saturation=0.8,fps=30,format=yuv420p"
        sources = ([["-itsoffset", str(vd[1] / 1000), "-i", unpack(vd[0], "video")]] if vd else []) + ([["-loop", "1", "-framerate", "30", "-i", unpack(bg, "picture")]] if bg else []) + [["-f", "lavfi", "-i", "color=0x101418:s=1280x720:r=30"]]
        for f in sources:  # the video of the map, or its picture, or a plain color
            x = subprocess.run(["ffmpeg", "-v", "error", "-y", *f, "-i", a, "-map", "0:v:0", "-map", "1:a:0", "-vf", q, "-c:v", "libx264", "-preset", "veryfast", "-crf", "27", "-g", "60", "-threads", "3", "-c:a", "aac", "-b:a", "192k", "-ar", "48000", "-shortest", "-movflags", "+faststart", str(mp4)], capture_output=True, text=True)
            if x.returncode == 0: break
        else: return f"ffmpeg failed: {name}: {x.stderr[-200:]}"
    said = []
    for level, gap, ap, size in LEVELS:
        pace = lambda M: len(M[4]) / max(1, M[4][-1][0] - M[4][0][0]); _, _, _, red, r = min(maps, key=lambda M: abs(pace(M) - .8 / gap)); o = thin(r, gap, red)
        L = ["VALBEAT1", f"title {title} ({level})", f"video {mp4.name}", f"approach {ap}", f"size {size}", "perfect 80", "late 250", f"bpm {min(400, max(20, 60000 / red[0][1])):.3f}", f"first_beat {max(0, red[0][0] / 1000):.3f}", "division 2"]
        for t, x, y, d in o: P = f"{t:.3f} {min(.92, max(.08, .1 + x / 512 * .8)):.4f} {min(.9, max(.1, .12 + y / 384 * .76)):.4f}"; L.append(f"hold {P} {d * 1000:.0f}" if d else f"tap {P}")
        (D / f"{folder} ({level}).beatmap").write_text("\n".join(L) + "\n", encoding="utf-8", newline="\n"); said.append(f"{level} {len(o)} orbs, {pace((0, 0, 0, 0, o)):.1f}/s")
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
