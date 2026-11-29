# Psi sounds, synthesised (no samples): whispers, phantom rush, phantom hit, heartbeat.
# Writes PsiZone/data/sounds/*.ogg (ffmpeg + libvorbis). The ambient hum psi_ambient.ogg comes from PSY_Emission.
import numpy as np, wave, subprocess, os, tempfile
SR = 44100
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "PsiZone", "data", "sounds")
rng = np.random.default_rng(11)


def t(sec):
    return np.arange(int(SR * sec)) / SR


def band(x, lo, hi):
    X = np.fft.rfft(x)
    f = np.fft.rfftfreq(len(x), 1 / SR)
    X[(f < lo) | (f > hi)] = 0
    return np.fft.irfft(X, len(x))


def env_ad(n, a, d):
    e = np.zeros(n); na = max(1, int(a * SR)); nd = max(1, min(n - na, int(d * SR)))
    e[:na] = np.linspace(0, 1, na); e[na:na + nd] = np.exp(-np.linspace(0, 6, nd))
    return e


def reverb(x, sec=1.2, mix=0.35):
    n = int(sec * SR)
    ir = rng.standard_normal(n) * np.exp(-np.linspace(0, 7, n))
    y = np.convolve(x, ir)[:len(x) + n]
    y = y / (np.abs(y).max() + 1e-9)
    out = np.zeros(len(y)); out[:len(x)] += x / (np.abs(x).max() + 1e-9)
    return (1 - mix) * out + mix * y


def save(name, x, gain=0.9):
    x = x / (np.abs(x).max() + 1e-9) * gain
    pcm = (np.clip(x, -1, 1) * 32767).astype(np.int16)
    tmp = os.path.join(tempfile.gettempdir(), "psizone_%s.wav" % name)
    with wave.open(tmp, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", tmp, "-c:a", "libvorbis", "-q:a", "5",
                    os.path.join(OUT, name + ".ogg")], check=True)
    os.remove(tmp)


def whisper(seed, sec=2.6):
    r = np.random.default_rng(seed)
    n = int(SR * sec)
    x = np.zeros(n)
    pos = int(0.1 * SR)
    while pos < n - int(0.3 * SR):
        syl = r.uniform(0.08, 0.22)
        m = int(syl * SR)
        noise = r.standard_normal(m)
        # two formants of a breathy vowel / sibilant
        f1 = r.uniform(500, 1100); f2 = r.uniform(1600, 3200)
        s = band(noise, f1 * 0.8, f1 * 1.25) * 0.8 + band(noise, f2 * 0.85, f2 * 1.2)
        if r.random() < 0.35:
            s += band(noise, 4500, 9000) * 1.4      # "s" / "sh"
        e = np.sin(np.linspace(0, np.pi, m)) ** 1.5
        x[pos:pos + m] += s * e * r.uniform(0.5, 1.0)
        pos += m + int(r.uniform(0.02, 0.12) * SR)
    # it drifts, comes from nowhere
    x *= 0.6 + 0.4 * np.sin(2 * np.pi * r.uniform(0.3, 0.8) * t(sec))
    x = reverb(x, 1.6, 0.5)
    fade = np.ones(len(x)); k = int(0.3 * SR); fade[-k:] = np.linspace(1, 0, k)
    return x * fade


def rush(seed, sec=2.2):
    r = np.random.default_rng(seed)
    x = t(sec); n = len(x)
    k = x / sec
    noise = r.standard_normal(n)
    # whoosh: band rising with the approach
    w = np.zeros(n); step = 2048
    for i in range(0, n, step):
        c = 300 + 2500 * k[min(i, n - 1)] ** 2
        w[i:i + step] = band(noise[i:i + step], c * 0.6, c * 1.6)
    # growl: low saw with jitter
    f = 70 + 40 * k + 8 * np.sin(2 * np.pi * 9 * x)
    ph = 2 * np.cumsum(f) / SR
    growl = np.tanh(3 * (2 * (ph % 1) - 1)) * (0.3 + 0.7 * k)
    growl = band(growl, 40, 1200)
    # a high wail on top
    wail = np.sin(2 * np.pi * np.cumsum(500 + 700 * k ** 1.5 + 30 * np.sin(2 * np.pi * 6 * x)) / SR) * k ** 2 * 0.25
    y = w * (k ** 1.2) * 1.2 + growl * 0.6 + wail
    y *= np.minimum(1, x / 0.15)
    return reverb(y, 0.8, 0.25)


def hit():
    sec = 1.4; x = t(sec); n = len(x)
    thump = np.sin(2 * np.pi * (90 * np.exp(-x * 6) + 35) * x) * env_ad(n, 0.002, 0.5)
    crack = band(rng.standard_normal(n), 800, 7000) * env_ad(n, 0.001, 0.12)
    f = 1800 * np.exp(-x * 2.5) + 300
    scream = np.tanh(4 * np.sin(2 * np.pi * np.cumsum(f + 60 * np.sin(2 * np.pi * 23 * x)) / SR)) * env_ad(n, 0.01, 0.9) * 0.35
    ring = np.sin(2 * np.pi * 3100 * x) * env_ad(n, 0.005, 1.3) * 0.15     # tinnitus
    return reverb(thump * 1.2 + crack * 0.6 + scream + ring, 1.0, 0.3)


def heartbeat():
    sec = 0.62; x = t(sec); n = len(x)
    def beat(at, amp, f0):
        y = np.zeros(n); s = int(at * SR); m = n - s
        tt = np.arange(m) / SR
        y[s:] = np.sin(2 * np.pi * (f0 * np.exp(-tt * 8) + 30) * tt) * np.exp(-tt * 22) * amp
        return y
    y = beat(0.0, 1.0, 70) + beat(0.17, 0.7, 60)
    return band(y, 20, 400)


os.makedirs(OUT, exist_ok=True)
for i, sd in enumerate((3, 17, 42)):
    save("psi_whisper%d" % (i + 1), whisper(sd), 0.7)
save("psi_phantom_rush1", rush(5), 0.9)
save("psi_phantom_rush2", rush(9, 1.8), 0.9)
save("psi_phantom_hit", hit(), 0.95)
save("psi_heartbeat", heartbeat(), 0.95)
print("ok")
