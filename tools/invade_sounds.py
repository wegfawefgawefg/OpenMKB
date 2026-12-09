#!/usr/bin/env python3
# Builds assets/sounds/invade's four WAVs (see its CREDITS.txt): CC0 Freesound pieces layered with
# synthesis, then two-pass ffmpeg loudnorm to the loudness and peak the game was tuned for.
#   tools/invade_sounds.py WORKDIR [OUTDIR]
# WORKDIR/src/ID.wav are the Freesound pieces as mono 48 kHz (fetched with the freesound CLI and ffmpeg
# when missing); OUTDIR defaults to WORKDIR/final. Needs numpy, scipy, ffmpeg.
import json
import os
import subprocess
import sys
import numpy as np
import scipy.io.wavfile as wav
from scipy import signal

R = 48000
rng = np.random.default_rng(7)
here = sys.argv[1]
final = sys.argv[2] if len(sys.argv) > 2 else f"{here}/final"
pieces = [383903, 825791, 519358, 856169, 181889, 569356, 879271, 271370]


def load(id_):
    r, x = wav.read(f"{here}/src/{id_}.wav")
    x = x.astype(np.float64)
    return x / (np.max(np.abs(x)) + 1e-12)


def resample(x, factor):
    # factor < 1 lowers pitch and lengthens
    n = int(len(x) / factor)
    return signal.resample_poly(x, n, len(x)) if n < 2_000_000 else x


def pitch(x, factor):
    from fractions import Fraction
    f = Fraction(factor).limit_denominator(100)
    return signal.resample_poly(x, f.denominator, f.numerator)


def t(seconds):
    return np.arange(int(seconds * R)) / R


def place(buf, x, at, gain=1.0):
    i = int(at * R)
    if i < 0:
        x, i = x[-i:], 0
    n = min(len(x), len(buf) - i)
    buf[i:i + n] += gain * x[:n]


def lowpass(x, hz, order=4):
    sos = signal.butter(order, hz, "low", fs=R, output="sos")
    return signal.sosfilt(sos, x)


def highpass(x, hz, order=2):
    sos = signal.butter(order, hz, "high", fs=R, output="sos")
    return signal.sosfilt(sos, x)


def bandpass(x, lo, hi, order=2):
    sos = signal.butter(order, [lo, hi], "band", fs=R, output="sos")
    return signal.sosfilt(sos, x)


def reverb(x, seconds, decay, wet, tone=5000):
    n = int(seconds * R)
    ir = rng.standard_normal(n) * np.exp(-np.arange(n) / R / decay)
    ir = lowpass(ir, tone)
    ir[: int(0.012 * R)] *= np.linspace(0, 1, int(0.012 * R))
    ir /= np.sqrt(np.sum(ir ** 2))
    y = signal.fftconvolve(x, ir)[: len(x)]
    return (1 - wet) * x + wet * y * (np.max(np.abs(x)) / (np.max(np.abs(y)) + 1e-12))


def fade(x, fin, fout):
    a, b = int(fin * R), int(fout * R)
    if a:
        x[:a] *= np.linspace(0, 1, a) ** 2
    if b:
        x[-b:] *= np.linspace(1, 0, b) ** 2
    return x


def bell(freq, dur, partials=((0.5, 0.6, 1.0), (1.0, 1.0, 0.7), (1.19, 0.5, 0.5), (1.56, 0.4, 0.35),
                              (2.0, 0.35, 0.3), (2.51, 0.25, 0.22), (3.01, 0.15, 0.16), (4.17, 0.1, 0.1))):
    # inharmonic struck bell: (ratio, amplitude, decay share)
    tt = t(dur)
    y = np.zeros_like(tt)
    for ratio, amp, life in partials:
        f = freq * ratio
        beat = 1 + 0.25 * np.sin(2 * np.pi * (0.7 + ratio * 0.3) * tt)
        y += amp * beat * np.sin(2 * np.pi * f * tt + rng.uniform(0, 6)) * np.exp(-tt / (dur * life * 0.35))
    y[: int(0.004 * R)] *= np.linspace(0, 1, int(0.004 * R))
    return y


def drone(freqs, dur, detune=0.004, bright=6):
    # several slightly detuned sawish voices per note, slow beating
    tt = t(dur)
    y = np.zeros_like(tt)
    for f in freqs:
        for d in (-detune, 0.0, detune):
            ff = f * (1 + d)
            for h in range(1, bright + 1):
                y += np.sin(2 * np.pi * ff * h * tt + rng.uniform(0, 6)) / h ** 1.4
    return y


def out(name, x):
    x = x / (np.max(np.abs(x)) + 1e-12) * 0.89
    wav.write(f"{here}/out/{name}.wav", R, x.astype(np.float32))


