/* main_test.c - Stereo 4-Part Multitimbral WAV Harness for ESQ-1/SQ-80 V2 Engine */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "esq_synth.h"

#define SAMPLE_RATE     32000
#define BLOCK_SIZE      64
#define DURATION_SEC    8
#define TOTAL_SAMPLES   (SAMPLE_RATE * DURATION_SEC)

static void write_stereo_wav_header(FILE *f, uint32_t sample_rate, uint32_t num_frames) {
    uint16_t channels   = 2; /* Stereo */
    uint16_t bits_per_s = 16;
    uint16_t block_aln  = channels * (bits_per_s / 8);
    uint32_t byte_rate  = sample_rate * block_aln;
    uint32_t data_bytes = num_frames * block_aln;
    uint32_t file_size  = 36 + data_bytes;
    uint16_t audio_fmt  = 1; /* PCM */
    uint32_t fmt_len    = 16;

    fwrite("RIFF", 1, 4, f);
    fwrite(&file_size, 4, 1, f);
    fwrite("WAVE", 1, 4, f);
    fwrite("fmt ", 1, 4, f);
    fwrite(&fmt_len, 4, 1, f);
    fwrite(&audio_fmt, 2, 1, f);
    fwrite(&channels, 2, 1, f);
    fwrite(&sample_rate, 4, 1, f);
    fwrite(&byte_rate, 4, 1, f);
    fwrite(&block_aln, 2, 1, f);
    fwrite(&bits_per_s, 2, 1, f);
    fwrite("data", 1, 4, f);
    fwrite(&data_bytes, 4, 1, f);
}

