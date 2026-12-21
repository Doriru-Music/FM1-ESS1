#include "splash_img.h"
static uint32_t splash_end;
#include "esq_synth.h"
#include "esq_waves.h"
#include "esq_synth.c"
#include "esq_arp_seq.h"
static esq_arp_t arp={0,0,1,120,{0},0,-1,0,{0},0};
static esq_seq_t seq={0,16,65,1,0,0,{{0}},{0},0};

#define SET_MAGIC           0x45535331u
#define NUM_FACTORY_PRESETS 12
#define NUM_USER_SLOTS      8
#define NUM_TOTAL_PATCHES   (NUM_FACTORY_PRESETS + NUM_USER_SLOTS)
#define NUM_EDIT_PAGES      10

#define VFD_BG        RGB(4, 14, 16)
#define VFD_PANEL     RGB(8, 26, 30)
#define VFD_SEG_OFF   RGB(12, 42, 46)
#define VFD_CYAN      RGB(24, 255, 200)
#define VFD_CYAN_DIM  RGB(14, 130, 108)
#define VFD_AMBER     RGB(255, 185, 45)
#define VFD_WHITE     RGB(220, 255, 248)

typedef struct {
    uint32_t        magic;
    int8_t          octave;
    uint8_t         active_part;
    uint8_t         page;
    uint8_t         backlight;
    uint8_t         part_ch[ESQ_NUM_PARTS];
    uint8_t         preset_idx[ESQ_NUM_PARTS];
    esq_patch_t     parts[ESQ_NUM_PARTS];
    esq_patch_t     user_patches[NUM_USER_SLOTS];
    esq_fx_params_t fx;
} esq_store_t;

static PLAT_POOL esq_synth_t synth;
static esq_store_t st;
static uint8_t dirty;

static uint16_t vfd_glyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    switch (c) {
        case '0': return 0x0C3Fu; case '1': return 0x0406u; case '2': return 0x00DBu;
        case '3': return 0x008Fu; case '4': return 0x00E6u; case '5': return 0x2069u;
        case '6': return 0x00FDu; case '7': return 0x0007u; case '8': return 0x00FFu;
        case '9': return 0x00EFu; case 'A': return 0x00F7u; case 'B': return 0x128Fu;
        case 'C': return 0x0039u; case 'D': return 0x120Fu; case 'E': return 0x00F9u;
        case 'F': return 0x0071u; case 'G': return 0x00BDu; case 'H': return 0x00F6u;
        case 'I': return 0x1209u; case 'J': return 0x001Eu; case 'K': return 0x2470u;
        case 'L': return 0x0038u; case 'M': return 0x0536u; case 'N': return 0x2136u;
        case 'O': return 0x003Fu; case 'P': return 0x00F3u; case 'Q': return 0x203Fu;
        case 'R': return 0x20F3u; case 'S': return 0x00EDu; case 'T': return 0x1201u;
        case 'U': return 0x003Eu; case 'V': return 0x0C30u; case 'W': return 0x2836u;
        case 'X': return 0x2D00u; case 'Y': return 0x1500u; case 'Z': return 0x0C09u;
        case '-': return 0x00C0u; case '+': return 0x12C0u; case '/': return 0x0C00u;
        case ':': return 0x1200u; default:  return 0x0000u;
    }
}

static void draw_diag(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t col) {
    int32_t steps = (y1 > y0) ? (y1 - y0) : (y0 - y1);
    if (steps < 1) steps = 1;
    for (int32_t i = 0; i <= steps; i++) {
        cv_rect(x0 + ((x1 - x0) * i) / steps, y0 + ((y1 - y0) * i) / steps, 2, 2, col);
    }
}

static void draw_vfd_char(int32_t x, int32_t y, int32_t w, int32_t h, char ch, uint16_t col) {
    uint16_t m = vfd_glyph(ch);
    int32_t mx = x + w / 2, my = y + h / 2, t = 2;
    cv_rect(x + 2, y, w - 4, t, (m & (1u << 0)) ? col : VFD_SEG_OFF);
    cv_rect(x + w - t, y + 2, t, h / 2 - 3, (m & (1u << 1)) ? col : VFD_SEG_OFF);
    cv_rect(x + w - t, my + 1, t, h / 2 - 3, (m & (1u << 2)) ? col : VFD_SEG_OFF);
    cv_rect(x + 2, y + h - t, w - 4, t, (m & (1u << 3)) ? col : VFD_SEG_OFF);
    cv_rect(x, my + 1, t, h / 2 - 3, (m & (1u << 4)) ? col : VFD_SEG_OFF);
    cv_rect(x, y + 2, t, h / 2 - 3, (m & (1u << 5)) ? col : VFD_SEG_OFF);
    cv_rect(x + 2, my - 1, w / 2 - 3, t, (m & (1u << 6)) ? col : VFD_SEG_OFF);
    cv_rect(mx + 1, my - 1, w / 2 - 3, t, (m & (1u << 7)) ? col : VFD_SEG_OFF);
    cv_rect(mx - 1, y + 2, t, h / 2 - 3, (m & (1u << 9)) ? col : VFD_SEG_OFF);
    cv_rect(mx - 1, my + 1, t, h / 2 - 3, (m & (1u << 12)) ? col : VFD_SEG_OFF);
    draw_diag(x + 3, y + 3, mx - 2, my - 2, (m & (1u << 8)) ? col : VFD_SEG_OFF);
    draw_diag(x + w - 4, y + 3, mx + 2, my - 2, (m & (1u << 10)) ? col : VFD_SEG_OFF);
    draw_diag(x + 3, y + h - 4, mx - 2, my + 2, (m & (1u << 11)) ? col : VFD_SEG_OFF);
    draw_diag(x + w - 4, y + h - 4, mx + 2, my + 2, (m & (1u << 13)) ? col : VFD_SEG_OFF);
}

