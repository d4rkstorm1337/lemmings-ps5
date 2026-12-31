#!/usr/bin/env python3
"""Generates the original chiptune soundtrack and sound effects for Lemmings PS5."""
from pathlib import Path
import subprocess
import wave
import numpy as np

SR = 48000
ROOT = Path(__file__).resolve().parent.parent
SFX = ROOT / "assets/audio/sfx/glass"
MUSIC = ROOT / "assets/audio/music"
rng = np.random.default_rng(1991)


def write_wav(path, data, sr=SR):
    path.parent.mkdir(parents=True, exist_ok=True)
    data = np.asarray(data, dtype=np.float64)
    if data.ndim == 1:
        data = np.stack([data, data], axis=1)
    peak = np.max(np.abs(data)) if len(data) else 1.0
    if peak > 0.92:
        data = data * (0.92 / peak)
    pcm = np.clip(data * 32767.0, -32768, 32767).astype("<i2")
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes(pcm.tobytes())


def t_axis(dur):
    return np.arange(int(dur * SR)) / SR


def env(dur, attack=0.003, decay=0.0, sustain=1.0, release=0.03):
    t = t_axis(dur)
    e = np.ones_like(t)
    a = max(1, int(attack * SR))
    e[:a] = np.linspace(0, 1, a, endpoint=False)
    if decay > 0:
        d = max(1, int(decay * SR))
        sus = 1.0 - (1.0 - sustain) * np.minimum(1.0, np.arange(len(t)) / d)
        e *= sus
    r = max(1, int(release * SR))
    e[-r:] *= np.linspace(1, 0, r)
    return e


def sweep(f0, f1, dur, wave_type="sine", vol=0.6, attack=0.003, release=0.03):
    t = t_axis(dur)
    f = np.geomspace(f0, f1, len(t)) if f0 != f1 else np.full_like(t, f0)
    phase = 2 * np.pi * np.cumsum(f) / SR
    if wave_type == "sine":
        w = np.sin(phase)
    elif wave_type == "triangle":
        w = 2 / np.pi * np.arcsin(np.sin(phase))
    elif wave_type == "square":
        w = np.tanh(np.sin(phase) * 4.0) * 0.75
    else:
        w = np.sign(np.sin(phase)) * 0.5
    return w * env(dur, attack, 0, 1, release) * vol


def noise(dur, vol=0.4, lp=0.0, seed=0, release=0.03):
    r = np.random.default_rng(seed)
    n = r.uniform(-1, 1, int(dur * SR))
    if lp > 0:
        k = np.exp(-1.0 / (lp * SR))
        out = np.empty_like(n)
        acc = 0.0
        for i in range(len(n)):
            acc = acc * k + n[i] * (1 - k)
            out[i] = acc
        n = out
    return n * env(dur, 0.002, 0, 1, release) * vol


def mix(dur, *parts):
    out = np.zeros(int(dur * SR))
    for offset, sig in parts:
        i = int(offset * SR)
        j = min(len(out), i + len(sig))
        if i < len(out):
            out[i:j] += sig[: j - i]
    return out


def note(midi, dur, kind="square", vol=0.5, vibrato=0.0, release=0.04):
    freq = 440.0 * 2 ** ((midi - 69) / 12)
    t = t_axis(dur)
    if vibrato > 0:
        f = freq * (1.0 + vibrato * np.sin(2 * np.pi * 5.5 * t))
        phase = 2 * np.pi * np.cumsum(f) / SR
    else:
        phase = 2 * np.pi * freq * t
    if kind == "sine":
        w = np.sin(phase)
    elif kind == "triangle":
        w = 2 / np.pi * np.arcsin(np.sin(phase))
    elif kind == "square":
        w = np.tanh(np.sin(phase) * 3.0) * 0.72
    elif kind == "saw":
        w = 2 * (phase / (2 * np.pi) % 1.0) - 1
        w *= 0.6
    else:
        w = np.sin(phase)
    e = env(dur, 0.004, 0.02, 0.75, release)
    return w * e * vol


