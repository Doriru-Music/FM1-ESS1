# ESS-1 (v2.0) — 4-Part Multitimbral ESQ-1 / SQ-80 Synthesizer for M-VAVE FM-1

![ESS-1 Splash](fm1-esq/splash.png)

## What's New in v2.1.0 (Polish & Bug Fixes)
* **True Sustain Envelope Hold:** Fixed Stage 2->3 decay transition so notes settle cleanly onto your exact `SUS %` level and never swell back up while held.
* **Diffused Hall Reverb:** Upgraded comb lengths (`2657–3917` samples) with a 4.5 kHz input diffusion pre-filter to eliminate metallic comb ringing on bright bell patches.
* **1-Step Encoder Precision:** Calibrated percentage parameter knobs to step by exact increments of `1` per encoder click.

## What's New in v2.0
* **48 Single-Cycle Waveforms (SRAM-Cached):** All 32 classic ESQ-1 waveforms plus 16 SQ-80 expansion waves (`STRINGS`, `CELLO`, `FLUTE`, `CLARINET`, `OBOE`, `MARIMBA`, `KALIMBA`, `LOG_DRUM`, `KICK_808`, `SNARE_SYN`, `PWM_20`, `PWM_40`, `SUB_5TH`, `CHIME_FM`, `ALIEN_MOD`, `WHITE_NOISE`).
* **6-Mode Polyphonic Arpeggiator (`ARP` Button):** `OFF` / `ON` / `HOLD` latch, `UP`, `DOWN`, `UP/DN`, `RND`, `CHORD`, and `ORDER` modes across `1–4` octaves (`50–220 BPM`).
* **16-Step Polyphonic Pattern Sequencer (`SEQ` Button):** Live 4-note chord step-recording (`REC`), `1–16` step length, adjustable `GATE %`, and built-in Synthwave, EBM, and Electro bassline patterns.
* **1st-Gen AC7911B Polyphony & FPU Optimization:** Zero-wait-state SRAM wavetables, 32-sample control-rate modulation, and IEEE-754 denormal flush-to-zero for clean 8-voice polyphony.
* **Custom 3.5-Second Boot Splash Screen:** Native 240×240 RGB565 `ドリル / ESS ▼ 1` artwork.

## Quick Install
1. Download `release/ess-1-usb.fwsc`.
2. Flash via `python3 tools/fm1_install.py ess-1-usb.fwsc --yes --classic` or M-Flasher on Windows.
