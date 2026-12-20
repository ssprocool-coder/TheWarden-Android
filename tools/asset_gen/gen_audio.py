#!/usr/bin/env python3
"""TheWarden - procedural audio generator (original synthesis, no samples).
22050 Hz / mono / 16-bit PCM WAV, loops are seamless (cross-faded)."""
import sys, os, wave
import numpy as np
from scipy.signal import butter, lfilter
OUT = sys.argv[1] if len(sys.argv) > 1 else "../../assets"
SR = 22050
R = np.random.default_rng(666)
def t(d): return np.arange(int(SR * d)) / SR
def noise(d): return R.standard_normal(int(SR * d))
def lp(x, f, o=2): b, a = butter(o, min(f, SR * .49) / (SR / 2)); return lfilter(b, a, x)
def hp(x, f, o=2): b, a = butter(o, f / (SR / 2), "high"); return lfilter(b, a, x)
def bp(x, f0, f1, o=2): b, a = butter(o, [f0 / (SR / 2), min(f1, SR * .49) / (SR / 2)], "band"); return lfilter(b, a, x)
def sine(f, d, ph=0): return np.sin(2 * np.pi * f * t(d) + ph)
def env(n, a=.005, r=.05, shape=1.0):
    e = np.ones(n); na, nr = int(a * SR), int(r * SR)
    if na: e[:na] = np.linspace(0, 1, na)
    if nr: e[-nr:] *= np.linspace(1, 0, nr)
    return e
def decay(d, k): return np.exp(-t(d) * k)
def norm(x, peak=.8): return x / (np.max(np.abs(x)) + 1e-9) * peak
def loopify(x, xf=.5):
    n = int(xf * SR); head, tail = x[:n].copy(), x[-n:].copy(); w = np.linspace(0, 1, n)
    y = x[:-n].copy(); y[:n] = head * w + tail * (1 - w); return y
def save(name, x, peak=.8):
    x = norm(x, peak); p = os.path.join(OUT, "audio", name + ".wav"); os.makedirs(os.path.dirname(p), exist_ok=True)
    with wave.open(p, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype("<i2").tobytes())
    return os.path.getsize(p)
def place(buf, snd, at): i = int(at * SR); n = min(len(snd), len(buf) - i); buf[i:i + n] += snd[:n]

# ---- ambience
def amb_school_night():
    d = 10; n = int(SR * d)
    wind = lp(noise(d), 300) * (.5 + .5 * lp(noise(d), 1.2) * 12)
    drone = .5 * sine(55, d) + .3 * sine(82.4, d) * (.6 + .4 * sine(.13, d)) + .15 * sine(110.5, d)
    hum = .06 * sine(50, d) + .03 * sine(100, d) + .02 * sine(150, d)
    x = .5 * wind + .35 * drone + hum
    for k in range(4):                                 # far-off creaks / knocks
        at = R.uniform(1, d - 2); c = bp(noise(.6), 200, 700) * decay(.6, 6) * env(int(SR * .6), .02, .2)
        place(x, c * .25, at)
    return loopify(x)
def amb_underground():
    d = 10; x = lp(noise(d), 120) * 1.4 + .35 * sine(38, d) + .22 * sine(41.5, d) * (.5 + .5 * sine(.2, d))
    x += .25 * lp(noise(d), 700) * (.3 + .7 * np.clip(sine(.35, d), 0, 1))
    for k in range(10):                                # pipe clanks + drips
        at = R.uniform(.5, d - 1.5); f = R.uniform(300, 900)
        c = (sine(f, .8) + .5 * sine(f * 2.76, .8)) * decay(.8, 7); place(x, c * .08, at)
    for k in range(5):
        at = R.uniform(.5, d - 1); f = R.uniform(1200, 2000); dr = sine(f, .12) * decay(.12, 40) ; place(x, dr * .07, at)
    return loopify(x)
def music_menu():
    d = 15; x = np.zeros(int(SR * d))
    chords = [(110, 130.8, 164.8), (98, 116.5, 146.8), (87.3, 103.8, 130.8), (98, 123.5, 146.8)]   # slow Am - Gm - Fm - G
    for i, ch in enumerate(chords):
        seg = 5.0
        pad = sum(sine(f, seg) * (.6 + .4 * sine(.5 + i * .1, seg)) + .3 * sine(f * 2.005, seg) for f in ch)
        pad *= env(int(SR * seg), 1.2, 1.6); place(x, pad * .3, i * seg - (.8 if i else 0) + 0)
    for k in range(9):                                # sparse music-box bell notes (minor scale)
        f = [440, 523.3, 659.3, 392, 349.2, 587.3][R.integers(0, 6)] * .5
        b = (sine(f, 2) + .4 * sine(f * 2.7, 2) + .2 * sine(f * 5.4, 2)) * decay(2, 2.2); place(x, b * .16, 1 + k * 1.55 + R.uniform(0, .2))
    x += .1 * lp(noise(d), 400)
    return loopify(x, 1.0)
