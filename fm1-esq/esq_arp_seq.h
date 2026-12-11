#ifndef ESQ_ARP_SEQ_H
#define ESQ_ARP_SEQ_H
#include "esq_synth.h"

typedef struct {
    uint8_t mode;   /* 0=OFF, 1=ON, 2=HOLD */
    uint8_t dir;    /* 0=UP, 1=DOWN, 2=UPDN, 3=RND, 4=CHORD, 5=ORDER */
    uint8_t oct;    /* 1..4 */
    uint8_t bpm;    /* 50..220 */
    uint8_t held[12];
    uint8_t held_cnt;
    int8_t  step_idx;
    int8_t  step_dir;
    uint8_t last_notes[12];
    uint8_t last_cnt;
} esq_arp_t;

typedef struct {
    uint8_t state;  /* 0=STOP, 1=PLAY, 2=REC */
    uint8_t len;    /* 1..16 */
    uint8_t gate;   /* 20..95 % */
    uint8_t preset; /* 0=USER/CLR, 1=SYNTHWAVE, 2=EBM BASS, 3=ELECTRO */
    uint8_t cur_step;
    uint8_t rec_step;
    uint8_t notes[16][4]; /* 0 = rest */
    uint8_t active_notes[4];
    uint8_t gate_open;
} esq_seq_t;
static void esq_seq_load_preset(esq_seq_t *q, uint8_t pr) {
    static const uint8_t P1[16]={36,36,48,36, 43,43,48,43, 41,41,48,41, 39,39,46,43};
    static const uint8_t P2[16]={36,0,36,48, 36,0,39,36, 41,0,41,48, 43,46,43,39};
    static const uint8_t P3[16]={36,48,36,43, 0,48,39,0, 41,48,41,46, 0,43,39,36};
    q->preset = pr & 3u;
    for (int s=0; s<16; s++) for (int n=0; n<4; n++) q->notes[s][n] = 0;
    if (q->preset == 0) return;
    const uint8_t *src = (q->preset == 1) ? P1 : ((q->preset == 2) ? P2 : P3);
    for (int s=0; s<16; s++) q->notes[s][0] = src[s];
}

static void esq_arp_note_in(esq_arp_t *a, uint8_t note, int on) {
    if (on) {
        if (a->mode == 2 && a->last_cnt == 0) a->held_cnt = 0;
        for (int i=0; i<a->held_cnt; i++) if (a->held[i] == note) return;
        if (a->held_cnt < 12) a->held[a->held_cnt++] = note;
        a->last_cnt = 1;
    } else {
        if (a->mode == 2) { a->last_cnt = 0; return; }
        for (int i=0; i<a->held_cnt; i++) if (a->held[i] == note) {
            for (int j=i; j<a->held_cnt-1; j++) a->held[j] = a->held[j+1];
            a->held_cnt--; break;
        }
    }
}
static void esq_arp_seq_tick(esq_synth_t *s, esq_arp_t *a, esq_seq_t *q, uint8_t part, uint32_t now_ms) {
    static uint32_t last_tick = 0, prng = 0x5151u;
    uint8_t bpm = a->bpm < 50 ? 120 : a->bpm;
    uint32_t step_ms = 15000u / (uint32_t)bpm; /* 16th note ms */
    uint32_t el = now_ms - last_tick;
    if (q->state == 1 && q->gate_open && el >= (step_ms * (uint32_t)q->gate) / 100u) {
        for (int i=0; i<4; i++) if (q->active_notes[i]) { esq_synth_note_off(s, part, q->active_notes[i]); q->active_notes[i] = 0; }
        q->gate_open = 0;
    }
    if (el < step_ms) return;
    last_tick = now_ms;
    if (a->mode > 0 && a->held_cnt > 0) {
        for (int i=0; i<a->last_cnt && i<12; i++) if (a->last_notes[i]) esq_synth_note_off(s, part, a->last_notes[i]);
        a->last_cnt = 0;
        uint8_t sorted[12]; for (int i=0; i<a->held_cnt; i++) sorted[i] = a->held[i];
        if (a->dir != 5) for (int i=0; i<a->held_cnt-1; i++) for (int j=i+1; j<a->held_cnt; j++) if (sorted[j] < sorted[i]) { uint8_t t=sorted[i]; sorted[i]=sorted[j]; sorted[j]=t; }
        int total = (int)a->held_cnt * (int)(a->oct < 1 ? 1 : a->oct);
        if (a->dir == 4) {
            for (int i=0; i<a->held_cnt && i<6; i++) { esq_synth_note_on(s, part, sorted[i], 105); a->last_notes[a->last_cnt++] = sorted[i]; }
        } else {
            if (a->dir == 3) { prng ^= prng << 13; prng ^= prng >> 17; prng ^= prng << 5; a->step_idx = (int8_t)(prng % (uint32_t)total); }
            else if (a->dir == 1) { a->step_idx--; if (a->step_idx < 0) a->step_idx = (int8_t)(total - 1); }
            else if (a->dir == 2) { a->step_idx += (a->step_dir ? -1 : 1); if (a->step_idx >= total) { a->step_idx = (int8_t)(total > 1 ? total - 2 : 0); a->step_dir = 1; } else if (a->step_idx < 0) { a->step_idx = (int8_t)(total > 1 ? 1 : 0); a->step_dir = 0; } }
            else { a->step_idx = (int8_t)((a->step_idx + 1) % total); }
            int idx = a->step_idx % total; if (idx < 0) idx += total;
            uint8_t n = (uint8_t)(sorted[idx % a->held_cnt] + 12 * (idx / a->held_cnt));
            esq_synth_note_on(s, part, n, 105); a->last_notes[0] = n; a->last_cnt = 1;
        }
    }
    if (q->state == 1) {
        uint8_t len = (q->len < 1 || q->len > 16) ? 16 : q->len;
        q->cur_step = (uint8_t)((q->cur_step + 1u) % len);
        for (int i=0; i<4; i++) {
            uint8_t n = q->notes[q->cur_step][i];
            if (n) { esq_synth_note_on(s, part, n, 105); q->active_notes[i] = n; }
        }
        q->gate_open = 1;
    }
}
#endif