static void draw_vfd_str(int32_t x, int32_t y, int32_t cw, int32_t ch, int32_t gap, const char *s, int n, uint16_t col) {
    for (int i = 0; i < n; i++) {
        draw_vfd_char(x + i * (cw + gap), y, cw, ch, (s && s[i]) ? s[i] : ' ', col);
    }
}
static void load_patch_slot(esq_patch_t *p, uint8_t idx) {
    if (idx >= NUM_FACTORY_PRESETS) {
        memcpy(p, &st.user_patches[(idx - NUM_FACTORY_PRESETS) % NUM_USER_SLOTS], sizeof(esq_patch_t));
        return;
    }
    esq_patch_init_default(p);
    switch (idx) {
        case 0:
            memcpy(p->name, "BRASS 86", 8);
            p->osc[0].wave = 0; p->osc[1].wave = 2; p->osc[1].semi = 7; p->osc[1].fine = 8; p->osc[2].wave = 8; p->osc[2].semi = -12;
            p->hard_sync = 1; p->pre_drive = 1.7f; p->filter_cutoff = 0.28f; p->filter_res = 0.45f; p->filter_env1_amt = 0.55f;
            p->env[0].t1 = 0.14f; p->env[0].t2 = 0.55f; p->env[0].l2 = 0.35f; p->env[3].t1 = 0.04f; p->env[3].t4 = 0.45f;
            break;
        case 1:
            memcpy(p->name, "DOC BASS", 8);
            p->osc[0].wave = 0; p->osc[0].semi = -12; p->osc[1].wave = 22; p->osc[1].semi = -12; p->osc[1].fine = 7; p->osc[2].wave = 1; p->osc[2].semi = -24;
            p->grit_amt = 0.70f; p->pre_drive = 2.3f; p->filter_cutoff = 0.22f; p->filter_res = 0.58f; p->filter_env1_amt = 0.62f;
            p->env[0].t1 = 0.005f; p->env[0].t2 = 0.24f; p->env[0].l2 = 0.10f; p->env[3].t1 = 0.005f; p->env[3].t4 = 0.16f; p->fx_send = 0.08f;
            break;
        case 2:
            memcpy(p->name, "BELL RM ", 8);
            p->osc[0].wave = 16; p->osc[1].wave = 5; p->osc[1].semi = 19; p->osc[2].wave = 17; p->ring_mod = 1; p->grit_amt = 0.65f;
            p->filter_cutoff = 0.68f; p->filter_res = 0.20f; p->env[3].t1 = 0.004f; p->env[3].t2 = 0.50f; p->env[3].l2 = 0.0f; p->env[3].t4 = 0.65f; p->fx_send = 0.85f;
            break;
        case 3:
            memcpy(p->name, "DIGI EP ", 8);
            p->osc[0].wave = 21; p->osc[1].wave = 16; p->osc[1].semi = 12; p->osc[1].level = 0.45f; p->osc[2].wave = 5;
            p->filter_cutoff = 0.48f; p->filter_res = 0.18f; p->filter_env1_amt = 0.35f; p->env[3].t1 = 0.005f; p->env[3].t2 = 0.65f; p->env[3].l2 = 0.25f;
            break;
        case 4:
            memcpy(p->name, "REESE 80", 8);
            p->osc[0].wave = 0; p->osc[0].semi = -12; p->osc[0].fine = -14; p->osc[1].wave = 0; p->osc[1].semi = -12; p->osc[1].fine = 14; p->osc[2].wave = 23; p->osc[2].semi = -12;
            p->grit_amt = 0.80f; p->pre_drive = 2.6f; p->filter_cutoff = 0.34f; p->filter_res = 0.52f; p->lfo[0].rate_hz = 1.4f; p->filter_lfo_amt = 0.18f;
            break;
        case 5:
            memcpy(p->name, "VOX AA  ", 8);
            p->osc[0].wave = 12; p->osc[1].wave = 15; p->osc[1].fine = 9; p->osc[2].wave = 5; p->osc[2].semi = -12;
            p->filter_cutoff = 0.52f; p->filter_res = 0.38f; p->env[3].t1 = 0.25f; p->env[3].t4 = 0.80f; p->fx_send = 0.85f;
            break;
        case 6:
            memcpy(p->name, "STRINGS ", 8);
            p->osc[0].wave = 0; p->osc[0].fine = -8; p->osc[1].wave = 28; p->osc[1].fine = 8; p->osc[2].wave = 29;
            p->filter_cutoff = 0.44f; p->filter_res = 0.25f; p->env[3].t1 = 0.28f; p->env[3].l2 = 0.85f; p->env[3].t4 = 0.90f; p->fx_send = 0.85f;
            break;
        case 7:
            memcpy(p->name, "METALLIC", 8);
            p->osc[0].wave = 18; p->osc[1].wave = 19; p->osc[1].semi = 7; p->osc[2].wave = 20; p->ring_mod = 1; p->grit_amt = 0.75f;
            p->filter_cutoff = 0.58f; p->filter_res = 0.42f; p->env[3].t1 = 0.01f; p->env[3].l2 = 0.30f; p->env[3].t4 = 0.55f;
            break;
        case 8:
            memcpy(p->name, "HOLLOW  ", 8);
            p->osc[0].wave = 30; p->osc[1].wave = 3; p->osc[1].fine = 11; p->osc[2].wave = 14; p->osc[2].semi = -12;
            p->filter_cutoff = 0.38f; p->filter_res = 0.35f; p->env[3].t1 = 0.35f; p->env[3].t4 = 1.10f; p->fx_send = 0.90f;
            break;
        case 9:
            memcpy(p->name, "ACID 80 ", 8);
            p->osc[0].wave = 0; p->osc[0].semi = -12; p->osc[1].wave = 1; p->osc[1].semi = -12; p->osc[1].level = 0.50f; p->osc[2].level = 0.0f;
            p->grit_amt = 0.60f; p->pre_drive = 2.8f; p->filter_cutoff = 0.18f; p->filter_res = 0.78f; p->filter_env1_amt = 0.72f;
            p->env[0].t1 = 0.004f; p->env[0].t2 = 0.22f; p->env[0].l2 = 0.05f; p->env[3].t1 = 0.004f; p->env[3].t4 = 0.14f;
            break;
        case 10:
            memcpy(p->name, "ORGAN 1 ", 8);
            p->osc[0].wave = 8; p->osc[1].wave = 9; p->osc[1].semi = 12; p->osc[2].wave = 6; p->osc[2].semi = -12;
            p->filter_cutoff = 0.72f; p->filter_res = 0.10f; p->env[3].t1 = 0.015f; p->env[3].l2 = 0.95f; p->env[3].t4 = 0.15f;
            break;
        default:
            memcpy(p->name, "CHOIR 80", 8);
            p->osc[0].wave = 13; p->osc[1].wave = 15; p->osc[1].fine = -10; p->osc[2].wave = 12; p->osc[2].fine = 10;
            p->filter_cutoff = 0.46f; p->filter_res = 0.28f; p->env[3].t1 = 0.30f; p->env[3].t4 = 0.95f; p->fx_send = 0.95f;
            break;
    }
}