def music_chase():
    d = 9.6; x = np.zeros(int(SR * d)); bpm = 125; beat = 60 / bpm
    for k in range(int(d / beat * 2)):                  # pulsing bass 8ths
        f = [55, 55, 58.3, 55, 51.9, 55, 61.7, 55][k % 8]; at = k * beat / 2
        b = (sine(f, .25) + .5 * sine(f * 2, .25)) * decay(.25, 9); place(x, b * .5, at)
    for k in range(int(d / beat)):                      # kick
        kk = sine(60 * np.exp(-t(.2) * 12) + 40, .2) * decay(.2, 14); place(x, kk * .8, k * beat)
    for k in range(0, int(d / beat), 4):                # dissonant string stabs
        st = (sine(466, 1.2) + sine(493.9, 1.2) + sine(698, 1.2)) * decay(1.2, 2.6) * (.7 + .3 * sine(7, 1.2)); place(x, st * .12, k * beat + beat * 1.5)
    hat = hp(noise(.05), 6000) * decay(.05, 70)
    for k in range(int(d / beat * 2)): place(x, hat * .18, k * beat / 2 + beat / 4)
    return loopify(x, .15)
def heartbeat():
    x = np.zeros(int(SR * 1.0))
    for at, g in ((0, 1), (.28, .7)):
        h = sine(55, .22) * decay(.22, 16) + .4 * sine(38, .22) * decay(.22, 10); place(x, h * g, at)
    return x
# ---- one-shots
def footstep_wood():
    x = lp(noise(.22), 900) * decay(.22, 28) + .6 * sine(110, .22) * decay(.22, 30) + .15 * bp(noise(.22), 1500, 3500) * decay(.22, 60); return x
def footstep_concrete():
    x = hp(lp(noise(.2), 3500), 400) * decay(.2, 35) + .35 * sine(150, .2) * decay(.2, 40); return x
def granny_walk():
    x = lp(noise(.3), 600) * decay(.3, 14) * (1 + .5 * sine(9, .3)) + .5 * sine(80, .3) * decay(.3, 14) + .2 * bp(noise(.3), 2000, 4000) * decay(.3, 30)
    return x
def granny_alert():                                   # rasping screech/growl
    d = 1.1; tt = t(d); f = 260 + 340 * np.clip(tt / .35, 0, 1) - 120 * np.clip((tt - .5) / .6, 0, 1)
    ph = 2 * np.pi * np.cumsum(f) / SR; x = np.sin(ph) + .5 * np.sin(2 * ph + 1) + .3 * np.sign(np.sin(3.03 * ph))
    x = x * (.7 + .3 * np.sin(2 * np.pi * 38 * tt)) + .6 * bp(noise(d), 1200, 3800); return x * env(len(tt), .03, .35)
def bat_swing():
    d = .45; x = bp(noise(d), 300, 2500) * np.sin(np.pi * np.clip(t(d) / d, 0, 1)) ** 1.5; return x
def player_hit():
    d = .5; x = lp(noise(d), 500) * decay(d, 9) + 1.0 * sine(70, d) * decay(d, 10) + .3 * bp(noise(d), 1500, 4000) * decay(d, 40); return x
def player_faint():
    d = 1.6; f = 220 * np.exp(-t(d) * 1.4); x = np.sin(2 * np.pi * np.cumsum(f) / SR) * decay(d, 1.6) + lp(noise(d), 300) * decay(d, 4); return x
def door_open():
    d = .9; tt = t(d); f = 90 + 70 * np.sin(tt * 6) * (1 - tt / d) + 60 * tt
    cr = np.sin(2 * np.pi * np.cumsum(f * (1 + .15 * lp(noise(d), 30))) / SR) * (.4 + .6 * np.abs(lp(noise(d), 20) * 8)) * env(len(tt), .02, .3)
    thud = lp(noise(.2), 300) * decay(.2, 25); x = cr * .7 + bp(noise(d), 500, 2500) * .08 * env(len(tt), .1, .4); place(x, thud * .8, .0); return x
def door_locked():
    x = np.zeros(int(SR * .5))
    for at in (0, .12, .24): c = (bp(noise(.08), 800, 4000) + .6 * sine(420, .08)) * decay(.08, 45); place(x, c, at)
    return x
def door_creak():
    d = 1.4; tt = t(d); f = 180 + 260 * np.sin(np.pi * tt / d) ** 2 + 30 * lp(noise(d), 12) * 10
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) + .5 * np.sin(4 * np.pi * np.cumsum(f) / SR); x *= (.5 + .5 * np.abs(lp(noise(d), 18) * 10)); return x * env(len(tt), .1, .5)
def puzzle_success():
    x = np.zeros(int(SR * 1.2))
    for k, f in enumerate((523.3, 659.3, 784, 1046.5)): place(x, (sine(f, .9) + .3 * sine(f * 2, .9)) * decay(.9, 4), k * .1)
    return x