int main(void) {
    static esq_synth_t synth;
    int16_t stereo_buf[BLOCK_SIZE * 2];

    FILE *wav = fopen("test_v2_stereo.wav", "wb");
    if (!wav) {
        fprintf(stderr, "Failed to open test_v2_stereo.wav for writing.\n");
        return 1;
    }
    write_stereo_wav_header(wav, SAMPLE_RATE, TOTAL_SAMPLES);

    esq_synth_init(&synth, (float)SAMPLE_RATE);

    /* Configure Master FX Bus (Sledge-style Chorus + Delay -> Reverb) */
    synth.fx.chorus_mix   = 0.45f;
    synth.fx.chorus_rate  = 0.85f;
    synth.fx.delay_mix    = 0.30f;
    synth.fx.delay_time_s = 0.375f; /* Dotted eighth feel at 120 BPM */
    synth.fx.delay_fb     = 0.42f;
    synth.fx.reverb_mix   = 0.38f;
    synth.fx.reverb_size  = 0.78f;

    /* PART 1 (MIDI Ch 1): Punchy Dry ESQ Bass (Gritty, Centered, Zero FX Send) */
    esq_patch_t p_bass;
    esq_patch_init_default(&p_bass);
    memcpy(p_bass.name, "DOC BASS", 8);
    p_bass.osc[0].wave = 0;  /* SAW */
    p_bass.osc[0].semi = -12;
    p_bass.osc[1].wave = 22; /* BASS_1 */
    p_bass.osc[1].semi = -12;
    p_bass.osc[1].fine = 7;
    p_bass.osc[2].wave = 1;  /* SQUARE */
    p_bass.osc[2].semi = -24;
    p_bass.osc[2].level = 0.75f;
    p_bass.grit_mode = ESQ_GRIT_VINTAGE;
    p_bass.grit_amt  = 0.65f;
    p_bass.pre_drive = 2.1f;
    p_bass.filter_cutoff = 0.24f;
    p_bass.filter_res    = 0.55f;
    p_bass.filter_env1_amt = 0.60f;
    p_bass.env[0].t1 = 0.01f; p_bass.env[0].t2 = 0.28f; p_bass.env[0].l2 = 0.15f;
    p_bass.env[3].t1 = 0.01f; p_bass.env[3].t2 = 0.35f; p_bass.env[3].l2 = 0.60f; p_bass.env[3].t4 = 0.18f;
    p_bass.pan = 0.0f;
    p_bass.fx_send = 0.05f; /* Keep bass tight & dry */
    esq_synth_load_part_patch(&synth, 0, &p_bass);

    /* PART 2 (MIDI Ch 2): Lush 80s Brass/Sync Pad (Wide Stereo + Full FX) */
    esq_patch_t p_pad;
    esq_patch_init_default(&p_pad);
    memcpy(p_pad.name, "ESQ PAD ", 8);
    p_pad.osc[0].wave = 0;  /* SAW */
    p_pad.osc[1].wave = 2;  /* PULSE_25 */
    p_pad.osc[1].semi = 7;
    p_pad.osc[1].fine = 9;
    p_pad.osc[2].wave = 8;  /* ORGAN_1 */
    p_pad.osc[2].semi = -12;
    p_pad.hard_sync = 1;
    p_pad.grit_mode = ESQ_GRIT_VINTAGE;
    p_pad.grit_amt  = 0.50f;
    p_pad.pre_drive = 1.6f;
    p_pad.filter_cutoff = 0.32f;
    p_pad.filter_res    = 0.42f;
    p_pad.filter_env1_amt = 0.48f;
    p_pad.env[0].t1 = 0.25f; p_pad.env[0].t2 = 0.70f; p_pad.env[0].l2 = 0.50f;
    p_pad.env[3].t1 = 0.18f; p_pad.env[3].t2 = 0.50f; p_pad.env[3].l2 = 0.85f; p_pad.env[3].t4 = 0.85f;
    p_pad.pan = -0.15f;
    p_pad.fx_send = 0.80f;
    esq_synth_load_part_patch(&synth, 1, &p_pad);

    /* PART 3 (MIDI Ch 3): Metallic Bell / Ring Mod Pluck */
    esq_patch_t p_bell;
    esq_patch_init_default(&p_bell);
    memcpy(p_bell.name, "BELL RM ", 8);
    p_bell.osc[0].wave = 16; /* BELL_1 */
    p_bell.osc[1].wave = 5;  /* SINE */
    p_bell.osc[1].semi = 19;
    p_bell.osc[2].wave = 17; /* BELL_2 */
    p_bell.ring_mod = 1;
    p_bell.grit_mode = ESQ_GRIT_VINTAGE;
    p_bell.grit_amt  = 0.75f;
    p_bell.filter_cutoff = 0.65f;
    p_bell.filter_res    = 0.25f;
    p_bell.env[3].t1 = 0.005f; p_bell.env[3].t2 = 0.45f; p_bell.env[3].l2 = 0.0f; p_bell.env[3].t4 = 0.60f;
    p_bell.pan = 0.35f;
    p_bell.fx_send = 0.90f;
    esq_synth_load_part_patch(&synth, 2, &p_bell);

    printf("Rendering %d seconds of 4-Part Stereo ESQ-1 V2 audio...\n", DURATION_SEC);

    for (uint32_t frame = 0; frame < TOTAL_SAMPLES; frame += BLOCK_SIZE) {
        /* Bar 1 (0s): Bass + 4-note Pad */
        if (frame == 0) {
            esq_synth_note_on(&synth, 0, 41, 110); /* Ch 1: F2 Bass */
            esq_synth_note_on(&synth, 1, 60, 90);  /* Ch 2: C4 Pad */
            esq_synth_note_on(&synth, 1, 64, 88);  /* Ch 2: E4 Pad */
            esq_synth_note_on(&synth, 1, 67, 88);  /* Ch 2: G4 Pad */
            esq_synth_note_on(&synth, 1, 69, 85);  /* Ch 2: A4 Pad */
        }
        /* Bell melody notes on Ch 3 */
        if (frame == SAMPLE_RATE * 1) {
            esq_synth_note_on(&synth, 2, 76, 100); /* E5 */
        }
        if (frame == (uint32_t)(SAMPLE_RATE * 1.5f)) {
            esq_synth_note_off(&synth, 2, 76);
            esq_synth_note_on(&synth, 2, 79, 105); /* G5 */
        }
        if (frame == SAMPLE_RATE * 2) {
            esq_synth_note_off(&synth, 2, 79);
            esq_synth_note_on(&synth, 2, 81, 105); /* A5 */
        }
        /* Bar 2 (3s): Chord shift to Emin7 + new Bass note */
        if (frame == SAMPLE_RATE * 3) {
            esq_synth_note_off(&synth, 0, 41);
            esq_synth_note_off(&synth, 1, 60);
            esq_synth_note_off(&synth, 1, 64);
            esq_synth_note_off(&synth, 1, 67);
            esq_synth_note_off(&synth, 1, 69);
            esq_synth_note_off(&synth, 2, 81);

            esq_synth_note_on(&synth, 0, 40, 110); /* Ch 1: E2 Bass */
            esq_synth_note_on(&synth, 1, 59, 92);  /* Ch 2: B3 Pad */
            esq_synth_note_on(&synth, 1, 62, 90);  /* Ch 2: D4 Pad */
            esq_synth_note_on(&synth, 1, 67, 92);  /* Ch 2: G4 Pad */
            esq_synth_note_on(&synth, 1, 71, 88);  /* Ch 2: B4 Pad */
            esq_synth_note_on(&synth, 2, 83, 100); /* Ch 3: B5 Bell */
        }
        /* Release all at 5.5s so we can hear the Chorus/Delay/Reverb tail! */
        if (frame == (uint32_t)(SAMPLE_RATE * 5.5f)) {
            esq_synth_all_notes_off(&synth);
        }

        esq_synth_render_block_stereo(&synth, stereo_buf, BLOCK_SIZE);
        fwrite(stereo_buf, sizeof(int16_t) * 2, BLOCK_SIZE, wav);
    }

    fclose(wav);
    printf("Done! Wrote test_v2_stereo.wav.\n");
    return 0;
}
