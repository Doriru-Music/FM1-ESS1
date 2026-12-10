# ESS-1 — 8-Voice Hybrid Wavetable Synthesizer for M-VAVE FM-1

A standalone, 4-part multitimbral 8-voice digital/analog hybrid synthesizer firmware for the **M-VAVE FM-1**, featuring a retro 14-segment cyan VFD display, toggleable 8-bit DOC grit, CEM3379-style 4-pole resonant ZDF lowpass filter, and a layered Stereo Chorus, Ping-Pong Delay, and Plate Reverb master FX bus.

## Quick Install (Pre-Built Binary)
1. Download `release/ess-1-usb.fwsc`.
2. **From an existing `fm1-base` or Melodee firmware:**
   Run `python3 tools/fm1_install.py --classic ess-1-usb.fwsc`
   *(If the unit reboots into `Felucca Update` mode, reconnect USB and run with `--port "Felucca" --classic`.)*
3. **From stock M-VAVE firmware:** Use M-Flasher (`0x856014` Puya flash chip supported).

## Controls & Edit Pages
* **27 Keys + `OCT-`/`OCT+`:** Play active Part (`P1`–`P4`) with velocity sensitivity.
* **`SEL` / `SELECT`:** Switch active Part (`P1`–`P4`).
* **`PRESET`:** Browse 12 Factory Presets + 8 User Patch Slots (`U01`–`U08`).
* **`EDIT` (3 pages):** `[1/8]` Filter & DOC Grit, `[2/8]` OSC 1/2 & Sync/Ring, `[3/8]` OSC 3 & Pre-Drive.
* **`ENV` (2 pages):** `[4/8]` Amp Envelope (`ENV 4`), `[5/8]` Filter Envelope (`ENV 1`).
* **`LFO`:** `[6/8]` LFO 1 Wave, Rate, Filter Depth & Pitch Vibrato.
* **`FX`:** `[7/8]` Master Chorus, Delay, Reverb & Part FX Send.
* **`GLO`:** `[8/8]` LCD Brightness, Part MIDI Channel (`1–16`), Stereo Pan & `INIT PATCH`.
* **`SAVE` (2-step):** Press once to pick User Slot (`U01`–`U08`) and name your patch on the 14-segment VFD screen; press again to save to flash.

## Building From Source
1. Clone `charlesvestal/fm1-base` with submodules (`git clone --recurse-submodules`).
2. Copy the `fm1-esq/` folder into the root of `fm1-base`.
3. Run `./tools/setup_toolchain.sh --only jieli,ac79-sdk` and `python3 tools/build.py fm1-esq --no-ble`.