# ---- invaded: a breath of reversed cymbal and reversed bell draws in, then a low buried hit with a
# gong an octave down and a dissonant (tritone) low drone that beats and sinks
def invaded():
    total = 6.0
    buf = np.zeros(int(total * R))
    hit = 1.35
    cym = load(383903)
    cym = cym[int(6.9 * R): int(8.6 * R)]  # the last of the reversed swell, peaking at its end
    cym = lowpass(pitch(cym, 0.75), 3500)
    cym = fade(cym, 0.6, 0.05)
    place(buf, cym, hit - len(cym) / R + 0.02, 0.5)
    rb = bell(196.0, 2.0)[::-1].copy()  # reversed bell, swelling into the hit
    rb = fade(rb[-int(1.3 * R):].copy(), 0.8, 0.02)
    place(buf, lowpass(rb, 2500), hit - len(rb) / R, 0.35)
    boom = load(825791)
    place(buf, boom, hit, 1.0)
    gong = pitch(load(519358), 0.84)
    place(buf, lowpass(gong, 1800), hit, 0.75)
    dr = drone([55.0, 77.78, 58.27], 4.7, detune=0.006)
    tt = t(4.7)
    dr *= np.exp(-tt / 1.9) * (1 - np.exp(-tt / 0.03))
    dr = lowpass(dr, 900)
    # the drone sinks a little as it dies: read it slowly
    place(buf, dr / np.max(np.abs(dr)), hit, 0.45)
    # a struck metallic glint on top, short
    glint = highpass(bell(880.0, 2.5, ((1.0, 1.0, 0.5), (2.76, 0.6, 0.3), (5.4, 0.35, 0.2), (8.93, 0.2, 0.1))), 600)
    place(buf, glint, hit, 0.12)
    buf = reverb(buf, 3.5, 1.1, 0.35, 4000)
    buf = highpass(buf, 28)
    out("invaded", fade(buf, 0.0, 0.8))


# ---- phantom: the red smoke; a ghostly breeze and a reversed breath swell together, with a cloud of
# high inharmonic glimmers flickering in and out and a filtered noise breath sweeping up and back down
def phantom():
    total = 3.7
    buf = np.zeros(int(total * R))
    ghost = load(856169)  # peaks around 1.2 s
    place(buf, ghost, 0.25, 0.7)
    breath = pitch(load(181889), 0.9)  # peaks near its end (~1.75 s at 0.9)
    place(buf, lowpass(breath, 6000), 0.0, 0.6)
    tt = t(total)
    env = np.interp(tt, [0, 0.4, 1.5, 2.2, total], [0, 0.35, 1.0, 0.45, 0.0])
    sh = np.zeros_like(tt)
    for _ in range(14):
        f = rng.uniform(1300, 3600)
        rate = rng.uniform(5, 14)
        flick = np.clip(np.sin(2 * np.pi * rate * tt + rng.uniform(0, 6)), 0, None) ** 3
        sh += np.sin(2 * np.pi * f * tt * (1 + 0.004 * np.sin(2 * np.pi * 0.8 * tt))) * flick
    place(buf, sh / np.max(np.abs(sh)) * env, 0.0, 0.18)
    # noise breath with a moving band
    noise = rng.standard_normal(len(tt))
    centre = np.interp(tt, [0, 1.5, total], [500, 2600, 700])
    y = np.zeros_like(tt)
    step = 2400
    for i in range(0, len(tt), step):
        c = centre[i]
        seg = bandpass(noise[max(0, i - 4800): i + step], c * 0.6, c * 1.5)[-min(step, len(tt) - i):]
        y[i: i + len(seg)] = seg
    place(buf, y / np.max(np.abs(y)) * env, 0.0, 0.3)
    # a low red hum underneath
    hum = drone([73.42, 110.0], total, detune=0.01, bright=3)
    place(buf, lowpass(hum / np.max(np.abs(hum)), 400) * env, 0.0, 0.12)
    buf = reverb(buf, 2.5, 0.8, 0.4, 7000)
    buf = highpass(buf, 40)
    out("phantom", fade(buf, 0.02, 0.4))