def sfx_all():
    cues = {}
    cues["focus_01"] = sweep(880, 990, 0.055, "sine", 0.35)
    cues["tick_01"] = sweep(1200, 760, 0.045, "triangle", 0.35)
    cues["tick_02"] = sweep(1050, 720, 0.045, "triangle", 0.32)
    cues["tab_01"] = mix(0.16, (0, sweep(660, 880, 0.07, "triangle", 0.4)), (0.06, sweep(880, 1180, 0.09, "sine", 0.35)))
    cues["toggle_01"] = mix(0.14, (0, sweep(520, 720, 0.06, "square", 0.3)), (0.05, sweep(720, 520, 0.07, "square", 0.25)))
    cues["modal_open_01"] = sweep(360, 720, 0.16, "triangle", 0.35)
    cues["modal_close_01"] = sweep(640, 320, 0.14, "triangle", 0.35)
    cues["invalid_01"] = sweep(190, 150, 0.15, "square", 0.35)
    cues["error_01"] = sweep(240, 170, 0.18, "square", 0.32)
    cues["back_01"] = sweep(720, 440, 0.08, "triangle", 0.35)
    cues["select_01"] = mix(0.14, (0, sweep(880, 1320, 0.08, "sine", 0.4)), (0.05, sweep(1320, 1760, 0.07, "sine", 0.3)))
    cues["welcome_01"] = mix(0.8, *[(i * 0.09, note(m, 0.16, "triangle", 0.32)) for i, m in enumerate([72, 76, 79, 84, 79, 76, 84])])
    cues["resume_01"] = mix(0.22, (0, sweep(620, 760, 0.08, "triangle", 0.35)), (0.07, sweep(760, 980, 0.12, "sine", 0.32)))
    cues["saved_01"] = sweep(990, 1320, 0.12, "sine", 0.3)

    # Lemming spawn: springy pop + chirp.
    cues["spawn_01"] = mix(
        0.28,
        (0, sweep(260, 900, 0.16, "triangle", 0.5, 0.002, 0.06)),
        (0.08, sweep(1300, 1700, 0.09, "sine", 0.24)),
        (0, noise(0.03, 0.15, 0.004, 1)),
    )
    cues["spawn_02"] = mix(
        0.28,
        (0, sweep(300, 980, 0.15, "triangle", 0.5, 0.002, 0.06)),
        (0.07, sweep(1500, 1900, 0.09, "sine", 0.22)),
    )

    # Assigning a skill: satisfying thump with a little sparkle.
    cues["place_01"] = mix(
        0.3,
        (0, sweep(230, 95, 0.16, "triangle", 0.65, 0.002, 0.05)),
        (0, noise(0.05, 0.28, 0.0025, 2)),
        (0.04, sweep(880, 1320, 0.12, "sine", 0.22)),
    )

    # Digging crunches, three variations.
    for i in range(3):
        cues[f"erase_0{i+1}"] = mix(
            0.15,
            (0, noise(0.09, 0.5, 0.003 + 0.001 * i, 10 + i, 0.03)),
            (0, sweep(150 + 25 * i, 90, 0.09, "triangle", 0.4, 0.002, 0.03)),
            (0.04, noise(0.05, 0.2, 0.006, 20 + i, 0.02)),
        )

    cues["drop_01"] = mix(0.16, (0, sweep(170, 85, 0.12, "sine", 0.5, 0.002, 0.04)), (0, noise(0.04, 0.15, 0.002, 30)))

    # Splat / death.
    cues["explode_01"] = mix(
        0.4,
        (0, sweep(160, 45, 0.3, "saw", 0.45, 0.002, 0.1)),
        (0, noise(0.26, 0.5, 0.002, 40, 0.15)),
        (0.02, noise(0.15, 0.25, 0.02, 41, 0.1)),
    )

    # Lemming saved: cheerful rising "yippee!" arpeggio with echo.
    saved_notes = [72, 76, 79, 84, 88]
    part = []
    for i, m in enumerate(saved_notes):
        part.append((i * 0.065, note(m, 0.18, "square", 0.36, 0.012)))
        part.append((i * 0.065 + 0.11, note(m, 0.12, "sine", 0.16)))
    cues["notify_01"] = mix(0.75, *part)

    # Level complete fanfare.
    fanfare = []
    seq = [(72, 0.0, 0.14), (76, 0.14, 0.14), (79, 0.28, 0.14), (84, 0.42, 0.18),
           (79, 0.62, 0.12), (84, 0.74, 0.12), (88, 0.86, 0.2), (91, 1.06, 0.55)]
    for m, off, dur in seq:
        fanfare.append((off, note(m, dur, "square", 0.38, 0.01)))
        fanfare.append((off, note(m - 12, dur, "triangle", 0.25)))
        fanfare.append((off + 0.16, note(m, dur * 0.6, "sine", 0.12)))
    for m in (48, 55, 64):
        fanfare.append((1.06, note(m, 0.55, "triangle", 0.2)))
    cues["complete_01"] = mix(1.8, *fanfare)

    # Failure jingle.
    over = []
    for m, off, dur in [(76, 0.0, 0.22), (72, 0.22, 0.22), (67, 0.44, 0.22), (60, 0.66, 0.5)]:
        over.append((off, note(m, dur, "square", 0.34, 0.015)))
        over.append((off, note(m - 12, dur, "triangle", 0.28)))
    cues["game_over_01"] = mix(1.3, *over)

    cues["new_game_01"] = mix(0.42, *[(i * 0.08, note(m, 0.16, "square", 0.32, 0.008)) for i, m in enumerate([60, 67, 72, 76])])
    cues["restart_01"] = sweep(300, 900, 0.22, "triangle", 0.35)
    cues["solve_01"] = mix(1.2, *[(i * 0.1, note(m, 0.3, "sine", 0.25)) for i, m in enumerate([67, 72, 76, 79, 84])])
    cues["cascade_01"] = mix(0.5, *[(i * 0.06, note(m, 0.15, "triangle", 0.25)) for i, m in enumerate([72, 76, 79, 84, 88])])

    total = 0
    for name, data in cues.items():
        write_wav(SFX / f"{name}.wav", data)
        total += 1
    print(f"wrote {total} sfx")