static void sync_synth_state(void) {
    for (uint8_t i = 0; i < ESQ_NUM_PARTS; i++) esq_synth_load_part_patch(&synth, i, &st.parts[i]);
    synth.fx = st.fx;
}

static void store_defaults(void) {
    memset(&st, 0, sizeof(st));
    st.magic = SET_MAGIC; st.backlight = 16;
    static const uint8_t def_p[ESQ_NUM_PARTS] = {1, 0, 2, 3};
    for (uint8_t i = 0; i < ESQ_NUM_PARTS; i++) {
        st.part_ch[i] = i;
        st.preset_idx[i] = def_p[i];
        load_patch_slot(&st.parts[i], def_p[i]);
    }
    for (uint8_t u = 0; u < NUM_USER_SLOTS; u++) {
        esq_patch_init_default(&st.user_patches[u]);
        memcpy(st.user_patches[u].name, "USER 01 ", 8);
        st.user_patches[u].name[6] = (char)('1' + u);
    }
    st.fx.chorus_mix = 0.35f; st.fx.chorus_rate = 0.80f;
    st.fx.delay_mix = 0.25f; st.fx.delay_time_s = 0.35f; st.fx.delay_fb = 0.35f;
    st.fx.reverb_mix = 0.32f; st.fx.reverb_size = 0.74f;
}

static void store_load(void) {
    if (plat_store_load(OBJ_SETTINGS, &st, sizeof(st)) != (int)sizeof(st) ||
        st.magic != SET_MAGIC || st.octave < -2 || st.octave > 2 ||
        st.active_part >= ESQ_NUM_PARTS || st.page >= NUM_EDIT_PAGES) {
        store_defaults();
    }
    plat_backlight(st.backlight ? st.backlight : 16);
    sync_synth_state();
}
static volatile uint32_t midi_rx_flash[ESQ_NUM_PARTS];
static struct {
    char msg[2][20]; uint32_t msg_until;
    uint32_t keys, btn;
    uint8_t save_mode, save_slot, name_pos, redraw;
    char save_name[9];
} ui;

static void poll_midi_isr(void) {
    uint32_t pkt; int port;
    while (plat_midi_in(&pkt, &port)) {
        uint8_t st_b = (uint8_t)((pkt >> 8) & 0xFFu);
        uint8_t d1 = (uint8_t)((pkt >> 16) & 0x7Fu), d2 = (uint8_t)((pkt >> 24) & 0x7Fu);
        uint8_t cmd = st_b & 0xF0u, ch = st_b & 0x0Fu;
        for (uint8_t p = 0; p < ESQ_NUM_PARTS; p++) {
            if (st.part_ch[p] != ch) continue;
            if (cmd == 0x90u && d2 > 0) { esq_synth_note_on(&synth, p, d1, d2); midi_rx_flash[p] = 8u; }
            else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0)) esq_synth_note_off(&synth, p, d1);
            else if (cmd == 0xB0u && d1 == 123u) esq_synth_all_notes_off(&synth);
        }
    }
}