# ---- you died: a church bell an octave and a bit down, struck twice like a funeral toll (the second
# fainter), each with a low gong under it, over a dark minor drone and sub that close the door
def you_died():
    total = 8.1
    buf = np.zeros(int(total * R))
    bellx = lowpass(pitch(load(569356), 0.56), 2400)
    gong = pitch(load(879271), 0.9)
    for at, g in ((0.05, 1.0), (3.9, 0.55)):
        place(buf, bellx, at, 0.8 * g)
        place(buf, gong, at, 0.6 * g)
        sub = np.sin(2 * np.pi * 41.2 * t(3.5) * (1 - 0.02 * t(3.5) / 3.5)) * np.exp(-t(3.5) / 1.2)
        sub[: 200] *= np.linspace(0, 1, 200)
        place(buf, sub, at, 0.5 * g)
    tt = t(total)
    dr = drone([36.71, 55.0, 87.31], total, detune=0.005, bright=5)
    dr = lowpass(dr / np.max(np.abs(dr)), 500)
    env = np.interp(tt, [0, 0.8, 4.5, total], [0, 0.25, 0.35, 0.0])
    place(buf, dr * env, 0.0, 1.0)
    buf = reverb(buf, 5.0, 1.8, 0.4, 3000)
    buf = highpass(buf, 25)
    out("you-died", fade(buf, 0.0, 1.5))


# ---- defeated: a reversed singing bowl and a swelling brassy chord (D major with a raised fourth, G#,
# for the eerie lift) that opens its filter as it rises, then the bowl struck forward at the top
def defeated():
    total = 2.85
    buf = np.zeros(int(total * R))
    top = 1.0
    bowl = pitch(load(271370), 0.8)
    rev = bowl[: int(1.6 * R)][::-1].copy()
    rev = fade(rev[-int(top * R):].copy(), 0.4, 0.0)
    place(buf, highpass(rev, 300), 0.0, 0.6)
    place(buf, bowl, top, 1.4)
    tt = t(total)
    notes = [73.42, 146.83, 220.0, 293.66, 369.99, 415.30, 587.33]
    y = np.zeros_like(tt)
    for k, f in enumerate(notes):
        for d in (-0.003, 0.0, 0.003):
            vib = 1 + 0.003 * np.sin(2 * np.pi * 5.2 * tt + k)
            ph = 2 * np.cumsum(np.pi * f * (1 + d) * vib) / R
            for h in range(1, 9):
                y += np.sin(h * ph) / h * (0.7 if f == 415.30 else 1.0)
    env = np.interp(tt, [0, top, top + 0.35, total], [0, 1.0, 0.75, 0.0]) ** 1.3
    # filter opens with the swell: blend a dark and a bright copy
    dark, bright = lowpass(y, 500), lowpass(y, 4500)
    mix = np.interp(tt, [0, top, total], [0, 1, 0.3])
    pad = (dark * (1 - mix) + bright * mix) * env
    place(buf, pad / np.max(np.abs(pad)), 0.0, 0.4)
    # a soft low thump at the top
    th = np.sin(2 * np.pi * 55 * t(1.2)) * np.exp(-t(1.2) / 0.35)
    place(buf, th, top, 0.6)
    buf = reverb(buf, 3.0, 1.0, 0.4, 6000)
    buf = highpass(buf, 35)
    out("defeated", fade(buf, 0.0, 0.5))


def fetch():
    os.makedirs(f"{here}/src", exist_ok=True)
    os.makedirs(f"{here}/out", exist_ok=True)
    for id_ in pieces:
        if os.path.exists(f"{here}/src/{id_}.wav"):
            continue
        subprocess.run(["freesound", "get", str(id_), "-o", f"{here}/dl"], check=True)
        got = next(f for f in os.listdir(f"{here}/dl") if f.startswith(f"{id_}_"))
        subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", f"{here}/dl/{got}", "-ac", "1", "-ar", "48000",
                        "-c:a", "pcm_f32le", f"{here}/src/{id_}.wav"], check=True)


# integrated loudness (LUFS) and true peak (dBTP) of the clips these replaced
targets = {"invaded": (-20.4, -5.7), "phantom": (-17.2, -3.7), "you-died": (-22.0, -6.0), "defeated": (-22.9, -6.9)}


def normalise(name):
    lufs, peak = targets[name]
    base = f"loudnorm=I={lufs}:TP={peak}:LRA=11"
    run = subprocess.run(["ffmpeg", "-nostats", "-i", f"{here}/out/{name}.wav", "-af", base + ":print_format=json",
                          "-f", "null", "-"], capture_output=True, text=True, check=True)
    m = json.loads(run.stderr[run.stderr.rindex("{"):])
    measured = (f":measured_I={m['input_i']}:measured_TP={m['input_tp']}:measured_LRA={m['input_lra']}"
                f":measured_thresh={m['input_thresh']}:offset={m['target_offset']}:linear=true")
    os.makedirs(final, exist_ok=True)
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-i", f"{here}/out/{name}.wav", "-af",
                    base + measured + ",aresample=48000", "-ac", "1", "-ar", "48000", "-c:a", "pcm_s16le",
                    f"{final}/{name}.wav"], check=True)


fetch()
invaded()
phantom()
you_died()
defeated()
for name in targets:
    normalise(name)