def music():
    bpm = 148.0
    beat = 60.0 / bpm
    bars = 16
    total = bars * 4 * beat
    L = np.zeros(int(total * SR))
    R = np.zeros(int(total * SR))

    def add(buf_l, buf_r, at, sig, pan=0.0):
        i = int(at * SR)
        j = min(len(buf_l), i + len(sig))
        if i >= len(buf_l) or j <= i:
            return
        gl = np.sqrt(0.5 * (1.0 - pan))
        gr = np.sqrt(0.5 * (1.0 + pan))
        buf_l[i:j] += sig[: j - i] * gl
        buf_r[i:j] += sig[: j - i] * gr

    # Chord progression: C C G G Am F C G  (x2)
    prog = [
        (48, [60, 64, 67]), (48, [60, 64, 67]), (43, [59, 62, 67]), (43, [59, 62, 67]),
        (45, [57, 60, 64]), (41, [57, 60, 65]), (48, [60, 64, 67]), (43, [59, 62, 67]),
        (48, [60, 64, 67]), (48, [60, 64, 67]), (45, [57, 60, 64]), (45, [57, 60, 64]),
        (41, [57, 60, 65]), (43, [59, 62, 67]), (48, [60, 64, 67]), (48, [60, 64, 67]),
    ]
    # Lead melody, one list of (midi, beats) per bar (8th notes mostly).
    E, S = 0.5, 0.25
    melody = [
        [(72, E), (76, E), (79, E), (76, E), (84, 1.0), (79, E), (76, E)],
        [(79, E), (76, E), (74, E), (76, E), (72, 1.5), (None, 0.5)],
        [(74, E), (79, E), (83, E), (79, E), (86, 1.0), (83, E), (79, E)],
        [(81, E), (79, E), (77, E), (76, E), (74, 1.0), (None, 0.5), (79, 0.5)],
        [(76, E), (81, E), (84, E), (81, E), (88, 1.0), (84, E), (81, E)],
        [(77, E), (81, E), (84, E), (81, E), (89, 1.0), (84, E), (81, E)],
        [(79, E), (76, E), (72, E), (76, E), (79, E), (84, E), (88, 0.5), (86, 0.5)],
        [(86, E), (83, E), (79, E), (83, E), (86, 1.0), (None, 0.5), (79, 0.5)],
        [(72, E), (76, E), (79, E), (76, E), (84, 1.0), (88, E), (84, E)],
        [(88, E), (86, E), (84, E), (79, E), (84, 1.0), (None, 0.5), (76, 0.5)],
        [(76, E), (79, E), (84, E), (79, E), (88, 1.0), (84, E), (79, E)],
        [(81, E), (84, E), (88, E), (84, E), (91, 1.0), (88, E), (84, E)],
        [(89, E), (84, E), (81, E), (77, E), (81, 1.0), (84, E), (81, E)],
        [(79, E), (83, E), (86, E), (83, E), (79, 1.0), (74, E), (79, E)],
        [(84, E), (79, E), (76, E), (72, E), (76, E), (79, E), (84, 1.0)],
        [(88, E), (84, E), (79, E), (76, E), (84, 1.0), (None, 0.5), (79, 0.5)],
    ]
    # Simple echo for the lead.
    lead_l = np.zeros(int(total * SR) + SR)
    lead_r = np.zeros_like(lead_l)

    def add_lead(at, sig):
        i = int(at * SR)
        j = min(len(lead_l), i + len(sig))
        lead_l[i:j] += sig[: j - i]
        # dotted-eighth echo on the right and quieter on left
        d1 = int(0.375 * beat * SR)
        d2 = int(0.75 * beat * SR)
        if i + d1 + len(sig) <= len(lead_l):
            lead_r[i + d1 : i + d1 + len(sig)] += sig * 0.42
        if i + d2 + len(sig) <= len(lead_l):
            lead_l[i + d2 : i + d2 + len(sig)] += sig * 0.22
            lead_r[i + d2 : i + d2 + len(sig)] += sig * 0.16

    for b in range(bars):
        bar_start = b * 4 * beat
        root, chord = prog[b]
        # Bass: bouncy root / fifth pattern.
        for beat_i in range(4):
            at = bar_start + beat_i * beat
            if beat_i in (0, 2):
                sig = note(root - 12, beat * 0.9, "triangle", 0.55, release=0.05)
                sig += note(root, beat * 0.9, "saw", 0.18, release=0.05)
            else:
                sig = note(root - 5, beat * 0.7, "triangle", 0.42, release=0.05)
            add(L, R, at, sig, -0.15)
        # Chord arpeggio in sixteenths (quiet, panned).
        arp = chord + [chord[0] + 12, chord[1] + 12, chord[2] + 12, chord[1] + 12]
        for step in range(16):
            m = arp[step % len(arp)]
            at = bar_start + step * 0.25 * beat
            sig = note(m, 0.25 * beat * 0.85, "square", 0.09, release=0.02)
            add(L, R, at, sig, 0.35 if step % 2 else -0.35)
        # Drums.
        for beat_i in range(4):
            at = bar_start + beat_i * beat
            if beat_i in (0, 2):
                kick = sweep(150, 45, 0.16, "sine", 0.55, 0.002, 0.06)
                add(L, R, at, kick, 0.0)
            if beat_i in (1, 3):
                add(L, R, at, noise(0.12, 0.22, 0.05, 100 + b * 4 + beat_i, 0.06), 0.05)
                add(L, R, at, sweep(220, 160, 0.08, "triangle", 0.18), 0.05)
            for half in (0.0, 0.5):
                add(L, R, at + half * beat, noise(0.035, 0.09, 0.12, 300 + b * 8 + beat_i * 2 + int(half * 2), 0.02), 0.25)
        # Lead melody.
        tpos = bar_start
        for m, beats in melody[b]:
            if m is not None:
                dur = beats * beat
                sig = note(m, dur * 0.82, "square", 0.20, 0.012, 0.03)
                sig += note(m + 12, dur * 0.82, "sine", 0.06, 0.012, 0.03)
                add_lead(tpos, sig)
            tpos += beats * beat

    L[: len(lead_l)] += lead_l[: len(L)] * 1.0
    R[: len(lead_r)] += lead_r[: len(R)] * 1.0
    # Fold the echo tail back onto the start so the loop is seamless.
    tail_l = lead_l[len(L):]
    tail_r = lead_r[len(R):]
    L[: len(tail_l)] += tail_l[::-1][::-1] * 0.0
    stereo = np.stack([L, R], axis=1)
    peak = np.max(np.abs(stereo))
    stereo = stereo / max(peak, 1e-9) * 0.78
    wav_path = MUSIC / "_just-dig-loop.wav"
    write_wav(wav_path, stereo)
    ogg_path = MUSIC / "just-dig-loop.ogg"
    subprocess.run(
        ["ffmpeg", "-loglevel", "error", "-y", "-i", str(wav_path), "-c:a", "libvorbis", "-q:a", "4", str(ogg_path)],
        check=True,
    )
    wav_path.unlink()
    print("wrote", ogg_path.name, f"{total:.1f}s")


if __name__ == "__main__":
    sfx_all()
    music()
