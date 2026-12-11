#ifndef ESQ_SYNTH_H
#define ESQ_SYNTH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ESQ_MAX_VOICES      8
#define ESQ_NUM_PARTS       4
#define ESQ_NUM_OSCS        3
#define ESQ_NUM_ENVS        4
#define ESQ_NUM_LFOS        3

#define ESQ_GRIT_CLEAN      0
#define ESQ_GRIT_VINTAGE    1

#define ESQ_CHORUS_LEN      1024
#define ESQ_DELAY_MAX_LEN   22050
#define ESQ_REV_COMB_0      1553
#define ESQ_REV_COMB_1      1637
#define ESQ_REV_COMB_2      1759
#define ESQ_REV_COMB_3      1871
#define ESQ_REV_AP_0        313
#define ESQ_REV_AP_1        431

typedef struct {
    uint8_t wave;
    int8_t  semi;
    int8_t  fine;
    float   level;
    uint8_t env_mod_idx;
    float   env_pitch_amt;
    uint8_t lfo_mod_idx;
    float   lfo_pitch_amt;
} esq_osc_params_t;

typedef struct {
    float l1, l2, l3;
    float t1, t2, t3, t4;
    float vel_scale;
} esq_env_params_t;

typedef struct {
    uint8_t wave;
    float   rate_hz;
    float   depth;
    uint8_t humanize;
} esq_lfo_params_t;

typedef struct {
    char             name[8];
    esq_osc_params_t osc[ESQ_NUM_OSCS];
    uint8_t          hard_sync;
    uint8_t          ring_mod;
    uint8_t          grit_mode;
    float            grit_amt;
    float            pre_drive;
    float            filter_cutoff;
    float            filter_res;
    float            filter_env1_amt;
    float            filter_lfo_amt;
    float            filter_key_track;
    esq_env_params_t env[ESQ_NUM_ENVS];
    esq_lfo_params_t lfo[ESQ_NUM_LFOS];
    float            pan;
    float            fx_send;
    float            master_vol;
} esq_patch_t;

typedef struct {
    float chorus_mix;
    float chorus_rate;
    float delay_mix;
    float delay_time_s;
    float delay_fb;
    float reverb_mix;
    float reverb_size;
} esq_fx_params_t;

typedef struct {
    uint8_t stage;
    float   level;
    float   inc;
    float   target;
} esq_env_state_t;

typedef struct {
    float phase;
    float sh_val;
} esq_lfo_state_t;

typedef struct {
    uint8_t         active;
    uint8_t         part_idx;
    uint8_t         note;
    float           velocity;
    float           aftertouch;
    uint32_t        age;
    uint32_t        osc_phase[ESQ_NUM_OSCS];
    float           zdf_s[4];
    esq_env_state_t env[ESQ_NUM_ENVS];
    esq_lfo_state_t lfo[ESQ_NUM_LFOS];
} esq_voice_t;

typedef struct {
    int16_t  chorus_buf[ESQ_CHORUS_LEN];
    uint32_t chorus_idx;
    float    chorus_lfo_phase;
    int16_t  delay_l[ESQ_DELAY_MAX_LEN];
    int16_t  delay_r[ESQ_DELAY_MAX_LEN];
    uint32_t delay_idx;
    int16_t  comb0[ESQ_REV_COMB_0];
    int16_t  comb1[ESQ_REV_COMB_1];
    int16_t  comb2[ESQ_REV_COMB_2];
    int16_t  comb3[ESQ_REV_COMB_3];
    int16_t  ap0[ESQ_REV_AP_0];
    int16_t  ap1[ESQ_REV_AP_1];
    uint32_t c0_idx, c1_idx, c2_idx, c3_idx;
    uint32_t ap0_idx, ap1_idx;
    float    comb_lp[4];
} esq_fx_state_t;

typedef struct {
    float           sample_rate;
    float           inv_sample_rate;
    uint32_t        age_counter;
    uint32_t        prng_state;
    float           gain_now;
    esq_patch_t     parts[ESQ_NUM_PARTS];
    esq_fx_params_t fx;
    esq_fx_state_t  fx_state;
    esq_voice_t     voices[ESQ_MAX_VOICES];
} esq_synth_t;

void     esq_synth_init(esq_synth_t *s, float sample_rate);
void     esq_patch_init_default(esq_patch_t *p);
void     esq_synth_load_part_patch(esq_synth_t *s, uint8_t part, const esq_patch_t *p);
void     esq_synth_note_on(esq_synth_t *s, uint8_t part, uint8_t note, uint8_t velocity);
void     esq_synth_note_off(esq_synth_t *s, uint8_t part, uint8_t note);
void     esq_synth_poly_aftertouch(esq_synth_t *s, uint8_t part, uint8_t note, uint8_t pressure);
void     esq_synth_all_notes_off(esq_synth_t *s);
void     esq_synth_panic(esq_synth_t *s);
uint32_t esq_synth_active_voices(const esq_synth_t *s);
uint32_t esq_synth_part_active_mask(const esq_synth_t *s);
void esq_synth_render_voices_range(esq_synth_t *s, int v_start, int v_end, float *out_l, float *out_r, float *out_fx, uint32_t num_frames);
void esq_synth_finish_fx_s24(esq_synth_t *s, const float *l0, const float *r0, const float *fx0, const float *l1, const float *r1, const float *fx1, int32_t *out_lr, uint32_t num_frames, uint32_t master_q12);
int      esq_synth_import_sysex_patch(esq_patch_t *out_patch, const uint8_t *syx_data, uint32_t len);

void esq_synth_render_voices_range(esq_synth_t *s,int vs,int ve,float *ol,float *or_,float *ofx,uint32_t nf);
void esq_synth_finish_fx_s24(esq_synth_t *s,const float *l0,const float *r0,const float *fx0,const float *l1,const float *r1,const float *fx1,int32_t *out_lr,uint32_t nf,uint32_t q12);
#ifdef __cplusplus
}
#endif

#endif
