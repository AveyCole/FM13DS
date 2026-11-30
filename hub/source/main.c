/* SPDX-License-Identifier: GPL-3.0-only */
/* FM13DS All-in-One: every port in one app. Each port is its own program linked in whole (hub/build.sh: its objects
 * bundled with ld -r, every name but its main made local, so twelve copies of the same names never meet), with its RAM
 * in two sections of its own: px_d_<id> (initialised) and px_b_<id> (zeroed). Before a port starts, the hub puts both
 * back as they were at power-on (a copy of px_d taken before anything ran; px_b zeroed), so each start is a cold boot,
 * as when it was an app of its own. A port quits as it always has (SELECT + START held): it shuts its sound, screens and
 * Wi-Fi down and returns, and the hub's menu comes back. */
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define PORT(id) \
    int port_##id##_main(int, char **); \
    extern char __start_px_d_##id[], __stop_px_d_##id[], __start_px_b_##id[], __stop_px_b_##id[]; \
    extern void (*__start_px_i_##id[])(void) __attribute__((weak)), (*__stop_px_i_##id[])(void) __attribute__((weak));
#include "ports.inc"
#undef PORT

typedef struct {
    const char *name, *desc;
    int (*main)(int, char **);
    char *d0, *d1, *b0, *b1;   /* the port's RAM: initialised, zeroed */
    char *pristine;            /* its initialised RAM as at power-on */
    void (**i0)(void), (**i1)(void);   /* its constructors (Melodee's DSP tables): run again after each reset */
} Port;

#define PORT(id) { #id, "", port_##id##_main, __start_px_d_##id, __stop_px_d_##id, __start_px_b_##id, __stop_px_b_##id, NULL, __start_px_i_##id, __stop_px_i_##id },
static Port ports[] = {
#include "ports.inc"
};
#undef PORT
#define NPORTS (int)(sizeof ports / sizeof ports[0])

static const struct { const char *id, *name, *desc; } INFO[] = {
    {"sloop", "SLOOP", "Looper and sampler"},
    {"hortator", "Hortator", "Drum machine and sampler"},
    {"tonitor", "Tonitor", "Talking synth"},
    {"ghoulbox", "GHOULBOX", "Spooky groovebox"},
    {"skiff", "Skiff", "Multi-engine groovebox"},
    {"coralflower", "CoralFlower", "Chord and arp machine"},
    {"jiant", "JIANT", "Song-generating groovebox"},
    {"obervave", "OberVave", "Vintage polysynth"},
    {"melodee", "Melodee", "Melodic sequencer synth"},
    {"x0x", "X0X", "Bassline and drums"},
    {"amb", "AMB-1", "Ambient machine"},
    {"loom", "LOOM-8", "Eight-track loom sequencer"},
};

#define HUB_DIR "sdmc:/3ds/fm13ds"
#define LAST_PATH HUB_DIR "/hub_last.txt"

static void port_reset(Port *p)                 /* its RAM as at power-on */
{
    if (p->pristine) memcpy(p->d0, p->pristine, (size_t)(p->d1 - p->d0));
    memset(p->b0, 0, (size_t)(p->b1 - p->b0));
    if (p->i0) for (void (**f)(void) = p->i0; f < p->i1; f++) (*f)();
}

static int last_load(void)
{
    char id[32] = "";
    FILE *f = fopen(LAST_PATH, "r");
    if (!f) return 0;
    if (!fgets(id, sizeof id, f)) id[0] = 0;
    fclose(f);
    id[strcspn(id, "\r\n")] = 0;
    for (int i = 0; i < NPORTS; i++) if (!strcmp(ports[i].name, id)) return i;
    return 0;
}
static void last_save(int i)
{
    mkdir("sdmc:/3ds", 0777);
    mkdir(HUB_DIR, 0777);
    FILE *f = fopen(LAST_PATH, "w");
    if (f) { fputs(ports[i].name, f); fclose(f); }
}

/* the menu: up / down (or a tap) picks, A starts, START quits. Returns the port, or -1 to quit */
static int menu(int sel)
{
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();
    C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget *bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    C2D_TextBuf tb = C2D_TextBufNew(2048);
    const u32 BG = C2D_Color32(0x1E, 0x1F, 0x22, 0xFF), TXT = C2D_Color32(0xE8, 0xEA, 0xEE, 0xFF),
              DIM = C2D_Color32(0x8A, 0x8E, 0x96, 0xFF), HI = C2D_Color32(0x2F, 0x7B, 0xFF, 0xFF),
              ROW = C2D_Color32(0x2A, 0x2B, 0x30, 0xFF);
    int chosen = -1, frames = 0;
    hidSetRepeatParameters(18, 4);
    while (aptMainLoop()) {
        hidScanInput();
        u32 down = hidKeysDown(), rep = hidKeysDownRepeat();
        if (rep & KEY_DUP) sel = (sel + NPORTS - 1) % NPORTS;
        if (rep & KEY_DDOWN) sel = (sel + 1) % NPORTS;
        if (rep & KEY_DLEFT) sel = sel >= 6 ? sel - 6 : sel;
        if (rep & KEY_DRIGHT) sel = sel + 6 < NPORTS ? sel + 6 : sel;
        if ((down & KEY_A) && frames > 10) { chosen = sel; break; }
        if (down & KEY_START) break;
        if (down & KEY_TOUCH) {                     /* two columns of six on the bottom screen */
            touchPosition tp; hidTouchRead(&tp);
            int col = tp.px >= 160, row = (tp.py - 12) / 37;
            if (row >= 0 && row < 6 && col * 6 + row < NPORTS) {
                int i = col * 6 + row;
                if (i == sel && frames > 10) { chosen = i; break; }
                sel = i;
            }
        }
        frames++;

        C2D_TextBufClear(tb);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TargetClear(top, BG);
        C2D_SceneBegin(top);
        {
            C2D_Text t;
            const char *nm = ports[sel].name, *ds = "";
            for (unsigned k = 0; k < sizeof INFO / sizeof INFO[0]; k++)
                if (!strcmp(INFO[k].id, ports[sel].name)) { nm = INFO[k].name; ds = INFO[k].desc; }
            C2D_TextParse(&t, tb, "FM13DS ALL-IN-ONE"); C2D_TextOptimize(&t);
            C2D_DrawText(&t, C2D_WithColor, 20, 16, 0.5f, 0.6f, 0.6f, DIM);
            C2D_TextParse(&t, tb, nm); C2D_TextOptimize(&t);
            C2D_DrawText(&t, C2D_WithColor, 20, 80, 0.5f, 1.4f, 1.4f, TXT);
            C2D_TextParse(&t, tb, ds); C2D_TextOptimize(&t);
            C2D_DrawText(&t, C2D_WithColor, 22, 130, 0.5f, 0.6f, 0.6f, DIM);
            C2D_TextParse(&t, tb, "A start    SELECT + START (held) in a port: back here    START quit");
            C2D_TextOptimize(&t);
            C2D_DrawText(&t, C2D_WithColor, 20, 212, 0.5f, 0.45f, 0.45f, DIM);
        }
        C2D_TargetClear(bot, BG);
        C2D_SceneBegin(bot);
        for (int i = 0; i < NPORTS; i++) {
            float x = (i / 6) * 160 + 4, y = 12 + (i % 6) * 37;
            const char *nm = ports[i].name;
            for (unsigned k = 0; k < sizeof INFO / sizeof INFO[0]; k++) if (!strcmp(INFO[k].id, nm)) nm = INFO[k].name;
            C2D_DrawRectSolid(x, y, 0.4f, 152, 33, i == sel ? HI : ROW);
            C2D_Text t; C2D_TextParse(&t, tb, nm); C2D_TextOptimize(&t);
            C2D_DrawText(&t, C2D_WithColor, x + 10, y + 7, 0.5f, 0.6f, 0.6f, TXT);
        }
        C3D_FrameEnd(0);
    }
    C2D_TextBufDelete(tb);
    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return chosen;
}

#ifdef HUB_SELFTEST
/* (a test build: hub/build.sh selftest) every port twice, each quitting itself after a few seconds -- aptMainLoop,
 * wrapped at link time, says "closing" once its frames are up -- with a line in the log after each */
bool __real_aptMainLoop(void);
static volatile int st_left = -1;
bool __wrap_aptMainLoop(void)
{
    if (st_left > 0 && --st_left == 0) return false;
    return st_left != 0 ? __real_aptMainLoop() : false;
}
static void st_log(const char *s)
{
    mkdir("sdmc:/3ds", 0777); mkdir(HUB_DIR, 0777);
    FILE *f = fopen(HUB_DIR "/hub_selftest.log", "a");
    if (f) { fputs(s, f); fputc('\n', f); fclose(f); }
}
#endif

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    osSetSpeedupEnable(true);
    for (int i = 0; i < NPORTS; i++) {             /* before anything runs: each port's initialised RAM, kept */
        size_t n = (size_t)(ports[i].d1 - ports[i].d0);
        ports[i].pristine = n ? malloc(n) : NULL;
        if (ports[i].pristine) memcpy(ports[i].pristine, ports[i].d0, n);
    }
#ifdef HUB_SELFTEST
    st_log("selftest start");
    for (int round = 0; round < 2; round++)
        for (int p = 0; p < NPORTS; p++) {
            char m[96];
            snprintf(m, sizeof m, "round %d: %s start", round + 1, ports[p].name); st_log(m);
            port_reset(&ports[p]);
            st_left = 300;                         /* 5 s at 60 frames a second */
            int r = ports[p].main(0, NULL);
            st_left = -1;
            snprintf(m, sizeof m, "round %d: %s returned %d", round + 1, ports[p].name, r); st_log(m);
        }
    st_log("selftest done");
#endif
    int sel = last_load();
    for (;;) {
        int p = menu(sel);
        if (p < 0 || !aptMainLoop()) break;
        sel = p;
        last_save(p);
        port_reset(&ports[p]);
        ports[p].main(0, NULL);
        if (!aptMainLoop()) break;                 /* (closed from the HOME Menu while the port ran) */
    }
    return 0;
}
