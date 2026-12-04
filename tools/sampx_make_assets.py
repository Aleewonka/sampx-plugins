import math, random, struct, sys, wave
from pathlib import Path

RATE = 44100
out = Path(sys.argv[1])
gta = Path(sys.argv[2])


def write_wav(name, samples):
    with wave.open(str(out / name), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32000)) for s in samples))


def tone(freq, seconds, amp=0.5, decay=0.0):
    n = int(RATE * seconds)
    return [amp * math.sin(2 * math.pi * freq * i / RATE) * math.exp(-decay * i / RATE) for i in range(n)]


def chime():
    a = tone(880, 0.25, 0.5, 6)
    b = tone(1318.5, 0.45, 0.5, 5)
    return a + b


def alarm():
    n = int(RATE * 2.0)
    phase, s = 0.0, []
    for i in range(n):
        t = i / RATE
        freq = 650 + 350 * (0.5 - 0.5 * math.cos(2 * math.pi * t / 2.0))
        phase += 2 * math.pi * freq / RATE
        s.append(0.45 * (1 if math.sin(phase) > 0 else -1) * 0.6 + 0.2 * math.sin(phase))
    return s


def radio():
    notes = [523.25, 659.25, 783.99, 659.25, 587.33, 698.46, 880.0, 698.46]
    s = []
    for f in notes:
        n = int(RATE * 0.5)
        for i in range(n):
            t = i / RATE
            env = min(1.0, t * 40) * math.exp(-3 * t)
            s.append(0.35 * env * (math.sin(2 * math.pi * f * t) + 0.3 * math.sin(4 * math.pi * f * t)))
    return s


def engine():
    n = int(RATE * 1.0)
    base = 55.0
    s = []
    for i in range(n):
        t = i / RATE
        v = 0.0
        for k in range(1, 9):
            v += math.sin(2 * math.pi * base * k * t) / k
        v *= 0.8 + 0.2 * math.sin(2 * math.pi * base / 2 * t)
        s.append(0.3 * v)
    return s


def gunshot():
    random.seed(7)
    n = int(RATE * 0.6)
    s, low = [], 0.0
    for i in range(n):
        t = i / RATE
        noise = random.uniform(-1, 1)
        low += (noise - low) * 0.15
        s.append((0.9 * noise * math.exp(-40 * t) + 0.8 * low * math.exp(-8 * t)) + 0.5 * math.sin(2 * math.pi * 70 * t) * math.exp(-12 * t))
    return s


def crimson_timecyc():
    src = (gta / "data" / "timecyc.dat").read_text(encoding="latin-1").splitlines()
    lines = []
    for line in src:
        stripped = line.strip()
        if not stripped or stripped.startswith("//"):
            lines.append(line)
            continue
        v = stripped.split()
        if len(v) < 51:
            lines.append(line)
            continue
        def tint(i, keep):
            r, g, b = (float(v[i + k]) for k in range(3))
            lum = max(r, g, b)
            v[i], v[i + 1], v[i + 2] = str(int(min(255, lum * keep))), str(int(g * 0.25)), str(int(b * 0.2))
        for idx in (9, 12, 30, 33):
            tint(idx, 1.0)
        v[40], v[41], v[42], v[43] = "90", "200", "30", "30"
        lines.append(" ".join(v))
    (out / "tc_crimson.dat").write_text("\n".join(lines) + "\n", encoding="latin-1")


write_wav("sx_chime.wav", chime())
write_wav("sx_alarm.wav", alarm())
write_wav("sx_radio.wav", radio())
write_wav("sx_engine.wav", engine())
write_wav("sx_gunshot.wav", gunshot())
crimson_timecyc()
print("assets written")