def puzzle_fail():
    d = .5; x = (np.sign(sine(110, d)) * .6 + np.sign(sine(116, d)) * .6) * env(int(SR * d), .005, .15); return lp(x, 1500)
def switch_click():
    return bp(noise(.06), 1500, 6000) * decay(.06, 90) + .4 * sine(900, .06) * decay(.06, 70)
def generator_start():
    d = 3.0; tt = t(d); f = 20 + 40 * (1 - np.exp(-tt * 1.3)); ph = 2 * np.pi * np.cumsum(f) / SR
    x = np.sign(np.sin(ph)) * .4 + np.sin(ph * 2) * .3 + lp(noise(d), 400) * .4 * (.5 + .5 * np.sin(tt * 30)); return x * np.clip(tt / .4, 0, 1) * (np.clip(1.0 - (tt - 2.7) / .3, 0, 1))
def police_siren():
    d = 3.0; tt = t(d); f = 700 + 300 * np.sign(np.sin(2 * np.pi * 1.0 * tt)) * 0 + 300 * np.sin(2 * np.pi * .9 * tt) ; x = np.sign(np.sin(2 * np.pi * np.cumsum(f) / SR)) * .5 + np.sin(2 * np.pi * np.cumsum(f) / SR) * .5
    return lp(x, 3000) * env(len(tt), .2, .6)
def student_cry():
    d = 1.4; tt = t(d); f = 420 + 120 * np.sin(2 * np.pi * 5.5 * tt) * np.sin(np.pi * tt / d) + 160 * np.sin(np.pi * tt / d)
    ph = 2 * np.pi * np.cumsum(f) / SR; x = np.sin(ph) + .4 * np.sin(2 * ph) + .2 * np.sin(3 * ph); x = x * (.6 + .4 * np.abs(np.sin(2 * np.pi * 3.5 * tt))) + .1 * bp(noise(d), 800, 3000)
    return x * env(len(tt), .08, .4)
def reunion():
    d = 3.2; x = np.zeros(int(SR * d))
    for k, f in enumerate((261.6, 329.6, 392, 523.3, 659.3)): place(x, (sine(f, 2.8) + .25 * sine(f * 2, 2.8)) * env(int(SR * 2.8), .3, 1.5), k * .25)
    return x
def ui_click():  return bp(noise(.09), 600, 3000) * decay(.09, 55) + .5 * sine(260, .09) * decay(.09, 40)
def ui_menu():   return (sine(330, .35) + .4 * sine(495, .35)) * decay(.35, 9) * .6 + lp(noise(.35), 600) * .1 * decay(.35, 8)
def pickup():
    x = np.zeros(int(SR * .4)); place(x, (sine(880, .25) + .4 * sine(1760, .25)) * decay(.25, 12), 0); place(x, (sine(1318, .25)) * decay(.25, 12), .07); return x
def locker():
    x = np.zeros(int(SR * .6)); place(x, lp(noise(.3), 500) * decay(.3, 18) + sine(70, .3) * decay(.3, 14), 0); place(x, bp(noise(.1), 1000, 3000) * decay(.1, 50) * .5, .2); return x
def amb_creak():
    d = 1.8; tt = t(d); f = 90 + 40 * np.sin(2 * np.pi * .8 * tt) + 120 * tt / d; x = np.sin(2 * np.pi * np.cumsum(f) / SR) * (.5 + .5 * np.abs(lp(noise(d), 25) * 12)); return x * env(len(tt), .3, .7) * .7
def amb_drip():
    x = np.zeros(int(SR * .8)); place(x, sine(1500, .1) * decay(.1, 45), 0); place(x, sine(1100, .15) * decay(.15, 28) * .3, .13); place(x, lp(noise(.4), 2500) * decay(.4, 14) * .05, .02); return x

ASSETS = dict(amb_school_night=(amb_school_night, .55), amb_underground=(amb_underground, .6), music_menu=(music_menu, .6), music_chase=(music_chase, .7),
    heartbeat=(heartbeat, .85), footstep_wood=(footstep_wood, .6), footstep_concrete=(footstep_concrete, .6), granny_walk=(granny_walk, .7), granny_alert=(granny_alert, .85),
    bat_swing=(bat_swing, .7), player_hit=(player_hit, .9), player_faint=(player_faint, .8), door_open=(door_open, .7), door_locked=(door_locked, .7), door_creak=(door_creak, .65),
    puzzle_success=(puzzle_success, .7), puzzle_fail=(puzzle_fail, .6), switch_click=(switch_click, .7), generator_start=(generator_start, .8), police_siren=(police_siren, .6),
    student_cry=(student_cry, .6), reunion=(reunion, .7), ui_click=(ui_click, .7), ui_menu=(ui_menu, .6), pickup=(pickup, .7), locker=(locker, .7), amb_creak=(amb_creak, .6), amb_drip=(amb_drip, .6))
def main():
    tot = 0
    for k, (f, pk) in ASSETS.items(): tot += save(k, f(), pk)
    print(len(ASSETS), "clips,", tot, "bytes")
if __name__ == "__main__": main()
