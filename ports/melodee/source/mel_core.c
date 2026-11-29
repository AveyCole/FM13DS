/* SPDX-License-Identifier: GPL-3.0-only
 * Melodee: Copyright (C) 2026 Kerem Kilic (Ellic Studio)
 * Portions Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Melodee for 3DS: the firmware's sources as Melodee's own browser emulator builds them (web/emu/melodee_web.c:
 * tests/ui_test.c, hostsim.c's engines, voices, mixer and sequencer, then the whole UI on stub hardware), behind
 * mel_core.h. Nothing of the firmware changes. No Bluetooth, no USB host, no MIDI: a 3DS has none of them (the
 * emulator's defaults). The clock runs with the audio, as in the emulator: ui_input every millisecond, a UI frame
 * (ui_input, ui_leds, ui_draw) every 15 ms, mix_block every CTL frames. */
#include <stdint.h>
#include <unistd.h>
#include <sys/wait.h>
#define fork() (-1)                                       /* (hostsim.c's test renders fork: never called here) */
#define pipe(fd) (-1)
#define waitpid(p, s, o) (-1)
#define main melodee_ui_test_main
#include "../../../forks/melodee/tests/ui_test.c"
#undef main
#undef __attribute__
#pragma weak main                                         /* (ui_test.c's own main: hostsim.c's #undef main lets it keep
                                                           * the name; the 3DS frontend's main.c is the real one) */
#include "mel_core.h"

/* the key matrix (hal/fm1_input.h; web/emu/melodee_web.c's copy) */
static const int8_t MEL_KEYMAP[6][FM1_NCOL] = {
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    { 5, 11,  4, 10,  3,  9,  2,  8, -1, -1, -1},
    {34, 35, 36, 37, 38, 40, 39, 13,  7,  6, 12},
    {23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33},
    { 0,  1, 15, 14, 17, 16, 19, 18, 20, 21, 22},
    {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
};

static uint32_t now_ms, fb_gen;
static uint16_t fb_seen[240 * 240];

int mel_boot(uint32_t master)                           /* main.c melodee_init, as the emulator powers on */
{
    fm6_init();
    cz_init();
    ui_power_on();
    if (master > 1023u) master = 1023u;
    song.master_q12 = (master * master) >> 8;
    settings.palette = UI_DEFAULT_INDEX;
    palette_set(settings.palette);
    ui.force = 1;
    screen_clear();
    return 0;
}

/* the panel: by label -> the matrix ids (panel.btn), as the scan would have them */
void mel_buttons(uint32_t held)
{
    uint32_t m = 0, b;
    for (b = 0; b < NB; b++)
        if ((held >> b) & 1u)
            m |= 1u << panel.btn[b];
    host_pressed |= m & ~fm1_in.buttons;
    fm1_in.buttons = m;
}
void mel_keys(uint32_t held)
{
    held &= (1u << 27) - 1u;
    host_notes |= held & ~fm1_in.notes;
    fm1_in.notes = held;
}
void mel_encoder(enum mel_encoder role, int32_t steps)
{
    if ((uint32_t)role < NE)
        host_enc[panel.enc[role] % 7u] += steps * panel.dir[role];
}
void mel_master(uint32_t v)
{
    if (v > 1023u) v = 1023u;
    song.master_q12 = (v * v) >> 8;
}

/* the LEDs by id (0..13 buttons by matrix id, 14..40 keys) */
static uint32_t led_of(const uint8_t *plane, uint32_t id)
{
    uint32_t c, r;
    for (c = 0; c < FM1_NCOL; c++)
        for (r = 1; r < 5u; r++)
            if (MEL_KEYMAP[r][c] == (int8_t)id)
                return (plane[c] >> r) & 1u;
    return 0;
}
static uint32_t dim_of(uint32_t id)
{
    uint32_t p;
    for (p = 0; p < 3u; p++)
        if (led_of(fm1_led_dim[p], id)) return 1;
    return 0;
}
uint32_t mel_led_buttons(void) { uint32_t b, m = 0; for (b = 0; b < NB; b++) m |= led_of(fm1_led, panel.btn[b]) << b; return m; }
uint32_t mel_led_keys(void) { uint32_t k, m = 0; for (k = 0; k < 27u; k++) m |= led_of(fm1_led, 14u + k) << k; return m; }
uint32_t mel_dim_buttons(void) { uint32_t b, m = 0; for (b = 0; b < NB; b++) m |= dim_of(panel.btn[b]) << b; return m; }
uint32_t mel_dim_keys(void) { uint32_t k, m = 0; for (k = 0; k < 27u; k++) m |= dim_of(14u + k) << k; return m; }
uint32_t mel_track(void) { return song.sel; }

/* (the frontend's other hooks: Melodee's emulator build has no flash and no touchable key map yet) */
int mel_flash_restore(const uint8_t *image, size_t size) { (void)image; (void)size; return 1; }
static const uint8_t mel_no_flash[1];
const uint8_t *mel_flash(size_t *size) { if (size) *size = 0; return mel_no_flash; }
uint32_t mel_flash_writes(void) { return 0; }
int mel_autosave_now(void) { return 0; }
int j3_map_key(int lx, int ly) { (void)lx; (void)ly; return -2; }
const uint16_t *mel_screen(void) { return host_screen; }
uint32_t mel_screen_draws(void) { return fb_gen; }

/* the clock and the sound */
#define RING 4096u
static float ring[RING * 2u];
static uint32_t ring_w, ring_r, owed;

static void tick(void)
{
    now_ms++;
    fm1_ms++;
    host_ticks += 1000u;                                /* (ui_test.c: FM1_TICKS_PER_US 1) */
    ui_input();
    if (now_ms % 15u == 0u) {
        ui_leds();
        ui_draw();
        if (memcmp(fb_seen, host_screen, sizeof fb_seen)) {
            memcpy(fb_seen, host_screen, sizeof fb_seen);
            fb_gen++;
        }
    }
    owed += FS;
    while (owed >= 1000u * CTL) {
        int32_t o[2 * CTL];
        uint32_t i;
        owed -= 1000u * CTL;
        mix_block(o, CTL);
        for (i = 0; i < CTL; i++) {
            uint32_t r = (ring_w++ % RING) * 2u;
            ring[r] = (float)o[2u * i] / 65536.0f;        /* Q15, 6 dB down as audio.c sends it to the codec */
            ring[r + 1u] = (float)o[2u * i + 1u] / 65536.0f;
        }
    }
}

void mel_render(float *l, float *r, uint32_t n)
{
    uint32_t k;
    while (n) {
        uint32_t m = n < 1024u ? n : 1024u;
        while (ring_w - ring_r < m)
            tick();
        for (k = 0; k < m; k++) {
            uint32_t i = (ring_r++ % RING) * 2u;
            if (l) *l++ = ring[i];
            if (r) *r++ = ring[i + 1u];
        }
        n -= m;
    }
}
