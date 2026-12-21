#include "esq_synth.h"
#include "esq_waves.h"
static int8_t esq_waves_ram[ESQ_NUM_WAVES][ESQ_WAVE_LEN];

/* Pure inline math helpers (zero <math.h> XIP flash calls for AC7911B ISR safety) */
static inline float esq_clampf(float x, float lo, float hi) {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

static inline float esq_fabsf(float x) {
    return (x < 0.0f) ? -x : x;
}

static inline float esq_floorf(float x) {
    int32_t i = (int32_t)x;
    return (x < (float)i) ? (float)(i - 1) : (float)i;
}

static inline float esq_ftz(float x){return(x>-1e-12f&&x<1e-12f)?0.0f:x;}
static inline float esq_softclip(float x) {
    return x / (1.0f + esq_fabsf(x));
}

static inline float esq_exp2f(float p) {
    if (p < -20.0f) p = -20.0f;
    if (p > 20.0f)  p = 20.0f;
    float ip = esq_floorf(p);
    float fp = p - ip;
    int32_t exp_bits = ((int32_t)ip + 127) << 23;
    union { int32_t i; float f; } u;
    u.i = exp_bits;
    float frac = 1.0f + fp * (0.69314718f + fp * (0.24022651f + fp * 0.05550411f));
    return u.f * frac;
}

/* Fast sine for phase in [0, 1) */
static inline float esq_sinf_unit(float phase) {
    float x = phase - esq_floorf(phase);
    float s = (x < 0.5f) ? (x * 2.0f) : ((1.0f - x) * 2.0f);
    float sign = (x < 0.5f) ? 1.0f : -1.0f;
    float p = 4.0f * s * (1.0f - s);
    return sign * (0.775f * p + 0.225f * p * p);
}

/* Fast tan(x) approximation for filter pre-warping (x in [0, 1.4]) */
static inline float esq_tanf(float x) {
    if (x > 1.38f) x = 1.38f;
    float x2 = x * x;
    return x * (1.0f + x2 * (0.3333333f + x2 * (0.1333333f + x2 * 0.0539683f)));
}

static inline uint32_t next_prng(esq_synth_t *s) {
    uint32_t x = s->prng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    s->prng_state = x ? x : 0x12345678u;
    return s->prng_state;
}

static inline int16_t float_to_s16(float x) {
    return (int16_t)(esq_clampf(x, -1.0f, 1.0f) * 32767.0f);
}

static inline float s16_to_float(int16_t x) {
    return (float)x * (1.0f / 32768.0f);
}

static inline float quantize_8bit(float x, float amt) {
    if (amt <= 0.001f) return x;
    float q = esq_floorf(x * 128.0f + 0.5f) * (1.0f / 128.0f);
    return x + amt * (q - x);
}

void esq_patch_init_default(esq_patch_t *p) {
    memset(p, 0, sizeof(esq_patch_t));
    memcpy(p->name, "INIT ESQ", 8);

    p->osc[0].wave  = 0;
    p->osc[0].semi  = 0;
    p->osc[0].fine  = 0;
    p->osc[0].level = 0.90f;

    p->osc[1].wave  = 2;
    p->osc[1].semi  = 0;
    p->osc[1].fine  = 6;
    p->osc[1].level = 0.75f;

    p->osc[2].wave  = 4;
    p->osc[2].semi  = -12;
    p->osc[2].fine  = -4;
    p->osc[2].level = 0.60f;

    p->hard_sync        = 0;
    p->ring_mod         = 0;
    p->grit_mode        = ESQ_GRIT_VINTAGE;
    p->grit_amt         = 0.50f;
    p->pre_drive        = 1.5f;
    p->filter_cutoff    = 0.45f;
    p->filter_res       = 0.30f;
    p->filter_env1_amt  = 0.40f;
    p->filter_lfo_amt   = 0.0f;
    p->filter_key_track = 0.50f;

    for (int i = 0; i < ESQ_NUM_ENVS; i++) {
        p->env[i].l1        = 1.0f;
        p->env[i].l2        = 0.70f;
        p->env[i].l3        = 0.70f;
        p->env[i].t1        = 0.02f;
        p->env[i].t2        = 0.25f;
        p->env[i].t3        = 0.40f;
        p->env[i].t4        = 0.35f;
        p->env[i].vel_scale = 0.50f;
    }

    for (int i = 0; i < ESQ_NUM_LFOS; i++) {
        p->lfo[i].wave    = 0;
        p->lfo[i].rate_hz = 3.5f;
        p->lfo[i].depth   = 0.0f;
    }

    p->pan        = 0.0f;
    p->fx_send    = 0.40f;
    p->master_vol = 0.85f;
}

void esq_synth_init(esq_synth_t *s, float sample_rate) {
    memcpy(esq_waves_ram, esq_waves, sizeof(esq_waves_ram));
    memset(s, 0, sizeof(esq_synth_t));
    s->sample_rate     = (sample_rate > 8000.0f) ? sample_rate : 44100.0f;
    s->inv_sample_rate = 1.0f / s->sample_rate;
    s->prng_state      = 0xACE1u;

    for (int i = 0; i < ESQ_NUM_PARTS; i++) {
        esq_patch_init_default(&s->parts[i]);
    }

    s->fx.chorus_mix   = 0.35f;
    s->fx.chorus_rate  = 0.80f;
    s->fx.delay_mix    = 0.25f;
    s->fx.delay_time_s = 0.35f;
    s->fx.delay_fb     = 0.35f;
    s->fx.reverb_mix   = 0.30f;
    s->fx.reverb_size  = 0.72f;
}

void esq_synth_load_part_patch(esq_synth_t *s, uint8_t part, const esq_patch_t *p) {
    if (part >= ESQ_NUM_PARTS || !p) return;
    memcpy(&s->parts[part], p, sizeof(esq_patch_t));
}
static inline void env_trigger_stage(esq_env_state_t *es, uint8_t stage, float target, float time_s, float sr) {
    es->stage  = stage;
    es->target = target;
    float samples = (time_s < 0.0015f ? 0.0015f : time_s) * sr;
    es->inc = (target - es->level) / samples;
}

static inline float env_tick(esq_env_state_t *es, const esq_env_params_t *ep, float sr) {
    if (es->stage == 0) return 0.0f;
    es->level += es->inc;
    int reached = (es->inc >= 0.0f) ? (es->level >= es->target) : (es->level <= es->target);
    if (reached) {
        es->level = es->target;
        if (es->stage == 1)      env_trigger_stage(es, 2, ep->l2, ep->t2, sr);
        else if (es->stage == 2) env_trigger_stage(es, 3, ep->l3, ep->t3, sr);
        else if (es->stage == 3) es->inc = 0.0f;
        else if (es->stage == 4) { es->stage = 0; es->level = 0.0f; es->inc = 0.0f; }
    }
    return es->level;
}

static inline float lfo_tick(esq_synth_t *s, esq_lfo_state_t *ls, const esq_lfo_params_t *lp) {
    float rate = lp->rate_hz;
    if (lp->humanize) {
        float jitter = ((float)(next_prng(s) & 0xFFu) * (1.0f / 255.0f) - 0.5f) * 0.06f;
        rate *= (1.0f + jitter);
    }
    float prev = ls->phase;
    ls->phase += rate * s->inv_sample_rate;
    int wrapped = 0;
    if (ls->phase >= 1.0f) {
        ls->phase -= esq_floorf(ls->phase);
        wrapped = 1;
    }
    float raw = 0.0f;
    switch (lp->wave & 3u) {
        case 0: raw = (ls->phase < 0.5f) ? (4.0f * ls->phase - 1.0f) : (3.0f - 4.0f * ls->phase); break;
        case 1: raw = 2.0f * ls->phase - 1.0f; break;
        case 2: raw = (ls->phase < 0.5f) ? 1.0f : -1.0f; break;
        default:
            if (wrapped || prev == 0.0f) {
                ls->sh_val = ((float)(next_prng(s) & 0xFFFFu) * (1.0f / 32768.0f)) - 1.0f;
            }
            raw = ls->sh_val;
            break;
    }
    return raw * lp->depth;
}

void esq_synth_note_on(esq_synth_t *s, uint8_t part, uint8_t note, uint8_t velocity) {
    if (part >= ESQ_NUM_PARTS) return;
    if (velocity == 0) { esq_synth_note_off(s, part, note); return; }

    const esq_patch_t *p = &s->parts[part];
    int chosen = -1;

    for (int i = 0; i < ESQ_MAX_VOICES; i++) {
        if (s->voices[i].active && s->voices[i].part_idx == part && s->voices[i].note == note) {
            chosen = i; break;
        }
    }
    if (chosen < 0) {
        for (int i = 0; i < ESQ_MAX_VOICES; i++) {
            if (!s->voices[i].active) { chosen = i; break; }
        }
    }
    if (chosen < 0) {
        float lowest_rel = 10.0f;
        uint32_t oldest_age = 0xFFFFFFFFu;
        int oldest_idx = 0;
        for (int i = 0; i < ESQ_MAX_VOICES; i++) {
            esq_voice_t *v = &s->voices[i];
            if (v->env[3].stage == 4 && v->env[3].level < lowest_rel) {
                lowest_rel = v->env[3].level;
                chosen = i;
            }
            if (v->age < oldest_age) {
                oldest_age = v->age;
                oldest_idx = i;
            }
        }
        if (chosen < 0) chosen = oldest_idx;
    }

    esq_voice_t *v = &s->voices[chosen];
    int retrigger = v->active;
    v->active     = 1;
    v->part_idx   = part;
    v->note       = note;
    v->velocity   = (float)velocity * (1.0f / 127.0f);
    v->aftertouch = 0.0f;
    v->age        = ++s->age_counter;

    if (!retrigger) {
        for (int o = 0; o < ESQ_NUM_OSCS; o++) v->osc_phase[o] = 0;
        for (int z = 0; z < 4; z++) v->zdf_s[z] = 0.0f;
        for (int l = 0; l < ESQ_NUM_LFOS; l++) { v->lfo[l].phase = 0.0f; v->lfo[l].sh_val = 0.0f; }
    }
    for (int e = 0; e < ESQ_NUM_ENVS; e++) {
        float vel_gain = (1.0f - p->env[e].vel_scale) + (p->env[e].vel_scale * v->velocity);
        if (!retrigger) v->env[e].level = 0.0f;
        env_trigger_stage(&v->env[e], 1, p->env[e].l1 * vel_gain, p->env[e].t1, s->sample_rate);
    }
}

void esq_synth_note_off(esq_synth_t *s, uint8_t part, uint8_t note) {
    for (int i = 0; i < ESQ_MAX_VOICES; i++) {
        esq_voice_t *v = &s->voices[i];
        if (v->active && v->part_idx == part && v->note == note && v->env[3].stage != 4) {
            const esq_patch_t *p = &s->parts[part];
            for (int e = 0; e < ESQ_NUM_ENVS; e++) {
                env_trigger_stage(&v->env[e], 4, 0.0f, p->env[e].t4, s->sample_rate);
            }
        }
    }
}

void esq_synth_poly_aftertouch(esq_synth_t *s, uint8_t part, uint8_t note, uint8_t pressure) {
    for (int i = 0; i < ESQ_MAX_VOICES; i++) {
        esq_voice_t *v = &s->voices[i];
        if (v->active && v->part_idx == part && v->note == note) {
            v->aftertouch = (float)pressure * (1.0f / 127.0f);
        }
    }
}

void esq_synth_all_notes_off(esq_synth_t *s) {
    for (int i = 0; i < ESQ_MAX_VOICES; i++) {
        esq_voice_t *v = &s->voices[i];
        if (v->active && v->env[3].stage != 4) {
            const esq_patch_t *p = &s->parts[v->part_idx];
            for (int e = 0; e < ESQ_NUM_ENVS; e++) {
                env_trigger_stage(&v->env[e], 4, 0.0f, p->env[e].t4, s->sample_rate);
            }
        }
    }
}

void esq_synth_panic(esq_synth_t *s) {
    for (int i = 0; i < ESQ_MAX_VOICES; i++) {
        s->voices[i].active = 0;
        for (int z = 0; z < 4; z++) s->voices[i].zdf_s[z] = 0.0f;
    }
}

uint32_t esq_synth_active_voices(const esq_synth_t *s) {
    uint32_t c = 0;
    for (int i = 0; i < ESQ_MAX_VOICES; i++) if (s->voices[i].active) c++;
    return c;
}

uint32_t esq_synth_part_active_mask(const esq_synth_t *s) {
    uint32_t m = 0;
    for (int i = 0; i < ESQ_MAX_VOICES; i++) {
        if (s->voices[i].active) m |= (1u << s->voices[i].part_idx);
    }
    return m;
}

static inline float read_osc_wave(uint8_t wave_idx, uint32_t phase, float grit_amt) {
    const int8_t *tbl = esq_waves_ram[wave_idx % 48u];
    uint8_t idx0 = (uint8_t)(phase >> 24);
    float s0 = (float)tbl[idx0] * (1.0f / 128.0f);
    if (grit_amt >= 0.99f) return s0;
    uint8_t idx1 = (uint8_t)(idx0 + 1u);
    float frac = (float)((phase >> 16) & 0xFFu) * (1.0f / 256.0f);
    float s1 = (float)tbl[idx1] * (1.0f / 128.0f);
    float interp = s0 + frac * (s1 - s0);
    return interp + grit_amt * (s0 - interp);
}

static inline float zdf_ladder_tick(esq_voice_t *v, float input, float cutoff_hz, float res, float sr) {
    float fc = esq_clampf(cutoff_hz, 25.0f, 0.44f * sr);
    float g  = esq_tanf(3.14159265f * fc / sr);
    float G  = g / (1.0f + g);
    float k  = 3.92f * esq_clampf(res, 0.0f, 1.0f);

    float G2 = G * G;
    float G3 = G2 * G;
    float G4 = G2 * G2;

    float S = G3 * v->zdf_s[0] + G2 * v->zdf_s[1] + G * v->zdf_s[2] + v->zdf_s[3];
    float u = (input - k * esq_softclip(S)) / (1.0f + k * G4);

    for (int stage = 0; stage < 4; stage++) {
        float lp_v = G * (u - v->zdf_s[stage]);
        float lp   = lp_v + v->zdf_s[stage];
        v->zdf_s[stage] = esq_ftz(lp + lp_v);
        u = lp;
    }
    return u;
}

static void fx_process_sample(esq_synth_t *s, float send_in, float *out_wet_l, float *out_wet_r) {
    esq_fx_state_t *st = &s->fx_state;
    const esq_fx_params_t *fp = &s->fx;

    st->chorus_buf[st->chorus_idx] = float_to_s16(send_in);
    st->chorus_lfo_phase += fp->chorus_rate * s->inv_sample_rate;
    if (st->chorus_lfo_phase >= 1.0f) st->chorus_lfo_phase -= 1.0f;

    float lfo_sin = esq_sinf_unit(st->chorus_lfo_phase);
    float d_l = 300.0f + 150.0f * lfo_sin;
    float d_r = 300.0f - 150.0f * lfo_sin;

    uint32_t idx_l0 = (st->chorus_idx - (uint32_t)d_l) & (ESQ_CHORUS_LEN - 1u);
    uint32_t idx_l1 = (idx_l0 - 1u) & (ESQ_CHORUS_LEN - 1u);
    float fl = d_l - esq_floorf(d_l);
    float chor_l = s16_to_float(st->chorus_buf[idx_l0]) * (1.0f - fl) + s16_to_float(st->chorus_buf[idx_l1]) * fl;

    uint32_t idx_r0 = (st->chorus_idx - (uint32_t)d_r) & (ESQ_CHORUS_LEN - 1u);
    uint32_t idx_r1 = (idx_r0 - 1u) & (ESQ_CHORUS_LEN - 1u);
    float fr = d_r - esq_floorf(d_r);
    float chor_r = s16_to_float(st->chorus_buf[idx_r0]) * (1.0f - fr) + s16_to_float(st->chorus_buf[idx_r1]) * fr;

    st->chorus_idx = (st->chorus_idx + 1u) & (ESQ_CHORUS_LEN - 1u);

    float post_chor_l = send_in + fp->chorus_mix * chor_l;
    float post_chor_r = send_in + fp->chorus_mix * chor_r;

    uint32_t d_samples = (uint32_t)(esq_clampf(fp->delay_time_s, 0.02f, 0.49f) * s->sample_rate);
    if (d_samples >= ESQ_DELAY_MAX_LEN) d_samples = ESQ_DELAY_MAX_LEN - 1u;

    uint32_t r_pos = (st->delay_idx + ESQ_DELAY_MAX_LEN - d_samples) % ESQ_DELAY_MAX_LEN;
    float tap_l = s16_to_float(st->delay_l[r_pos]);
    float tap_r = s16_to_float(st->delay_r[r_pos]);

    float fb = esq_clampf(fp->delay_fb, 0.0f, 0.85f);
    st->delay_l[st->delay_idx] = float_to_s16(esq_softclip(post_chor_l + tap_r * fb));
    st->delay_r[st->delay_idx] = float_to_s16(esq_softclip(post_chor_r + tap_l * fb));
    st->delay_idx = (st->delay_idx + 1u) % ESQ_DELAY_MAX_LEN;

    float dly_out_l = tap_l * fp->delay_mix;
    float dly_out_r = tap_r * fp->delay_mix;

    static float rlp=0.0f; rlp += 0.35f * ((0.30f * (post_chor_l + post_chor_r + dly_out_l + dly_out_r)) - rlp); float rev_in = rlp;
    float rev_fb = 0.68f + 0.24f * esq_clampf(fp->reverb_size, 0.0f, 1.0f);
    const float damp = 0.48f;

    float c0 = s16_to_float(st->comb0[st->c0_idx]);
    st->comb_lp[0] = esq_ftz(c0 * (1.0f - damp) + st->comb_lp[0] * damp);
    st->comb0[st->c0_idx] = float_to_s16(esq_softclip(rev_in + st->comb_lp[0] * rev_fb));
    st->c0_idx = (st->c0_idx + 1u) % ESQ_REV_COMB_0;

    float c1 = s16_to_float(st->comb1[st->c1_idx]);
    st->comb_lp[1] = esq_ftz(c1 * (1.0f - damp) + st->comb_lp[1] * damp);
    st->comb1[st->c1_idx] = float_to_s16(esq_softclip(rev_in + st->comb_lp[1] * rev_fb));
    st->c1_idx = (st->c1_idx + 1u) % ESQ_REV_COMB_1;

    float c2 = s16_to_float(st->comb2[st->c2_idx]);
    st->comb_lp[2] = esq_ftz(c2 * (1.0f - damp) + st->comb_lp[2] * damp);
    st->comb2[st->c2_idx] = float_to_s16(esq_softclip(rev_in + st->comb_lp[2] * rev_fb));
st->c2_idx = (st->c2_idx + 1u) % ESQ_REV_COMB_2;
float c3 = s16_to_float(st->comb3[st->c3_idx]);
st->comb_lp[3] = esq_ftz(c3 * (1.0f - damp) + st->comb_lp[3] * damp);
st->comb3[st->c3_idx] = float_to_s16(esq_softclip(rev_in + st->comb_lp[3] * rev_fb));
st->c3_idx = (st->c3_idx + 1u) % ESQ_REV_COMB_3;
float rev_sum_l = 0.5f * (c0 + c2);
float rev_sum_r = 0.5f * (c1 + c3);
float ap0_buf = s16_to_float(st->ap0[st->ap0_idx]);
float ap0_out = -0.5f * rev_sum_l + ap0_buf;
st->ap0[st->ap0_idx] = float_to_s16(esq_softclip(rev_sum_l + 0.5f * ap0_buf));
st->ap0_idx = (st->ap0_idx + 1u) % ESQ_REV_AP_0;
float ap1_buf = s16_to_float(st->ap1[st->ap1_idx]);
float ap1_out = -0.5f * rev_sum_r + ap1_buf;
st->ap1[st->ap1_idx] = float_to_s16(esq_softclip(rev_sum_r + 0.5f * ap1_buf));
st->ap1_idx = (st->ap1_idx + 1u) % ESQ_REV_AP_1;
*out_wet_l = (fp->chorus_mix * chor_l) + dly_out_l + (fp->reverb_mix * ap0_out);
*out_wet_r = (fp->chorus_mix * chor_r) + dly_out_r + (fp->reverb_mix * ap1_out);
}
void esq_synth_render_voices_range(esq_synth_t *s, int vs, int ve, float *ol, float *or_, float *ofx, uint32_t nf) {
    for (uint32_t f = 0; f < nf; f++) { ol[f] = 0.0f; or_[f] = 0.0f; ofx[f] = 0.0f; }
    for (int v_idx = vs; v_idx < ve; v_idx++) {
        esq_voice_t *v = &s->voices[v_idx];
        if (!v->active) continue;
        const esq_patch_t *p = &s->parts[v->part_idx];
        float grit = (p->grit_mode == ESQ_GRIT_VINTAGE) ? esq_clampf(p->grit_amt, 0.0f, 1.0f) : 0.0f;
        float pan = esq_clampf(p->pan, -1.0f, 1.0f), pl = 0.5f * (1.0f - pan), pr = 0.5f * (1.0f + pan);
        float fxs = esq_clampf(p->fx_send, 0.0f, 1.0f), mvol = p->master_vol * 0.42f;
        float osc_lvl[3] = { quantize_8bit(p->osc[0].level, grit), quantize_8bit(p->osc[1].level, grit), quantize_8bit(p->osc[2].level, grit) };
        for (uint32_t blk = 0; blk < nf; blk += 32u) {
            uint32_t end = blk + 32u; if (end > nf) end = nf;
            float dt = (float)(end - blk);
            float env_v[4];
            for (int e = 0; e < 4; e++) {
                esq_env_state_t *es = &v->env[e];
                if (es->stage != 0) {
                    es->level += es->inc * dt;
                    int rch = (es->inc >= 0.0f) ? (es->level >= es->target) : (es->level <= es->target);
                    if (rch) {
                        es->level = es->target;
                        if (es->stage == 1) env_trigger_stage(es, 2, p->env[e].l2, p->env[e].t2, s->sample_rate);
                        else if (es->stage == 2) env_trigger_stage(es, 3, p->env[e].l3, p->env[e].t3, s->sample_rate);
                        else if (es->stage == 3) es->inc = 0.0f;
                        else { es->stage = 0; es->level = 0.0f; es->inc = 0.0f; }
                    }
                }
                env_v[e] = es->level;
            }
            if (v->env[3].stage == 0 || (v->env[3].stage == 4 && env_v[3] < 0.001f)) { v->env[3].stage = 0; v->active = 0; break; }
            float lfo_v[3];
            for (int l = 0; l < 3; l++) {
                esq_lfo_state_t *ls = &v->lfo[l];
                ls->phase += p->lfo[l].rate_hz * dt * s->inv_sample_rate;
                int wr = 0; if (ls->phase >= 1.0f) { ls->phase -= esq_floorf(ls->phase); wr = 1; }
                float rw = (ls->phase < 0.5f) ? (4.0f * ls->phase - 1.0f) : (3.0f - 4.0f * ls->phase);
                if ((p->lfo[l].wave & 3u) == 1u) rw = 2.0f * ls->phase - 1.0f;
                else if ((p->lfo[l].wave & 3u) == 2u) rw = (ls->phase < 0.5f) ? 1.0f : -1.0f;
                else if ((p->lfo[l].wave & 3u) == 3u) { if (wr) ls->sh_val = ((float)(next_prng(s) & 0xFFFFu) * (1.0f / 32768.0f)) - 1.0f; rw = ls->sh_val; }
                lfo_v[l] = rw * p->lfo[l].depth;
            }
            uint32_t inc[3];
            for (int o = 0; o < 3; o++) {
                const esq_osc_params_t *op = &p->osc[o];
                float st = (float)v->note + (float)op->semi + ((float)op->fine * 0.01f) + 12.0f * (env_v[op->env_mod_idx & 3u] * op->env_pitch_amt + lfo_v[op->lfo_mod_idx % 3u] * op->lfo_pitch_amt);
                float fq = esq_clampf(440.0f * esq_exp2f((st - 69.0f) * (1.0f / 12.0f)), 1.0f, 0.45f * s->sample_rate);
                inc[o] = (uint32_t)((fq * s->inv_sample_rate) * 4294967296.0f);
            }
            float ko = ((float)v->note - 60.0f) * (1.0f / 60.0f) * p->filter_key_track;
            float cn = esq_clampf(p->filter_cutoff + env_v[0]*p->filter_env1_amt + lfo_v[0]*p->filter_lfo_amt + ko*0.45f + v->aftertouch*0.28f, 0.0f, 1.0f);
            float fc = esq_clampf(30.0f * esq_exp2f(cn * 8.85f), 25.0f, 0.42f * s->sample_rate);
            float g = esq_tanf(3.14159265f * fc * s->inv_sample_rate), G = g / (1.0f + g), k = 3.85f * esq_clampf(p->filter_res, 0.0f, 0.96f);
            float G2 = G * G, G3 = G2 * G, G4 = G2 * G2;
            float vca = quantize_8bit(esq_clampf(env_v[3], 0.0f, 1.0f), grit) * mvol;
            for (uint32_t f = blk; f < end; f++) {
                uint32_t p0 = v->osc_phase[0], n0 = p0 + inc[0]; v->osc_phase[0] = n0;
                uint32_t n1 = v->osc_phase[1] + inc[1]; if (p->hard_sync && n0 < p0) n1 = 0; v->osc_phase[1] = n1;
                uint32_t n2 = v->osc_phase[2] + inc[2]; v->osc_phase[2] = n2;
                float o0 = read_osc_wave(p->osc[0].wave, n0, grit) * osc_lvl[0];
                float o1 = read_osc_wave(p->osc[1].wave, n1, grit) * osc_lvl[1];
                float o2 = read_osc_wave(p->osc[2].wave, n2, grit) * osc_lvl[2];
                float drv = (o0 + o1 + o2 + (p->ring_mod ? o0 * o1 * 1.4f : 0.0f)) * p->pre_drive;
                drv = esq_softclip(drv + 0.15f * drv * drv);
                float S = G3*v->zdf_s[0] + G2*v->zdf_s[1] + G*v->zdf_s[2] + v->zdf_s[3];
                float u = (drv - k * esq_softclip(S)) / (1.0f + k * G4);
                for (int stg = 0; stg < 4; stg++) { float lpv = G * (u - v->zdf_s[stg]); float lp = lpv + v->zdf_s[stg]; v->zdf_s[stg] = esq_ftz(lp + lpv); u = lp; }
                float vsig = u * vca;
                ol[f] += vsig * pl; or_[f] += vsig * pr; ofx[f] += vsig * fxs;
            }
        }
    }
}
void esq_synth_finish_fx_s24(esq_synth_t *s, const float *l0, const float *r0, const float *fx0, const float *l1, const float *r1, const float *fx1, int32_t *out_lr, uint32_t nf, uint32_t q12) {
    float tg = ((float)q12 / 4096.0f) * 13500000.0f;
    for (uint32_t f = 0; f < nf; f++) {
        s->gain_now += (tg - s->gain_now) * 0.004f;
        float wl = 0.0f, wr = 0.0f;
        fx_process_sample(s, fx0[f] + fx1[f], &wl, &wr);
        out_lr[f*2u] = (int32_t)(esq_softclip(l0[f]+l1[f]+wl) * s->gain_now);
        out_lr[f*2u+1u] = (int32_t)(esq_softclip(r0[f]+r1[f]+wr) * s->gain_now);
    }
}
