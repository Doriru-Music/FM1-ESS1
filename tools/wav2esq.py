#!/usr/bin/env python3
"""
wav2esq.py - Convert WAV files or generate starter single-cycle waveforms
for the ESQ-1 / SQ-80 clean-room firmware (32 waves x 256 samples, int8_t).

Usage:
  python wav2esq.py --generate-starter -o esq_waves.h
  python wav2esq.py ./my_wavs_folder -o esq_waves.h
"""

import argparse
import math
import os
import struct
import wave

NUM_WAVES = 32
WAVE_LEN = 256

def generate_starter_waves():
    waves = []
    names = []

    def add_wave(name, samples):
        # Normalize to [-127, 127]
        peak = max(abs(x) for x in samples) or 1.0
        norm = [int(round((x / peak) * 127.0)) for x in samples]
        norm = [max(-128, min(127, v)) for v in norm]
        waves.append(norm)
        names.append(name)

    t = [i / WAVE_LEN for i in range(WAVE_LEN)]

    # 0-3: Basic Analog Shapes
    add_wave("SAW", [2.0 * x - 1.0 for x in t])
    add_wave("SQUARE", [1.0 if x < 0.5 else -1.0 for x in t])
    add_wave("PULSE_25", [1.0 if x < 0.25 else -1.0 for x in t])
    add_wave("PULSE_12", [1.0 if x < 0.125 else -1.0 for x in t])

    # 4-7: Triangle & Sines
    add_wave("TRIANGLE", [4.0 * x - 1.0 if x < 0.5 else 3.0 - 4.0 * x for x in t])
    add_wave("SINE", [math.sin(2.0 * math.pi * x) for x in t])
    add_wave("SINE_OCT", [math.sin(2.0 * math.pi * x) + 0.5 * math.sin(4.0 * math.pi * x) for x in t])
    add_wave("HALF_SINE", [max(0.0, math.sin(2.0 * math.pi * x)) * 2.0 - 0.636 for x in t])

    # 8-15: ESQ-1 Style Additive / Organ / Formants
    def additive(harmonics):
        return [sum(amp * math.sin(2.0 * math.pi * (h + 1) * x) for h, amp in enumerate(harmonics)) for x in t]

    add_wave("ORGAN_1", additive([1, 0.8, 0.6, 0, 0.4, 0, 0.2, 0.3]))
    add_wave("ORGAN_2", additive([0.5, 1.0, 0.2, 0.8, 0, 0.5, 0, 0.4]))
    add_wave("REED_1", additive([1.0, 0.2, 0.9, 0.1, 0.7, 0.1, 0.5, 0.1, 0.3]))
    add_wave("BRASS_1", additive([1.0, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.3, 0.2]))
    add_wave("FORMANT_AA", additive([1.0, 0.6, 0.9, 0.4, 0.2, 0.7, 0.5, 0.1]))
    add_wave("FORMANT_EE", additive([1.0, 0.2, 0.1, 0.1, 0.2, 0.8, 0.9, 0.6]))
    add_wave("FORMANT_OO", additive([1.0, 0.8, 0.3, 0.1, 0.05, 0.02, 0, 0]))
    add_wave("VOICE_SYN", additive([0.8, 1.0, 0.5, 0.7, 0.3, 0.6, 0.4, 0.5]))

    # 16-23: Metallic, Bells & FM-like Spectra
    add_wave("BELL_1", [math.sin(2*math.pi*x) + 0.6*math.sin(2*math.pi*3*x + 0.5) + 0.4*math.sin(2*math.pi*7*x) for x in t])
    add_wave("BELL_2", [math.sin(2*math.pi*x) + 0.7*math.sin(2*math.pi*4*x) + 0.5*math.sin(2*math.pi*11*x) for x in t])
    add_wave("METAL_1", [math.sin(2*math.pi*x + 1.5*math.sin(2*math.pi*3*x)) for x in t])
    add_wave("METAL_2", [math.sin(2*math.pi*x + 2.2*math.sin(2*math.pi*5*x)) for x in t])
    add_wave("CLAV_1", [(1.0 - x) * (1.0 if (int(x * 8) % 2 == 0) else -1.0) for x in t])
    add_wave("PIANO_EP", additive([1.0, 0.5, 0.25, 0.15, 0.35, 0.1, 0.05]))
    add_wave("BASS_1", additive([1.0, 0.95, 0.4, 0.6, 0.2, 0.3, 0.1]))
    add_wave("BASS_2", [math.tanh(2.5 * math.sin(2*math.pi*x) + 1.2 * (2*x - 1)) for x in t])

    # 24-31: Digital / Transwave-inspired / Aliased Grit
    add_wave("SYNC_SWEEP", [math.sin(2*math.pi * (x * 2.5)) * (1.0 - x) for x in t])
    add_wave("STEPPED_4", [round(math.sin(2*math.pi*x) * 3.0) / 3.0 for x in t])
    add_wave("STEPPED_8", [round((2*x - 1) * 4.0) / 4.0 for x in t])
    add_wave("BITCRUSH_SAW", [((int(x * 256) & 0xF0) / 128.0) - 1.0 for x in t])
    add_wave("DOUBLE_SAW", [((2.0 * x) % 1.0) * 2.0 - 1.0 for x in t])
    add_wave("SAW_TRI_MIX", [0.5 * (2*x - 1) + 0.5 * (4*x - 1 if x < 0.5 else 3 - 4*x) for x in t])
    add_wave("HOLLOW_SQ", [1.0 if (x < 0.15 or (0.5 <= x < 0.65)) else -1.0 for x in t])
    add_wave("NOISE_LFSR", [(((i * 1103515245 + 12345) >> 16) & 0xFF) / 127.5 - 1.0 for i in range(WAVE_LEN)])

    return waves, names

