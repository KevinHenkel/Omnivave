#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The instruments the ALGORITHM knob cycles, from the user's sound files: one header, generated.

    import_voice.py OUT_H name route file [name route file ...]

route is "wave" or "sample":
  wave    a single-cycle wavetable (100 floats, peak 1.0): one period of the file's note, folded from
          its attack through the part where it still sounds (the decay's loudest periods dominate, so
          the timbre keeps the character of the note as played), resampled to 100 points. The engine
          plays it at any pitch.
  sample  a one-shot: the file from its attack to where it dies, int16 at 44.1 kHz, peak 0.9. The
          engine plays it from its start at each pluck, at the note's pitch; the note it was recorded
          at goes in the header as the sample's reference (MIDI).

Decoding goes through ffmpeg (any format), to mono 44.1 kHz. The header is generated: do not edit it.
"""
import re
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

import numpy as np

SR = 44100
NPTS = 100


def load(path):
    """the file as mono float at 44.1 kHz, through ffmpeg (any format in)"""
    tmp = Path(tempfile.gettempdir()) / "omni_voice"
    tmp.mkdir(exist_ok=True)
    out = tmp / (Path(path).stem + ".wav")
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-i", path, "-ar", str(SR), "-ac", "1",
                    "-f", "wav", str(out)], check=True)
    w = wave.open(str(out), "rb")
    a = np.frombuffer(w.readframes(w.getnframes()), dtype=np.int16).astype(np.float64) / 32768.0
    w.close()
    if not len(a):
        raise SystemExit(f"{path}: empty")
    return a


def loudest(a, secs=0.25):
    """the loudest 250 ms of a: where its note is, for finding its pitch"""
    w = int(0.05 * SR)
    n = len(a) // w * w
    if not n:
        return a
    rms = np.sqrt((a[:n].reshape(-1, w) ** 2).mean(axis=1))
    i = int(np.argmax(rms))
    return a[i * w:i * w + int(secs * SR)]


def sounding(a):
    """a from its attack to where it dies: the first sample over 5% of its peak, to a window past the
    last 5 ms window over 0.5% of the peak (a decaying note's tail, not the room after it)"""
    peak = np.abs(a).max()
    i0 = int(np.argmax(np.abs(a) > 0.05 * peak))
    w = int(0.005 * SR)
    seg = a[i0:]
    n = len(seg) // w * w
    if not n:
        return seg
    rms = np.sqrt((seg[:n].reshape(-1, w) ** 2).mean(axis=1))
    above = np.nonzero(rms > 0.005 * peak)[0]
    i1 = int(above[-1]) + 1 if len(above) else len(seg) // w
    return a[i0:min(i0 + i1 * w + w, len(a))]


def period(a):
    """the note's period in samples, by autocorrelation of the envelope-removed note: the decay is
    divided out, so the pitch is found without the loudness bias, and a harmonic-rich note gives its
    own period (the autocorrelation of sin + a strong second harmonic still peaks at the first)"""
    a = a - a.mean()
    if np.abs(a).max() < 1e-5:
        raise SystemExit("no sound found")
    w = int(0.03 * SR)
    seg = a[:len(a) // w * w]
    if len(seg) < w:
        return SR / 440.0
    rms = np.sqrt((seg.reshape(-1, w) ** 2).mean(axis=1))
    env = np.interp(np.arange(len(a)), np.arange(len(rms)) * w + w / 2.0, rms)
    env = np.maximum(env, 0.02 * env.max())
    st = a / env
    ac = np.correlate(st, st, "full")[len(st) - 1:]
    lags = np.arange(int(SR / 1200.0), min(int(SR / 80.0), len(ac)))
    i = int(lags[np.argmax(ac[lags])])
    if 0 < i < len(ac) - 1:                                    # parabolic refinement of the peak
        y0, y1, y2 = ac[i - 1], ac[i], ac[i + 1]
        den = y0 - 2 * y1 + y2
        if den != 0:
            return i + 0.5 * (y0 - y2) / den
    return float(i)


NB = 1024                                    # bins a period is folded into: fine enough that the
                                             # highest harmonics survive the fold


def wavetable(a):
    """one period of the note, folded and resampled to NPTS points, peak 1.0"""
    a = a / np.abs(a).max()
    i0 = int(np.argmax(np.abs(a) > 0.05))                     # the attack
    p = period(loudest(a))
    pi = max(int(round(p)), 4)
    start = min(i0 + int(0.015 * SR), max(len(a) - pi, 0))    # past the pick's transient, the bend
    region = a[start:]
    nch = len(region) // pi
    if not nch:
        raise SystemExit("note too short to fold")
    chunks = region[:nch * pi].reshape(nch, pi)
    rms = np.sqrt((chunks ** 2).mean(axis=1))
    keep = np.nonzero(rms >= 0.05 * rms[0])[0]                # through the chunks that still sound
    region = chunks[:min(int(keep[-1]) + 1 if len(keep) else 1, 40)].ravel()
    # fold sample by sample into NB phase bins: the phase advances by the true (fractional) period,
    # so no drift smears the harmonics; the loudest periods (the attack) dominate the sum
    ph = (np.arange(len(region)) % p) / p * NB
    i = np.floor(ph).astype(np.int64)
    f = ph - i
    acc = np.zeros(NB)
    np.add.at(acc, i % NB, region * (1.0 - f))
    np.add.at(acc, (i + 1) % NB, region * f)
    w = acc / len(region)
    w = w - w.mean()
    pos = np.arange(NPTS) * (NB / NPTS)
    i = np.floor(pos).astype(int)
    f = pos - i
    out = w[i] + (w[(i + 1) % NB] - w[i]) * f
    out /= np.abs(out).max()
    return out


def one_shot(a):
    """the note as int16 (peak 0.9), and the MIDI note it was recorded at"""
    seg = sounding(a)
    seg = seg / np.abs(seg).max() * 0.9
    f = SR / period(seg)
    ref = int(round(69 + 12 * np.log2(f / 440.0)))
    return np.round(seg * 32767).astype(np.int16), ref


def sym(name):
    return re.sub(r"[^A-Za-z0-9]", "", name).upper()


def emit_floats(out, arr):
    for i in range(0, len(arr), 10):
        out.append("    " + ", ".join(f"{v:.5f}f" for v in arr[i:i + 10]) + ("," if i + 10 < len(arr) else "") + "\n")


def emit_ints(out, arr):
    for i in range(0, len(arr), 25):
        out.append("    " + ", ".join(str(int(v)) for v in arr[i:i + 25]) + ("," if i + 25 < len(arr) else "") + "\n")


def main(argv):
    if len(argv) < 4 or len(argv) % 3 != 1:
        raise SystemExit(__doc__)
    header = Path(argv[0])
    voices = []
    seen = set()
    for j in range(1, len(argv), 3):
        name, route, path = argv[j], argv[j + 1], Path(argv[j + 2])
        if route not in ("wave", "sample"):
            raise SystemExit(f"{name}: route must be 'wave' or 'sample'")
        if not path.exists():
            raise SystemExit(f"{name}: no such file: {path}")
        s = sym(name)
        if s in seen:
            raise SystemExit(f"{name}: same symbol as another voice")
        seen.add(s)
        voices.append((name, route, path, s))

    out = [
        "/* SPDX-License-Identifier: GPL-3.0-only */\n",
        "/* Generated by tools/import_voice.py: the instruments the ALGORITHM knob cycles, from the\n",
        " * user's sound files. Do not edit by hand.\n",
        " */\n#pragma once\n#include <stdint.h>\n\n",
    ]
    for name, route, path, s in voices:
        a = load(path)
        if route == "wave":
            w = wavetable(a)
            out.append(f"/* {name}: {path.name}, one period of its note folded and resampled */\n")
            out.append(f"static const float OM_WAVE_{s}[{NPTS}] = {{\n")
            emit_floats(out, w)
            out.append("};\n\n")
        else:
            arr, ref = one_shot(a)
            out.append(f"/* {name}: {path.name}, a one-shot; played at the note's pitch from note {ref} */\n")
            out.append(f"static const int16_t OM_SAMPLE_{s}[{len(arr)}] = {{\n")
            emit_ints(out, arr)
            out.append("};\n")
            out.append(f"#define OM_SAMPLE_{s}_REF {ref}\n\n")
        print(f"{name}: {route} from {path.name} -> OM_{'WAVE' if route == 'wave' else 'SAMPLE'}_{s}"
              + (f" (ref {ref})" if route == "sample" else ""))
    header.write_text("".join(out), encoding="ascii")
    print(f"-> {header}")


if __name__ == "__main__":
    main(sys.argv[1:])