void app_render(int32_t *lr,uint32_t n,uint32_t q12){poll_midi_isr();uint32_t o=0;static float l0[256],r0[256],fx0[256],z[256];while(o<n){uint32_t c=n-o;if(c>256u)c=256u;esq_synth_render_voices_range(&synth,0,8,l0,r0,fx0,c);esq_synth_finish_fx_s24(&synth,l0,r0,fx0,z,z,z,lr+o*2u,c,q12);o+=c;}}
void app_panic(void){esq_synth_all_notes_off(&synth);}
void app_init(void){esq_synth_init(&synth,44100.0f);store_load();}
static float clampf_ui(float v, float lo, float hi) { return (v < lo) ? lo : ((v > hi) ? hi : v); }
static float step_exp(float cur, int32_t d, float lo, float hi) {
    float step = 0.004f + cur * 0.08f;
    return clampf_ui(cur + (float)d * step, lo, hi);
}
static void show_msg(const char *a, const char *b) {
    uint32_t i;
    for (i = 0; i < 19u && a && a[i]; i++) ui.msg[0][i] = a[i]; ui.msg[0][i] = 0;
    for (i = 0; i < 19u && b && b[i]; i++) ui.msg[1][i] = b[i]; ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1200u; ui.redraw = 1;
}

static void adjust_knob(uint8_t knob, int32_t delta) {
    static const char CHARSET[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+/";
    if (ui.save_mode) {
        if (knob == 0) ui.save_slot = (uint8_t)((ui.save_slot + delta + NUM_USER_SLOTS) % NUM_USER_SLOTS);
        if (knob == 1) ui.name_pos  = (uint8_t)((ui.name_pos + delta + 8) & 7);
        if (knob == 2) {
            int idx = 0, len = (int)(sizeof(CHARSET) - 1);
            for (int i = 0; i < len; i++) if (CHARSET[i] == ui.save_name[ui.name_pos]) idx = i;
            idx = (idx + delta + len) % len;
            ui.save_name[ui.name_pos] = CHARSET[idx];
        }
        ui.redraw = 1;
        return;
    }

    esq_patch_t *p = &st.parts[st.active_part];
    float d = (float)delta;
    switch (st.page) {
        case 0:
            if (knob == 0) p->filter_cutoff   = clampf_ui(p->filter_cutoff + d * 0.01f, 0.0f, 1.0f);
            if (knob == 1) p->filter_res      = clampf_ui(p->filter_res + d * 0.01f, 0.0f, 0.98f);
            if (knob == 2) p->filter_env1_amt = clampf_ui(p->filter_env1_amt + d * 0.01f, -1.0f, 1.0f);
            if (knob == 3) { p->grit_amt = clampf_ui(p->grit_amt + d * 0.01f, 0.0f, 1.0f); p->grit_mode = (p->grit_amt > 0.02f) ? ESQ_GRIT_VINTAGE : ESQ_GRIT_CLEAN; }
            break;
        case 1:
            if (knob == 0) p->osc[0].wave = (uint8_t)((p->osc[0].wave + delta + 48) % 48);
            if (knob == 1) p->osc[1].wave = (uint8_t)((p->osc[1].wave + delta + 48) % 48);
            if (knob == 2) { int32_t s = (int32_t)p->osc[1].semi + delta; p->osc[1].semi = (int8_t)(s < -24 ? -24 : (s > 24 ? 24 : s)); }
            if (knob == 3) { int32_t m = ((p->hard_sync ? 1 : 0) | (p->ring_mod ? 2 : 0)) + delta; m = m < 0 ? 0 : (m > 3 ? 3 : m); p->hard_sync = m & 1; p->ring_mod = (m >> 1) & 1; }
            break;
        case 2:
            if (knob == 0) p->osc[2].wave  = (uint8_t)((p->osc[2].wave + delta + 48) % 48);
            if (knob == 1) { int32_t s = (int32_t)p->osc[2].semi + delta; p->osc[2].semi = (int8_t)(s < -24 ? -24 : (s > 24 ? 24 : s)); }
            if (knob == 2) p->osc[2].level = clampf_ui(p->osc[2].level + d * 0.01f, 0.0f, 1.0f);
            if (knob == 3) p->pre_drive    = clampf_ui(p->pre_drive + d * 0.1f, 1.0f, 4.0f);
            break;
        case 3:
            if (knob == 0) p->env[3].t1 = step_exp(p->env[3].t1, delta, 0.002f, 3.0f);
            if (knob == 1) p->env[3].t2 = step_exp(p->env[3].t2, delta, 0.005f, 3.0f);
            if (knob == 2) p->env[3].l2 = p->env[3].l3 = clampf_ui(p->env[3].l2 + d * 0.01f, 0.0f, 1.0f);
            if (knob == 3) p->env[3].t4 = step_exp(p->env[3].t4, delta, 0.005f, 4.0f);
            break;
        case 4:
            if (knob == 0) p->env[0].t1 = step_exp(p->env[0].t1, delta, 0.002f, 3.0f);
            if (knob == 1) p->env[0].t2 = step_exp(p->env[0].t2, delta, 0.005f, 3.0f);
            if (knob == 2) p->env[0].l2 = p->env[0].l3 = clampf_ui(p->env[0].l2 + d * 0.01f, 0.0f, 1.0f);
            if (knob == 3) p->env[0].t4 = step_exp(p->env[0].t4, delta, 0.005f, 4.0f);
            break;
        case 5:
            if (knob == 0) p->lfo[0].wave    = (uint8_t)((p->lfo[0].wave + delta + 4) & 3);
            if (knob == 1) p->lfo[0].rate_hz = clampf_ui(p->lfo[0].rate_hz + d * 0.35f, 0.1f, 20.0f);
            if (knob == 2) { p->filter_lfo_amt = clampf_ui(p->filter_lfo_amt + d * 0.01f, -1.0f, 1.0f); p->lfo[0].depth = 1.0f; }
            if (knob == 3) { p->osc[1].lfo_pitch_amt = clampf_ui(p->osc[1].lfo_pitch_amt + d * 0.01f, 0.0f, 0.25f); p->lfo[0].depth = 1.0f; }
            break;
        case 6:
            if (knob == 0) st.fx.chorus_mix = clampf_ui(st.fx.chorus_mix + d * 0.01f, 0.0f, 1.0f);
            if (knob == 1) st.fx.delay_mix  = clampf_ui(st.fx.delay_mix + d * 0.01f, 0.0f, 1.0f);
            if (knob == 2) st.fx.reverb_mix = clampf_ui(st.fx.reverb_mix + d * 0.01f, 0.0f, 1.0f);
            if (knob == 3) p->fx_send       = clampf_ui(p->fx_send + d * 0.01f, 0.0f, 1.0f);
            break;
        case 7:
            if (knob == 0) { int32_t bl = (int32_t)st.backlight + delta * 4; st.backlight = (uint8_t)(bl < 4 ? 4 : (bl > 16 ? 16 : bl)); plat_backlight(st.backlight); }
            if (knob == 1) st.part_ch[st.active_part] = (uint8_t)((st.part_ch[st.active_part] + delta + 16) & 15);
            if (knob == 2) p->pan = clampf_ui(p->pan + d * 0.02f, -1.0f, 1.0f);
            if (knob == 3 && delta > 0) { esq_patch_init_default(p); show_msg("INIT", "PATCH"); } break;
        case 8: if(knob==0){arp.mode=(uint8_t)((arp.mode+delta+3)%3);if(!arp.mode){arp.held_cnt=0;esq_synth_all_notes_off(&synth);}} if(knob==1)arp.dir=(uint8_t)((arp.dir+delta+6)%6); if(knob==2){int o=(int)arp.oct+delta;arp.oct=(uint8_t)(o<1?1:(o>4?4:o));} if(knob==3){int b2=(int)arp.bpm+delta*2;arp.bpm=(uint8_t)(b2<50?50:(b2>220?220:b2));} break;
        case 9: if(knob==0){seq.state=(uint8_t)((seq.state+delta+3)%3);seq.rec_step=0;if(!seq.state)esq_synth_all_notes_off(&synth);} if(knob==1){int l2=(int)seq.len+delta;seq.len=(uint8_t)(l2<1?1:(l2>16?16:l2));} if(knob==2){int g2=(int)seq.gate+delta*5;seq.gate=(uint8_t)(g2<20?20:(g2>95?95:g2));} if(knob==3)esq_seq_load_preset(&seq,(uint8_t)(seq.preset+delta+4)); break;
    }
    dirty = 1; ui.redraw = 1;
    uint32_t f = plat_lock(); sync_synth_state(); plat_unlock(f);
}
static void handle_input(void) {
    uint32_t btn = plat_buttons();
    touch_poll();
    uint32_t keys = touch_keys();

    for (uint32_t k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        uint8_t note = (uint8_t)(53 + (int32_t)k + 12 * st.octave);
        uint8_t ch = st.part_ch[st.active_part];
        if ((keys & bit) && !(ui.keys & bit)) {
            uint8_t vel = touch_vel(k); if (!vel) vel = 100;
            uint32_t f = plat_lock(); if(arp.mode>0)esq_arp_note_in(&arp,note,1);else esq_synth_note_on(&synth,st.active_part,note,vel);if(seq.state==2){for(int k2=0;k2<4;k2++)if(!seq.notes[seq.rec_step][k2]){seq.notes[seq.rec_step][k2]=note;break;}} plat_unlock(f);
            plat_midi_send(0x09u | ((0x90u | ch) << 8) | ((uint32_t)note << 16) | ((uint32_t)vel << 24), TO_USB | TO_BLE);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            uint32_t f = plat_lock(); if(arp.mode>0){esq_arp_note_in(&arp,note,0);if(arp.mode==1&&arp.held_cnt==0)esq_synth_all_notes_off(&synth);}else esq_synth_note_off(&synth,st.active_part,note);if(seq.state==2&&!(keys&((1u<<NKEYS)-1u))){seq.rec_step=(uint8_t)((seq.rec_step+1u)&15u);ui.redraw=1;} plat_unlock(f);
            plat_midi_send(0x08u | ((0x80u | ch) << 8) | ((uint32_t)note << 16), TO_USB | TO_BLE);
        }
    }

    for (uint32_t b = 0; b < NB; b++) {
        uint32_t bit = 1u << b;
        if (!(btn & bit) || (ui.btn & bit)) continue;

        if (b == B_ARP) { ui.save_mode = 0; st.page = 8; ui.redraw = 1; } else if (b == B_SEQ) { ui.save_mode = 0; st.page = 9; ui.redraw = 1;
        } else if (b == B_HOME) {
            ui.save_mode = 0; st.page = 0; ui.redraw = 1;
        } else if (b == B_OCTDN && st.octave > -2) {
            uint32_t f = plat_lock(); esq_synth_all_notes_off(&synth); plat_unlock(f);
            st.octave--; dirty = 1; show_msg("OCTAVE", st.octave == -1 ? "-1" : (st.octave == -2 ? "-2" : "0"));
        } else if (b == B_OCTUP && st.octave < 2) {
            uint32_t f = plat_lock(); esq_synth_all_notes_off(&synth); plat_unlock(f);
            st.octave++; dirty = 1; show_msg("OCTAVE", st.octave == 1 ? "+1" : (st.octave == 2 ? "+2" : "0"));
        } else if (b == B_EDIT) {
            ui.save_mode = 0; st.page = (uint8_t)((st.page < 2) ? (st.page + 1) : 0); ui.redraw = 1;
        } else if (b == B_ENV) {
            ui.save_mode = 0; st.page = (uint8_t)((st.page == 3) ? 4 : 3); ui.redraw = 1;
        } else if (b == B_LFO) {
            ui.save_mode = 0; st.page = 5; ui.redraw = 1;
        } else if (b == B_FX) {
            ui.save_mode = 0; st.page = 6; ui.redraw = 1;
        } else if (b == B_GLO) {
            ui.save_mode = 0; st.page = 7; ui.redraw = 1;
        } else if (b == B_SEL) {
            ui.save_mode = 0; st.active_part = (uint8_t)((st.active_part + 1u) % ESQ_NUM_PARTS); ui.redraw = 1;
        } else if (b == B_SAVE) {
            if (!ui.save_mode) {
                ui.save_mode = 1; ui.name_pos = 0;
                memcpy(ui.save_name, st.parts[st.active_part].name, 8); ui.save_name[8] = 0;
                ui.redraw = 1;
            } else {
                memcpy(st.parts[st.active_part].name, ui.save_name, 8);
                memcpy(&st.user_patches[ui.save_slot], &st.parts[st.active_part], sizeof(esq_patch_t));
                st.preset_idx[st.active_part] = (uint8_t)(NUM_FACTORY_PRESETS + ui.save_slot);
                ui.save_mode = 0;
                if (plat_store_save(OBJ_SETTINGS, &st, sizeof(st)) == 0) {
                    dirty = 0;
                    char ustr[8] = "USER 01"; ustr[6] = (char)('1' + ui.save_slot);
                    show_msg("SAVED TO", ustr);
                } else show_msg("SAVE", "ERROR");
            }
        }
    }

    int32_t e_sel = plat_enc(EN_SELECT);
    if (e_sel != 0) {
        int32_t np = ((int32_t)st.active_part + e_sel) % ESQ_NUM_PARTS;
        if (np < 0) np += ESQ_NUM_PARTS;
        st.active_part = (uint8_t)np; ui.redraw = 1;
    }

    int32_t e_pre = plat_enc(EN_PRESET);
    if (e_pre != 0 && !ui.save_mode) {
        int32_t idx = ((int32_t)st.preset_idx[st.active_part] + e_pre) % NUM_TOTAL_PATCHES;
        if (idx < 0) idx += NUM_TOTAL_PATCHES;
        st.preset_idx[st.active_part] = (uint8_t)idx;
        load_patch_slot(&st.parts[st.active_part], (uint8_t)idx);
        dirty = 1; ui.redraw = 1;
        uint32_t f = plat_lock(); sync_synth_state(); plat_unlock(f);
    }

    for (uint8_t k = 0; k < 4; k++) { int32_t ek = plat_enc(EN_K1 + k); if (ek) adjust_knob(k, ek); }
    if (keys != ui.keys || btn != ui.btn) ui.redraw = 1;
    ui.keys = keys; ui.btn = btn;

    uint32_t pled = (st.page <= 2) ? (1u << B_EDIT) : (st.page <= 4) ? (1u << B_ENV) :
                    (st.page == 5) ? (1u << B_LFO) : (st.page == 6) ? (1u << B_FX) : (1u << B_GLO);
    plat_glow(1);
    plat_leds(btn | pled | ((dirty || ui.save_mode) ? (1u << B_SAVE) : 0u), keys);
}
static void esq_fmt_int(int32_t v, char *out) {
    char tmp[12]; int n = 0; uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do { tmp[n++] = (char)('0' + (u % 10u)); } while ((u /= 10u) && n < 11);
    if (v < 0) *out++ = '-';
    while (n > 0) *out++ = tmp[--n]; *out = 0;
}

static void draw_screen(void) {
    static const char *const TITLES[NUM_EDIT_PAGES] = {
        "[1/8] FILTER & GRIT", "[2/8] OSC 1/2 & MOD", "[3/8] OSC 3 & DRIVE",
        "[4/8] AMP ENV (4)",   "[5/8] FILTER ENV (1)", "[6/8] LFO 1 & MOD",
        "[7/8] MASTER FX BUS", "[8/10] GLOBAL & INIT","[9/10] ARPEGGIATOR","[10/10] 16-STEP SEQ"
    };
    const esq_patch_t *p = &st.parts[st.active_part];
    uint32_t now = plat_ms();

    cv_begin(240, 32, VFD_BG);
    for (uint8_t i = 0; i < ESQ_NUM_PARTS; i++) {
        int32_t x = i * 60;
        int sel = (i == st.active_part), hit = (midi_rx_flash[i] > 0);
        if (hit) midi_rx_flash[i]--;
        cv_rect(x + 2, 3, 56, 24, sel ? VFD_CYAN : (hit ? VFD_AMBER : VFD_PANEL));
        char lbl[8] = "P1:C01"; lbl[1] = (char)('1' + i);
        uint8_t ch = st.part_ch[i] + 1; lbl[4] = (char)('0' + ch / 10); lbl[5] = (char)('0' + ch % 10);
        cv_text(x + 8, 8, &FONT_XS, lbl, (sel || hit) ? VFD_BG : VFD_CYAN_DIM);
    }
    cv_blit(0, 0);

    cv_begin(240, 136, VFD_BG);
    cv_rect(4, 2, 232, 130, VFD_PANEL);
    if (ui.save_mode) {
        cv_text(10, 8, &FONT_XS, "NAME PATCH (PRESS SAVE)", VFD_AMBER);
        draw_vfd_str(14, 30, 22, 38, 4, ui.save_name, 8, VFD_CYAN);
        cv_rect(14 + ui.name_pos * 26, 72, 22, 3, VFD_AMBER);
        char sl[16] = "TARGET: U01"; sl[10] = (char)('1' + ui.save_slot);
        cv_text(10, 92, &FONT_XS, sl, VFD_WHITE);
    } else if (now < ui.msg_until) {
        draw_vfd_str(14, 16, 22, 38, 4, ui.msg[0], 8, VFD_AMBER);
        draw_vfd_str(14, 66, 22, 38, 4, ui.msg[1], 8, VFD_CYAN);
    } else {
        draw_vfd_str(14, 12, 22, 38, 4, p->name, 8, VFD_CYAN);
        if(st.page==8)cv_text(10,58,&FONT_XS,"[9/10] ARPEGGIATOR",VFD_AMBER);else if(st.page==9)cv_text(10,58,&FONT_XS,"[10/10] 16-STEP SEQ",VFD_AMBER);else cv_text(10,58,&FONT_XS,TITLES[st.page&7u],VFD_AMBER);
        uint8_t av = 0; for (int v = 0; v < ESQ_MAX_VOICES; v++) if (synth.voices[v].active) av++;
        char vs[12] = "ESS1 V0/8"; vs[6] = (char)('0' + av);
        cv_text(172, 58, &FONT_XS, vs, VFD_WHITE);
        const int8_t *wd = esq_waves[p->osc[(st.page == 2) ? 2 : 0].wave % 48u];
        for (int32_t x = 0; x < 216; x++) cv_rect(12 + x, 102 - ((int32_t)wd[(x * 256) / 216] * 22) / 128, 2, 2, VFD_CYAN);
    }
    cv_blit(0, 32);

    cv_begin(240, 72, VFD_BG);
    const char *kl[4] = {"", "", "", ""}; float kn[4] = {0}; char kv[4][10] = {{0}};
    if (ui.save_mode) {
        kl[0] = "SLOT"; kn[0] = (float)ui.save_slot / 7.0f; esq_fmt_int(ui.save_slot + 1, kv[0]);
        kl[1] = "CURS"; kn[1] = (float)ui.name_pos / 7.0f;  esq_fmt_int(ui.name_pos + 1, kv[1]);
        kl[2] = "CHAR"; kn[2] = 0.5f; kv[2][0] = ui.save_name[ui.name_pos];
        kl[3] = "SAVE"; kn[3] = 1.0f; memcpy(kv[3], "PRESS", 6);
    } else if (st.page == 0) {
        kl[0] = "CUTOFF"; kn[0] = p->filter_cutoff; esq_fmt_int((int32_t)(kn[0] * 100), kv[0]);
        kl[1] = "RESON";  kn[1] = p->filter_res;    esq_fmt_int((int32_t)(kn[1] * 100), kv[1]);
        kl[2] = "ENVAMT"; kn[2] = (p->filter_env1_amt + 1.0f) * 0.5f; esq_fmt_int((int32_t)(p->filter_env1_amt * 100), kv[2]);
        kl[3] = "GRIT";   kn[3] = p->grit_amt;      esq_fmt_int((int32_t)(kn[3] * 100), kv[3]);
    } else if (st.page == 1) {
        kl[0] = "OSC1 W"; kn[0] = p->osc[0].wave / 47.0f; esq_fmt_int(p->osc[0].wave, kv[0]);
        kl[1] = "OSC2 W"; kn[1] = p->osc[1].wave / 47.0f; esq_fmt_int(p->osc[1].wave, kv[1]);
        kl[2] = "O2SEMI"; kn[2] = (p->osc[1].semi + 24) / 48.0f; esq_fmt_int(p->osc[1].semi, kv[2]);
        int32_t m = (p->hard_sync ? 1 : 0) | (p->ring_mod ? 2 : 0);
        kl[3] = "SYN/RM"; kn[3] = m / 3.0f; const char *mn[4] = {"OFF", "SYNC", "RING", "BOTH"}; memcpy(kv[3], mn[m], 5);
    } else if (st.page == 2) {
        kl[0] = "OSC3 W"; kn[0] = p->osc[2].wave / 47.0f; esq_fmt_int(p->osc[2].wave, kv[0]);
        kl[1] = "O3SEMI"; kn[1] = (p->osc[2].semi + 24) / 48.0f; esq_fmt_int(p->osc[2].semi, kv[1]);
        kl[2] = "O3 LVL"; kn[2] = p->osc[2].level; esq_fmt_int((int32_t)(kn[2] * 100), kv[2]);
        kl[3] = "DRIVE";  kn[3] = (p->pre_drive - 1.0f) / 3.0f; esq_fmt_int((int32_t)(p->pre_drive * 10), kv[3]);
    } else if (st.page == 3 || st.page == 4) {
        const esq_env_params_t *ep = &p->env[(st.page == 3) ? 3 : 0];
        kl[0] = "ATK ms"; kn[0] = ep->t1 / 3.0f; esq_fmt_int((int32_t)(ep->t1 * 1000), kv[0]);
        kl[1] = "DEC ms"; kn[1] = ep->t2 / 3.0f; esq_fmt_int((int32_t)(ep->t2 * 1000), kv[1]);
        kl[2] = "SUS %";  kn[2] = ep->l2;        esq_fmt_int((int32_t)(ep->l2 * 100), kv[2]);
        kl[3] = "REL ms"; kn[3] = ep->t4 / 4.0f; esq_fmt_int((int32_t)(ep->t4 * 1000), kv[3]);
    } else if (st.page == 5) {
        kl[0] = "LFOWAV"; kn[0] = p->lfo[0].wave / 3.0f; const char *lw[4] = {"TRI", "SAW", "SQR", "S&H"}; memcpy(kv[0], lw[p->lfo[0].wave & 3], 4);
        kl[1] = "RATE";   kn[1] = p->lfo[0].rate_hz / 20.0f; esq_fmt_int((int32_t)(p->lfo[0].rate_hz * 10), kv[1]);
        kl[2] = "LFOFLT"; kn[2] = (p->filter_lfo_amt + 1.0f) * 0.5f; esq_fmt_int((int32_t)(p->filter_lfo_amt * 100), kv[2]);
        kl[3] = "LFOPIT"; kn[3] = p->osc[1].lfo_pitch_amt * 4.0f; esq_fmt_int((int32_t)(p->osc[1].lfo_pitch_amt * 400), kv[3]);
    } else if (st.page == 6) {
        kl[0] = "CHORUS"; kn[0] = st.fx.chorus_mix; esq_fmt_int((int32_t)(kn[0] * 100), kv[0]);
        kl[1] = "DELAY";  kn[1] = st.fx.delay_mix;  esq_fmt_int((int32_t)(kn[1] * 100), kv[1]);
        kl[2] = "REVERB"; kn[2] = st.fx.reverb_mix; esq_fmt_int((int32_t)(kn[2] * 100), kv[2]);
        kl[3] = "SEND";   kn[3] = p->fx_send;       esq_fmt_int((int32_t)(kn[3] * 100), kv[3]);
    } else if(st.page==8){kl[0]="ARP";kn[0]=arp.mode/2.0f;memcpy(kv[0],arp.mode==1?"ON":(arp.mode==2?"HOLD":"OFF"),5);kl[1]="MODE";kn[1]=arp.dir/5.0f;const char *d2="UP";if(arp.dir==1)d2="DOWN";else if(arp.dir==2)d2="UP/DN";else if(arp.dir==3)d2="RND";else if(arp.dir==4)d2="CHORD";else if(arp.dir==5)d2="ORDER";memcpy(kv[1],d2,6);kl[2]="OCTAVE";kn[2]=arp.oct/4.0f;esq_fmt_int(arp.oct,kv[2]);kl[3]="BPM";kn[3]=(arp.bpm-50)/170.0f;esq_fmt_int(arp.bpm,kv[3]);} else if(st.page==9){kl[0]="SEQ";kn[0]=seq.state/2.0f;memcpy(kv[0],seq.state==1?"PLAY":(seq.state==2?"REC":"STOP"),5);kl[1]="STEPS";kn[1]=seq.len/16.0f;esq_fmt_int(seq.len,kv[1]);kl[2]="GATE %";kn[2]=seq.gate/100.0f;esq_fmt_int(seq.gate,kv[2]);kl[3]="PATTRN";kn[3]=seq.preset/3.0f;const char *p2="USER";if(seq.preset==1)p2="SYNTHW";else if(seq.preset==2)p2="EBM";else if(seq.preset==3)p2="ELECTR";memcpy(kv[3],p2,7);} else {
        kl[0] = "BRIGHT"; kn[0] = st.backlight / 16.0f; esq_fmt_int((st.backlight * 100) / 16, kv[0]);
        kl[1] = "MIDICH"; kn[1] = st.part_ch[st.active_part] / 15.0f; esq_fmt_int(st.part_ch[st.active_part] + 1, kv[1]);
        kl[2] = "PAN";    kn[2] = (p->pan + 1.0f) * 0.5f; esq_fmt_int((int32_t)(p->pan * 50), kv[2]);
        kl[3] = "INIT";   kn[3] = 0.0f; memcpy(kv[3], "TURN+", 6);
    }
    for (int i = 0; i < 4; i++) {
        int32_t x = i * 60, bw = (int32_t)(clampf_ui(kn[i], 0.0f, 1.0f) * 48.0f);
        cv_rect(x + 2, 2, 56, 66, VFD_PANEL);
        cv_text(x + 6, 6, &FONT_XS, kl[i], VFD_CYAN_DIM);
        cv_rect(x + 6, 24, 48, 12, VFD_SEG_OFF);
        if (bw > 0) cv_rect(x + 6, 24, bw, 12, VFD_CYAN);
        cv_text(x + 6, 44, &FONT_XS, kv[i], VFD_WHITE);
    }
    cv_blit(0, 168);
}

void app_ui_init(void) { splash_end = plat_ms() + 3500u; touch_on(1); lcd_fill(0, 0, 240, 240, VFD_BG); ui.redraw = 1; }
void app_frame(void) { if (splash_end) { if (plat_ms() >= splash_end || plat_buttons()) { splash_end = 0; lcd_fill(0,0,240,240,VFD_BG); ui.redraw = 1; } else { lcd_blit(0,0,240,240,ESQ_SPLASH_240); return; } }
    static uint32_t last_t; uint32_t now = plat_ms();
    handle_input();{uint32_t f=plat_lock();esq_arp_seq_tick(&synth,&arp,&seq,st.active_part,now);plat_unlock(f);}
    if (ui.msg_until && now >= ui.msg_until) { ui.msg_until = 0; ui.redraw = 1; }
    if (now - last_t >= 60u) { last_t = now; ui.redraw = 1; }
    if (ui.redraw) { ui.redraw = 0; draw_screen(); }
}
int app_file_busy(void) { return 0; }
void app_file_changed(uint32_t obj) { if (obj == OBJ_SETTINGS) { store_load(); dirty = 0; ui.redraw = 1; } }
int template_ble_off(void) { return 1; }
void app_input_only(void) { handle_input(); }