def load_wav_resampled(filepath):
    with wave.open(filepath, 'rb') as wf:
        n_channels = wf.getnchannels()
        sampwidth = wf.getsampwidth()
        n_frames = wf.getnframes()
        raw = wf.readframes(n_frames)

    if sampwidth == 1:
        fmt = f"<{n_frames * n_channels}B"
        vals = [(v - 128) / 128.0 for v in struct.unpack(fmt, raw)]
    elif sampwidth == 2:
        fmt = f"<{n_frames * n_channels}h"
        vals = [v / 32768.0 for v in struct.unpack(fmt, raw)]
    else:
        raise ValueError(f"Unsupported bit depth ({sampwidth*8}-bit) in {filepath}")

    mono = vals[0::n_channels]
    if not mono:
        return [0] * WAVE_LEN

    # Linear interpolation to 256 samples
    resampled = []
    for i in range(WAVE_LEN):
        pos = (i / WAVE_LEN) * len(mono)
        idx0 = int(pos) % len(mono)
        idx1 = (idx0 + 1) % len(mono)
        frac = pos - int(pos)
        s = mono[idx0] * (1.0 - frac) + mono[idx1] * frac
        resampled.append(s)

    peak = max(abs(x) for x in resampled) or 1.0
    return [max(-128, min(127, int(round((x / peak) * 127.0)))) for x in resampled]

def write_header(out_path, waves, names):
    with open(out_path, "w") as f:
        f.write("/* Auto-generated by wav2esq.py - Flash-stored 8-bit single-cycle waveforms */\n")
        f.write("#ifndef ESQ_WAVES_H\n")
        f.write("#define ESQ_WAVES_H\n\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define ESQ_NUM_WAVES {NUM_WAVES}\n")
        f.write(f"#define ESQ_WAVE_LEN  {WAVE_LEN}\n")
        f.write("#define ESQ_WAVE_MASK 0xFFu\n\n")
        f.write("static const char* const esq_wave_names[ESQ_NUM_WAVES] = {\n")
        for i, name in enumerate(names):
            f.write(f'    "{name}"{"," if i < NUM_WAVES - 1 else ""}\n')
        f.write("};\n\n")
        f.write("/* Placed in .rodata (SPI Flash on JieLi AC7911B) */\n")
        f.write("static const int8_t esq_waves[ESQ_NUM_WAVES][ESQ_WAVE_LEN] = {\n")
        for w_idx, w in enumerate(waves):
            f.write(f"    /* {w_idx:02d}: {names[w_idx]} */\n    {{\n")
            for row in range(0, WAVE_LEN, 16):
                chunk = ", ".join(f"{v:4d}" for v in w[row:row+16])
                comma = "," if row + 16 < WAVE_LEN else ""
                f.write(f"        {chunk}{comma}\n")
            f.write("    }" + (",\n" if w_idx < NUM_WAVES - 1 else "\n"))
        f.write("};\n\n")
        f.write("#endif /* ESQ_WAVES_H */\n")

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("input_dir", nargs="?", help="Folder containing up to 32 .wav files")
    parser.add_argument("--generate-starter", action="store_true", help="Generate 32 built-in starter waves")
    parser.add_argument("-o", "--output", default="esq_waves.h", help="Output C header path")
    args = parser.parse_args()

    if args.generate_starter or not args.input_dir:
        waves, names = generate_starter_waves()
    else:
        files = sorted([f for f in os.listdir(args.input_dir) if f.lower().endswith(".wav")])[:NUM_WAVES]
        waves, names = [], []
        for fn in files:
            waves.append(load_wav_resampled(os.path.join(args.input_dir, fn)))
            names.append(os.path.splitext(fn)[0].upper()[:12])
        # Pad remaining slots with starter waves if fewer than 32 WAVs provided
        if len(waves) < NUM_WAVES:
            sw, sn = generate_starter_waves()
            for i in range(len(waves), NUM_WAVES):
                waves.append(sw[i])
                names.append(sn[i])

    write_header(args.output, waves, names)
    print(f"Wrote {NUM_WAVES} waveforms ({NUM_WAVES * WAVE_LEN} bytes) to {args.output}")

if __name__ == "__main__":
    main()
